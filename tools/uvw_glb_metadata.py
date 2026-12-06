"""Strict GLB v2 source-topology metadata writer and validator."""
from __future__ import annotations
import json
import math
import os
import struct
from pathlib import Path

MAGIC, VERSION = 0x46546C67, 2
JSON_CHUNK, BIN_CHUNK = 0x4E4F534A, 0x004E4942
ATTRIBUTE = "_UVW_SOURCE_VERTEX_ID"
WIDTH = {5121: 1, 5123: 2, 5125: 4}
FORMAT = {5121: "<B", 5123: "<H", 5125: "<I"}


class GlbContractError(ValueError):
    pass


def read_glb(path):
    data = Path(path).read_bytes()
    if len(data) < 20:
        raise GlbContractError("GLB is too small")
    magic, version, total = struct.unpack_from("<III", data)
    if magic != MAGIC or version != VERSION or total != len(data):
        raise GlbContractError("Invalid GLB v2 header or total length")
    chunks, offset, doc = [], 12, None
    while offset < len(data):
        if offset + 8 > len(data):
            raise GlbContractError("Truncated GLB chunk header")
        size, kind = struct.unpack_from("<II", data, offset)
        offset += 8
        if size % 4 or offset + size > len(data):
            raise GlbContractError("Invalid GLB chunk size")
        payload = data[offset:offset + size]
        offset += size
        chunks.append((kind, payload))
        if kind == JSON_CHUNK:
            if doc is not None:
                raise GlbContractError("Multiple GLB JSON chunks")
            try:
                doc = json.loads(payload.rstrip(b" \t\r\n\0").decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                raise GlbContractError(f"Invalid GLB JSON: {exc}") from exc
    if doc is None:
        raise GlbContractError("Missing GLB JSON chunk")
    return doc, chunks


def get_binary(doc, chunks):
    bins = [p for kind, p in chunks if kind == BIN_CHUNK]
    buffers = doc.get("buffers", [])
    if not buffers:
        return b""
    if len(bins) != 1 or len(buffers) != 1:
        raise GlbContractError("Expected one embedded GLB buffer")
    size = int(buffers[0].get("byteLength", -1))
    if size < 0 or size > len(bins[0]):
        raise GlbContractError("Invalid GLB buffer byteLength")
    return bins[0][:size]


def resolve_source_accessor(doc, binary, index):
    accessors, views = doc.get("accessors", []), doc.get("bufferViews", [])
    if index < 0 or index >= len(accessors):
        raise GlbContractError("Invalid source-ID accessor index")
    acc = accessors[index]
    component = acc.get("componentType")
    if acc.get("type") != "SCALAR" or component not in WIDTH:
        raise GlbContractError("Source IDs must be SCALAR UNSIGNED_BYTE/SHORT/INT")
    if acc.get("normalized", False):
        raise GlbContractError("Source IDs must not be normalized")
    if "bufferView" not in acc:
        raise GlbContractError("Sparse or implicit source-ID accessors are not supported")
    vi = int(acc["bufferView"])
    if vi < 0 or vi >= len(views):
        raise GlbContractError("Invalid source-ID bufferView")
    view = views[vi]
    if int(view.get("buffer", 0)) != 0:
        raise GlbContractError("Source IDs must use embedded buffer 0")
    width, count = WIDTH[component], int(acc.get("count", 0))
    stride = int(view.get("byteStride", width))
    start = int(view.get("byteOffset", 0)) + int(acc.get("byteOffset", 0))
    end = start + (count - 1) * stride + width
    if count <= 0 or stride < width or stride % width or start % width or start < int(view.get("byteOffset", 0)) or end > len(binary) or end > int(view.get("byteOffset", 0)) + int(view.get("byteLength", 0)):
        raise GlbContractError("Source-ID accessor exceeds bufferView or has invalid stride/count")
    return component, count, stride, start



def normalize_float_source_accessors(doc, binary, source_count):
    """Convert Blender's FLOAT custom-attribute encoding to real UINT32 data.

    Blender 4.2's glTF exporter serializes POINT/INT custom attributes as
    FLOAT. Conversion is permitted only when every encoded float is an exact,
    finite, non-negative integer inside the declared source topology.
    """
    if source_count <= 0:
        raise GlbContractError("source vertex count must be positive")
    if source_count > 0x100000000:
        raise GlbContractError("source vertex count exceeds UINT32 source-ID capacity")

    meshes = doc.get("meshes", [])
    accessors = doc.get("accessors", [])
    source_accessor_ids = set()
    other_accessor_ids = set()
    for mesh in meshes:
        for primitive in mesh.get("primitives", []):
            attrs = primitive.get("attributes", {})
            if ATTRIBUTE in attrs:
                source_accessor_ids.add(int(attrs[ATTRIBUTE]))
            for semantic, accessor_id in attrs.items():
                if semantic != ATTRIBUTE:
                    other_accessor_ids.add(int(accessor_id))
            if "indices" in primitive:
                other_accessor_ids.add(int(primitive["indices"]))

    for accessor_id in sorted(source_accessor_ids):
        if accessor_id in other_accessor_ids:
            raise GlbContractError("Source-ID accessor is shared with a non-source attribute")
        if accessor_id < 0 or accessor_id >= len(accessors):
            raise GlbContractError("Invalid source-ID accessor index")
        accessor = accessors[accessor_id]
        if accessor.get("componentType") != 5126:
            continue
        if source_count > 0x1000000:
            raise GlbContractError(
                "Blender FLOAT source-ID export is only lossless below 2^24; "
                "use an integer-preserving exporter for larger topologies"
            )
        if accessor.get("type") != "SCALAR" or accessor.get("normalized", False):
            raise GlbContractError("FLOAT source IDs must be non-normalized SCALAR values")
        if "bufferView" not in accessor or "sparse" in accessor:
            raise GlbContractError("Sparse or implicit FLOAT source-ID accessors are unsupported")
        view_id = int(accessor["bufferView"])
        views = doc.get("bufferViews", [])
        if view_id < 0 or view_id >= len(views):
            raise GlbContractError("Invalid FLOAT source-ID bufferView")
        view = views[view_id]
        if int(view.get("buffer", 0)) != 0:
            raise GlbContractError("FLOAT source IDs must use embedded buffer 0")
        # The rewrite changes four bytes per source element in place. Refuse
        # shared bufferViews until exact byte-range alias analysis is available;
        # otherwise another attribute could be silently corrupted.
        for other_id, other in enumerate(accessors):
            if other_id != accessor_id and other.get("bufferView") == view_id:
                raise GlbContractError(
                    "FLOAT source-ID bufferView is shared with another accessor"
                )
        count = int(accessor.get("count", 0))
        stride = int(view.get("byteStride", 4))
        view_start = int(view.get("byteOffset", 0))
        start = view_start + int(accessor.get("byteOffset", 0))
        view_end = view_start + int(view.get("byteLength", 0))
        end = start + (count - 1) * stride + 4
        if (count <= 0 or stride < 4 or stride % 4 or start % 4
                or start < view_start or end > view_end or end > len(binary)):
            raise GlbContractError("FLOAT source-ID accessor exceeds bufferView or has invalid stride/count")

        converted = []
        for i in range(count):
            value = struct.unpack_from("<f", binary, start + i * stride)[0]
            if (not math.isfinite(value) or value < 0
                    or value >= source_count or not value.is_integer()
                    or value > 0xFFFFFFFF):
                raise GlbContractError(
                    f"FLOAT source ID at element {i} is not an exact in-range non-negative integer: {value!r}"
                )
            converted.append(int(value))
        mutable = binary if isinstance(binary, bytearray) else bytearray(binary)
        for i, value in enumerate(converted):
            struct.pack_into("<I", mutable, start + i * stride, value)
        binary[:] = mutable
        accessor["componentType"] = 5125
        if converted:
            accessor["min"] = [min(converted)]
            accessor["max"] = [max(converted)]
    return binary



def _read_vec4_accessor(doc, binary, accessor_index, allowed_components, semantic):
    accessors, views = doc.get("accessors", []), doc.get("bufferViews", [])
    if accessor_index < 0 or accessor_index >= len(accessors):
        raise GlbContractError(f"{semantic} references an invalid accessor")
    accessor = accessors[accessor_index]
    component = accessor.get("componentType")
    formats = {5121: ("<B", 1), 5123: ("<H", 2), 5126: ("<f", 4)}
    if component not in allowed_components or accessor.get("type") != "VEC4":
        raise GlbContractError(f"{semantic} has an unsupported accessor format")
    if component == 5126 and accessor.get("normalized", False):
        raise GlbContractError(f"{semantic} FLOAT accessor cannot be normalized")
    if component != 5126 and semantic == "WEIGHTS_0" and not accessor.get("normalized", False):
        raise GlbContractError("Integer WEIGHTS_0 accessor must be normalized")
    if semantic == "JOINTS_0" and accessor.get("normalized", False):
        raise GlbContractError("JOINTS_0 accessor must not be normalized")
    if "bufferView" not in accessor or "sparse" in accessor:
        raise GlbContractError(f"{semantic} sparse or implicit accessors are unsupported")
    view_index = int(accessor["bufferView"])
    if view_index < 0 or view_index >= len(views):
        raise GlbContractError(f"{semantic} references an invalid bufferView")
    view = views[view_index]
    if int(view.get("buffer", 0)) != 0:
        raise GlbContractError(f"{semantic} must use embedded buffer 0")
    fmt, width = formats[component]
    element_width = width * 4
    stride = int(view.get("byteStride", element_width))
    view_start = int(view.get("byteOffset", 0))
    start = view_start + int(accessor.get("byteOffset", 0))
    count = int(accessor.get("count", 0))
    end = start + (count - 1) * stride + element_width
    view_end = view_start + int(view.get("byteLength", 0))
    if (count <= 0 or stride < element_width or stride % width or start % width
            or start < view_start or end > view_end or end > len(binary)):
        raise GlbContractError(f"{semantic} exceeds bufferView or has invalid stride/count")
    return [
        struct.unpack_from("<4" + fmt[1:], binary, start + index * stride)
        for index in range(count)
    ]




def _read_float_mat4_accessor(doc, binary, accessor_index):
    accessors, views = doc.get("accessors", []), doc.get("bufferViews", [])
    if accessor_index < 0 or accessor_index >= len(accessors):
        raise GlbContractError("inverseBindMatrices references an invalid accessor")
    accessor = accessors[accessor_index]
    if (accessor.get("componentType") != 5126 or accessor.get("type") != "MAT4"
            or accessor.get("normalized", False) or "bufferView" not in accessor
            or "sparse" in accessor):
        raise GlbContractError("inverseBindMatrices must be a dense FLOAT MAT4 accessor")
    view_index = int(accessor["bufferView"])
    if view_index < 0 or view_index >= len(views):
        raise GlbContractError("inverseBindMatrices references an invalid bufferView")
    view = views[view_index]
    if int(view.get("buffer", 0)) != 0:
        raise GlbContractError("inverseBindMatrices must use embedded buffer 0")
    view_start = int(view.get("byteOffset", 0))
    start = view_start + int(accessor.get("byteOffset", 0))
    count = int(accessor.get("count", 0))
    stride = int(view.get("byteStride", 64))
    end = start + (count - 1) * stride + 64
    view_end = view_start + int(view.get("byteLength", 0))
    if (count <= 0 or stride < 64 or stride % 4 or start % 4
            or start < view_start or end > view_end or end > len(binary)):
        raise GlbContractError("inverseBindMatrices exceeds bufferView or has invalid stride/count")
    for matrix_index in range(count):
        values = struct.unpack_from("<16f", binary, start + matrix_index * stride)
        if any(not math.isfinite(value) for value in values):
            raise GlbContractError(f"inverseBindMatrices matrix {matrix_index} contains non-finite values")



def validate_skin_contract(doc, binary):
    """Require exported mesh nodes to retain glTF skinning and bind matrices."""
    skins = doc.get("skins", [])
    if not skins:
        raise GlbContractError("Exported GLB contains no glTF skins")
    nodes = doc.get("nodes", [])
    meshes = doc.get("meshes", [])
    accessors = doc.get("accessors", [])
    source_mesh_indices = {
        mesh_index for mesh_index, mesh in enumerate(meshes)
        if any(ATTRIBUTE in primitive.get("attributes", {})
               for primitive in mesh.get("primitives", []))
    }
    skinned_mesh_indices = set()
    skinned_mesh_nodes = []
    for node_index, node in enumerate(nodes):
        if "mesh" not in node:
            continue
        mesh_index = int(node["mesh"])
        if mesh_index < 0 or mesh_index >= len(meshes):
            raise GlbContractError(f"Node {node_index} references an invalid mesh")
        if "skin" not in node:
            if mesh_index in source_mesh_indices:
                raise GlbContractError(
                    f"Source-topology mesh node {node_index} is missing a glTF skin"
                )
            continue
        skin_index = int(node["skin"])
        if skin_index < 0 or skin_index >= len(skins):
            raise GlbContractError(f"Node {node_index} references an invalid skin")
        skin = skins[skin_index]
        joints = skin.get("joints", [])
        if not joints:
            raise GlbContractError(f"Skin {skin_index} has no joints")
        if "inverseBindMatrices" not in skin:
            raise GlbContractError(f"Skin {skin_index} has no inverseBindMatrices")
        ibm_index = int(skin["inverseBindMatrices"])
        if ibm_index < 0 or ibm_index >= len(accessors):
            raise GlbContractError(f"Skin {skin_index} has invalid inverseBindMatrices accessor")
        ibm = accessors[ibm_index]
        if ibm.get("type") != "MAT4" or ibm.get("componentType") != 5126:
            raise GlbContractError(f"Skin {skin_index} inverseBindMatrices must be FLOAT MAT4")
        if int(ibm.get("count", 0)) != len(joints):
            raise GlbContractError(f"Skin {skin_index} inverseBindMatrices count != joint count")
        _read_float_mat4_accessor(doc, binary, ibm_index)
        for joint_index in joints:
            joint_index = int(joint_index)
            if joint_index < 0 or joint_index >= len(nodes):
                raise GlbContractError(f"Skin {skin_index} references invalid joint node")
        primitives = meshes[mesh_index].get("primitives", [])
        if not primitives:
            raise GlbContractError(f"Skinned mesh {mesh_index} has no primitives")
        for primitive_index, primitive in enumerate(primitives):
            attrs = primitive.get("attributes", {})
            if "JOINTS_0" not in attrs or "WEIGHTS_0" not in attrs:
                raise GlbContractError(f"Skinned mesh {mesh_index} primitive {primitive_index} lacks JOINTS_0/WEIGHTS_0")
            joints_accessor = int(attrs["JOINTS_0"])
            weights_accessor = int(attrs["WEIGHTS_0"])
            if (joints_accessor < 0 or joints_accessor >= len(accessors)
                    or weights_accessor < 0 or weights_accessor >= len(accessors)):
                raise GlbContractError("Skinning attribute references invalid accessor")
            ja, wa = accessors[joints_accessor], accessors[weights_accessor]
            if ja.get("type") != "VEC4" or ja.get("componentType") not in (5121, 5123):
                raise GlbContractError("JOINTS_0 must be unsigned-byte/short VEC4")
            if wa.get("type") != "VEC4" or wa.get("componentType") not in (5121, 5126):
                raise GlbContractError("WEIGHTS_0 must be unsigned-byte or FLOAT VEC4")
            if int(ja.get("count", 0)) != int(wa.get("count", -1)):
                raise GlbContractError("JOINTS_0 and WEIGHTS_0 accessor counts differ")
            position_index = int(primitive.get("attributes", {}).get("POSITION", -1))
            if position_index < 0 or position_index >= len(accessors):
                raise GlbContractError("Skinned primitive has invalid POSITION accessor")
            position_accessor = accessors[position_index]
            if (position_accessor.get("type") != "VEC3" or
                    position_accessor.get("componentType") != 5126 or
                    position_accessor.get("normalized", False)):
                raise GlbContractError("Skinned POSITION must be a non-normalized FLOAT VEC3")
            if int(ja.get("count", 0)) != int(position_accessor.get("count", -1)):
                raise GlbContractError("Skinning attribute count != POSITION count")
            joint_values = _read_vec4_accessor(doc, binary, joints_accessor, (5121, 5123), "JOINTS_0")
            weight_values = _read_vec4_accessor(doc, binary, weights_accessor, (5121, 5126), "WEIGHTS_0")
            for vertex_index, (joint_tuple, weight_tuple) in enumerate(zip(joint_values, weight_values)):
                if any(int(value) < 0 or int(value) >= len(joints) for value in joint_tuple):
                    raise GlbContractError(f"JOINTS_0 vertex {vertex_index} references a joint outside the skin")
                if any(not math.isfinite(float(value)) or float(value) < 0 for value in weight_tuple):
                    raise GlbContractError(f"WEIGHTS_0 vertex {vertex_index} contains invalid weights")
                weight_sum = sum(float(value) for value in weight_tuple)
                if weight_sum <= 0:
                    raise GlbContractError(f"WEIGHTS_0 vertex {vertex_index} has zero total weight")
                if wa.get("componentType") == 5126:
                    normalized_sum = weight_sum
                else:
                    normalized_sum = weight_sum / (255.0 if wa.get("componentType") == 5121 else 65535.0)
                if abs(normalized_sum - 1.0) > 0.02:
                    raise GlbContractError(
                        f"WEIGHTS_0 vertex {vertex_index} weights do not normalize to 1: {normalized_sum}"
                    )
        skinned_mesh_nodes.append(node_index)
        skinned_mesh_indices.add(mesh_index)
    if not skinned_mesh_nodes:
        raise GlbContractError("No mesh node references a glTF skin")
    missing_skin = source_mesh_indices - skinned_mesh_indices
    if missing_skin:
        raise GlbContractError(
            "Source-topology meshes are not attached to a glTF skin: "
            + ", ".join(str(index) for index in sorted(missing_skin))
        )
    return len(skinned_mesh_nodes)


def validate(doc, binary, source_count):
    if source_count <= 0:
        raise GlbContractError("source vertex count must be positive")
    total = 0
    for mi, mesh in enumerate(doc.get("meshes", [])):
        for pi, primitive in enumerate(mesh.get("primitives", [])):
            attrs = primitive.get("attributes", {})
            if "POSITION" not in attrs or ATTRIBUTE not in attrs:
                raise GlbContractError(f"Mesh {mi} primitive {pi} lacks POSITION or {ATTRIBUTE}")
            accessors = doc.get("accessors", [])
            pos = int(attrs["POSITION"])
            if pos < 0 or pos >= len(accessors):
                raise GlbContractError("Invalid POSITION accessor")
            position_accessor = accessors[pos]
            if (position_accessor.get("type") != "VEC3" or
                    position_accessor.get("componentType") != 5126 or
                    position_accessor.get("normalized", False)):
                raise GlbContractError("POSITION must be a non-normalized FLOAT VEC3 accessor")
            pos_count = int(position_accessor.get("count", 0))
            component, count, stride, start = resolve_source_accessor(doc, binary, int(attrs[ATTRIBUTE]))
            if count != pos_count:
                raise GlbContractError(f"Source ID count {count} != POSITION count {pos_count}")
            for i in range(count):
                value = struct.unpack_from(FORMAT[component], binary, start + i * stride)[0]
                if value >= source_count:
                    raise GlbContractError(f"Source ID {value} outside [0, {source_count})")
            total += 1
    if total == 0:
        raise GlbContractError("No mesh primitives found")
    return total


def inject(input_path, output_path, topology_id, topology_version, source_count):
    if not str(topology_id).strip() or not str(topology_version).strip():
        raise GlbContractError("Topology ID and version are required")
    doc, chunks = read_glb(input_path)
    binary = bytearray(get_binary(doc, chunks))
    normalize_float_source_accessors(doc, binary, int(source_count))
    count = validate(doc, binary, int(source_count))
    bin_padding = b"\0" * ((-len(binary)) % 4)
    chunks = [(kind, (bytes(binary) + bin_padding) if kind == BIN_CHUNK else payload)
              for kind, payload in chunks]
    extras = {"uvwSourceTopology": str(topology_id),
              "uvwSourceTopologyVersion": str(topology_version),
              "uvwSourceVertexCount": int(source_count)}
    def apply_extras(owner, label):
        target = owner.setdefault("extras", {})
        for key, value in extras.items():
            if key in target and target[key] != value:
                raise GlbContractError(
                    f"Conflicting {key} in {label}: existing={target[key]!r}, requested={value!r}"
                )
        target.update(extras)

    apply_extras(doc.setdefault("asset", {}), "asset.extras")
    for mesh_index, mesh in enumerate(doc.get("meshes", [])):
        apply_extras(mesh, f"mesh[{mesh_index}].extras")
        for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
            apply_extras(primitive, f"mesh[{mesh_index}].primitive[{primitive_index}].extras")
    payload = json.dumps(doc, ensure_ascii=False, separators=(",", ":")).encode()
    payload += b" " * ((-len(payload)) % 4)
    out, seen = bytearray(struct.pack("<III", MAGIC, VERSION, 0)), False
    for kind, chunk in chunks:
        if kind == JSON_CHUNK:
            chunk, seen = payload, True
        out += struct.pack("<II", len(chunk), kind) + chunk
    if not seen:
        raise GlbContractError("JSON chunk missing during rewrite")
    struct.pack_into("<I", out, 8, len(out))
    destination = Path(output_path)
    destination.parent.mkdir(parents=True, exist_ok=True)
    temporary = destination.with_name(destination.name + ".uvw-tmp")
    try:
        temporary.write_bytes(out)
        check_doc, check_chunks = read_glb(temporary)
        if validate(check_doc, get_binary(check_doc, check_chunks), int(source_count)) != count:
            raise GlbContractError("GLB primitive count changed during rewrite")
        os.replace(temporary, destination)
    finally:
        if temporary.exists():
            temporary.unlink()
    return count


def _validate_per_mesh_source_contract(doc, binary, resolved):
    """Validate source accessors and ensure their semantic domains are unambiguous."""
    meshes, accessors = doc.get("meshes", []), doc.get("accessors", [])
    source_accessor_domains = {}
    source_values = {}
    non_source_accessors = set()
    total = 0
    for mesh_index, mesh in enumerate(meshes):
        contract = resolved[mesh_index]
        source_count = contract["uvwSourceVertexCount"]
        primitives = mesh.get("primitives", [])
        if not primitives:
            raise GlbContractError(f"glTF mesh {mesh_index} has no primitives")
        for primitive_index, primitive in enumerate(primitives):
            attrs = primitive.get("attributes", {})
            if "POSITION" not in attrs or ATTRIBUTE not in attrs:
                raise GlbContractError(
                    f"Mesh {mesh_index} primitive {primitive_index} lacks POSITION or {ATTRIBUTE}"
                )
            for semantic, accessor_index in attrs.items():
                if semantic != ATTRIBUTE:
                    non_source_accessors.add(int(accessor_index))
            if "indices" in primitive:
                non_source_accessors.add(int(primitive["indices"]))
            pos_index = int(attrs["POSITION"])
            if pos_index < 0 or pos_index >= len(accessors):
                raise GlbContractError("Invalid POSITION accessor")
            pos = accessors[pos_index]
            if (pos.get("type") != "VEC3" or pos.get("componentType") != 5126
                    or pos.get("normalized", False)):
                raise GlbContractError("POSITION must be a non-normalized FLOAT VEC3 accessor")
            source_accessor = int(attrs[ATTRIBUTE])
            component, count, stride, start = resolve_source_accessor(
                doc, binary, source_accessor)
            if count != int(pos.get("count", 0)):
                raise GlbContractError(
                    f"Mesh {mesh_index} source-ID count {count} != POSITION count {pos.get('count')}"
                )
            domain = (contract["uvwSourceTopology"],
                      contract["uvwSourceTopologyVersion"], source_count)
            previous = source_accessor_domains.get(source_accessor)
            if previous is not None and previous != domain:
                raise GlbContractError(
                    f"Source-ID accessor {source_accessor} is shared across different topology domains"
                )
            source_accessor_domains[source_accessor] = domain
            values = tuple(
                struct.unpack_from(FORMAT[component], binary, start + vertex * stride)[0]
                for vertex in range(count)
            )
            if any(source_id >= source_count for source_id in values):
                invalid = next(source_id for source_id in values if source_id >= source_count)
                raise GlbContractError(
                    f"Mesh {mesh_index} source ID {invalid} outside [0, {source_count})"
                )
            previous_values = source_values.get(source_accessor)
            if previous_values is not None and previous_values != values:
                raise GlbContractError("Shared source-ID accessor resolved to inconsistent values")
            source_values[source_accessor] = values
            total += 1
    shared = set(source_accessor_domains).intersection(non_source_accessors)
    if shared:
        raise GlbContractError(
            "Source-ID accessor is also referenced by a non-source attribute or index buffer"
        )
    if total == 0:
        raise GlbContractError("No mesh primitives found")
    return total, source_values


def inject_per_mesh(input_path, output_path, metadata_by_mesh):
    """Inject independent source-topology contracts per exported glTF mesh.

    metadata_by_mesh keys may be Blender object names or mesh datablock names.
    Every exported mesh must resolve to one unambiguous contract. Unlike
    inject(), this deliberately does not write a global asset.extras topology.
    """
    if not isinstance(metadata_by_mesh, dict) or not metadata_by_mesh:
        raise GlbContractError("Per-mesh source metadata is required")
    normalized = {}
    for key, value in metadata_by_mesh.items():
        if not isinstance(key, str) or not key.strip() or not isinstance(value, dict):
            raise GlbContractError("Per-mesh metadata keys and values are invalid")
        topology_id = str(value.get("topology_id", "")).strip()
        topology_version = str(value.get("topology_version", "")).strip()
        source_count = value.get("source_vertex_count")
        if (not topology_id or not topology_version or isinstance(source_count, bool)
                or not isinstance(source_count, int) or source_count <= 0
                or source_count > 0x100000000):
            raise GlbContractError(f"Invalid source-topology contract for mesh alias {key!r}")
        normalized[key] = {
            "uvwSourceTopology": topology_id,
            "uvwSourceTopologyVersion": topology_version,
            "uvwSourceVertexCount": source_count,
        }

    doc, chunks = read_glb(input_path)
    meshes = doc.get("meshes", [])
    if not meshes:
        raise GlbContractError("No glTF meshes found")
    binary = bytearray(get_binary(doc, chunks))
    max_source_count = max(item["uvwSourceVertexCount"] for item in normalized.values())
    normalize_float_source_accessors(doc, binary, max_source_count)

    resolved = {}
    nodes = doc.get("nodes", [])
    for mesh_index, mesh in enumerate(meshes):
        aliases = {mesh.get("name", "")}
        aliases.update(node.get("name", "") for node in nodes
                       if node.get("mesh") == mesh_index and isinstance(node.get("name", ""), str))
        keys = {key for key in aliases if key in normalized}
        if not keys:
            raise GlbContractError(
                f"glTF mesh {mesh_index} ({mesh.get('name', '')!r}) has no per-mesh source metadata"
            )
        contracts = {tuple(sorted(normalized[key].items())) for key in keys}
        if len(contracts) != 1:
            raise GlbContractError(f"Conflicting source metadata aliases for glTF mesh {mesh_index}")
        resolved[mesh_index] = dict(next(iter(contracts)))

    primitive_count, source_values = _validate_per_mesh_source_contract(doc, binary, resolved)

    asset_extras = doc.get("asset", {}).get("extras", {})
    if any(key in asset_extras for key in (
            "uvwSourceTopology", "uvwSourceTopologyVersion", "uvwSourceVertexCount")):
        raise GlbContractError(
            "Per-mesh source metadata cannot coexist with global asset.extras topology metadata"
        )

    def apply_extras(owner, contract, label):
        target = owner.setdefault("extras", {})
        for key, value in contract.items():
            if key in target and target[key] != value:
                raise GlbContractError(
                    f"Conflicting {key} in {label}: existing={target[key]!r}, requested={value!r}"
                )
        target.update(contract)

    for mesh_index, mesh in enumerate(meshes):
        contract = resolved[mesh_index]
        apply_extras(mesh, contract, f"mesh[{mesh_index}].extras")
        for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
            apply_extras(primitive, contract, f"mesh[{mesh_index}].primitive[{primitive_index}].extras")

    bin_padding = b"\0" * ((-len(binary)) % 4)
    chunks = [(kind, (bytes(binary) + bin_padding) if kind == BIN_CHUNK else payload)
              for kind, payload in chunks]
    payload = json.dumps(doc, ensure_ascii=False, separators=(",", ":")).encode()
    payload += b" " * ((-len(payload)) % 4)
    out, seen = bytearray(struct.pack("<III", MAGIC, VERSION, 0)), False
    for kind, chunk in chunks:
        if kind == JSON_CHUNK:
            chunk, seen = payload, True
        out += struct.pack("<II", len(chunk), kind) + chunk
    if not seen:
        raise GlbContractError("JSON chunk missing during per-mesh rewrite")
    struct.pack_into("<I", out, 8, len(out))
    destination = Path(output_path)
    destination.parent.mkdir(parents=True, exist_ok=True)
    temporary = destination.with_name(destination.name + ".uvw-tmp")
    try:
        temporary.write_bytes(out)
        check_doc, check_chunks = read_glb(temporary)
        check_binary = get_binary(check_doc, check_chunks)
        if len(check_doc.get("meshes", [])) != len(resolved):
            raise GlbContractError("glTF mesh count changed during per-mesh rewrite")
        checked_count, checked_source_values = _validate_per_mesh_source_contract(
            check_doc, check_binary, resolved)
        if checked_count != primitive_count or checked_source_values != source_values:
            raise GlbContractError("Per-mesh source correspondence changed during rewrite")
        for mesh_index, contract in resolved.items():
            mesh = check_doc["meshes"][mesh_index]
            extras = mesh.get("extras", {})
            if any(extras.get(key) != value for key, value in contract.items()):
                raise GlbContractError("Per-mesh source metadata failed round-trip validation")
            for primitive in mesh.get("primitives", []):
                primitive_extras = primitive.get("extras", {})
                if any(primitive_extras.get(key) != value for key, value in contract.items()):
                    raise GlbContractError("Per-primitive source metadata failed round-trip validation")
        os.replace(temporary, destination)
    finally:
        if temporary.exists():
            temporary.unlink()
    return sum(len(mesh.get("primitives", [])) for mesh in meshes)

MORPH_CATEGORIES = {"Body", "Face", "Expression", "Custom", "Muscle"}

def validate_morph_contract(doc, binary):
    accessors, views = doc.get("accessors", []), doc.get("bufferViews", [])
    total, seen = 0, {}
    for mi, mesh in enumerate(doc.get("meshes", [])):
        extras = mesh.get("extras", {})
        names, metadata = extras.get("targetNames"), extras.get("uvwMorphTargets")
        if names is not None and (not isinstance(names, list) or any(not isinstance(n,str) or not n for n in names)):
            raise GlbContractError(f"Mesh {mi} targetNames must be an array of non-empty strings")
        if metadata is not None and not isinstance(metadata, list):
            raise GlbContractError(f"Mesh {mi} uvwMorphTargets must be an array")
        expected = None
        for pi, primitive in enumerate(mesh.get("primitives", [])):
            targets = primitive.get("targets", [])
            if not isinstance(targets, list): raise GlbContractError(f"Mesh {mi} primitive {pi} targets must be an array")
            if expected is None: expected = len(targets)
            elif expected != len(targets): raise GlbContractError(f"Mesh {mi} primitives have inconsistent morph target counts")
            pos = primitive.get("attributes", {}).get("POSITION", -1)
            if not isinstance(pos, int) or pos < 0 or pos >= len(accessors): raise GlbContractError("Morph base POSITION invalid")
            base = accessors[pos]
            if base.get("type") != "VEC3" or base.get("componentType") != 5126: raise GlbContractError("Morph base POSITION must be FLOAT VEC3")
            for ti, target in enumerate(targets):
                if not isinstance(target, dict) or "POSITION" not in target: raise GlbContractError(f"Mesh {mi} morph {ti} lacks POSITION")
                for semantic in ("POSITION", "NORMAL", "TANGENT"):
                    if semantic not in target: continue
                    ai = target[semantic]
                    if not isinstance(ai, int) or ai < 0 or ai >= len(accessors): raise GlbContractError("Morph delta accessor invalid")
                    acc = accessors[ai]
                    if acc.get("type") != "VEC3" or acc.get("componentType") != 5126 or acc.get("normalized",False) or "bufferView" not in acc or "sparse" in acc or int(acc.get("count",0)) != int(base.get("count",0)):
                        raise GlbContractError(f"Morph {semantic} must be dense FLOAT VEC3 matching POSITION count")
                    vi=int(acc["bufferView"])
                    if vi<0 or vi>=len(views): raise GlbContractError("Morph delta bufferView invalid")
                    view=views[vi]
                    if int(view.get("buffer",0))!=0: raise GlbContractError("Morph delta must use embedded buffer 0")
                    count=int(acc["count"]); vs=int(view.get("byteOffset",0)); start=vs+int(acc.get("byteOffset",0)); stride=int(view.get("byteStride",12)); end=start+(count-1)*stride+12; ve=vs+int(view.get("byteLength",0))
                    if count<=0 or stride<12 or stride%4 or start%4 or start<vs or end>ve or end>len(binary): raise GlbContractError("Morph delta exceeds bufferView")
                    for v in range(count):
                        if any(not math.isfinite(x) for x in struct.unpack_from("<3f",binary,start+v*stride)): raise GlbContractError("Morph delta contains non-finite values")
                total+=1
        if expected is not None and (names is not None or metadata is not None):
            if names is not None and len(names)!=expected: raise GlbContractError(f"Mesh {mi} targetNames count mismatch")
            if metadata is not None and len(metadata)!=expected: raise GlbContractError(f"Mesh {mi} uvwMorphTargets count mismatch")
            if "weights" in mesh:
                weights=mesh["weights"]
                if not isinstance(weights,list) or len(weights)!=expected or any(isinstance(w,bool) or not isinstance(w,(int,float)) or not math.isfinite(w) for w in weights):
                    raise GlbContractError(f"Mesh {mi} default morph weights are invalid")
            for node_index,node in enumerate(doc.get("nodes",[])):
                if node.get("mesh")==mi and "weights" in node:
                    weights=node["weights"]
                    if not isinstance(weights,list) or len(weights)!=expected or any(isinstance(w,bool) or not isinstance(w,(int,float)) or not math.isfinite(w) for w in weights):
                        raise GlbContractError(f"Node {node_index} morph weight override is invalid")
            if metadata is not None:
                for target_index,item in enumerate(metadata):
                    if not isinstance(item,dict): raise GlbContractError("Morph metadata entry must be an object")
                    mid,cat=item.get("morphId"),item.get("category")
                    if names is not None and "name" in item and item["name"] != names[target_index]:
                        raise GlbContractError("Morph metadata name does not match targetNames order")
                    if not isinstance(mid,str) or not mid.strip(): raise GlbContractError("Morph metadata has empty morphId")
                    if cat not in MORPH_CATEGORIES: raise GlbContractError(f"Unsupported morph category: {cat!r}")
                    vals=[]
                    for key,default in (("defaultWeight",0.0),("minWeight",0.0),("maxWeight",1.0)):
                        val=item.get(key,default)
                        if isinstance(val,bool) or not isinstance(val,(int,float)) or not math.isfinite(val): raise GlbContractError(f"Morph {key} must be finite")
                        vals.append(float(val))
                    d,lo,hi=vals
                    if lo>hi or d<lo or d>hi: raise GlbContractError("Morph metadata has invalid weight range")
                    tags=item.get("expressionTags",[])
                    if not isinstance(tags,list) or any(not isinstance(t,str) or not t for t in tags): raise GlbContractError("Morph expressionTags invalid")
                    effective_name=item.get("name", names[target_index] if names is not None else None)
                    signature=(effective_name,cat,d,lo,hi,tuple(tags))
                    if mid in seen:
                        previous_signature, mesh_indices = seen[mid]
                        if mi in mesh_indices or previous_signature != signature:
                            raise GlbContractError("Morph ID is duplicated without identical cross-mesh semantics")
                        mesh_indices.add(mi)
                    else:
                        seen[mid]=(signature,{mi})
    return total

def count_semantic_morph_sliders(doc):
    return len({
        item["morphId"]
        for mesh in doc.get("meshes", [])
        for item in mesh.get("extras", {}).get("uvwMorphTargets", [])
        if isinstance(item, dict) and isinstance(item.get("morphId"), str)
    })


def inject_morph_metadata(glb_path, metadata_by_mesh):
    """Attach ordered UVW morph semantics, matching object or mesh datablock names."""
    doc,chunks=read_glb(glb_path); matched=set(); matched_records=[]
    for mesh_index,mesh in enumerate(doc.get("meshes",[])):
        candidates={mesh.get("name","")}
        for node in doc.get("nodes",[]):
            if node.get("mesh")==mesh_index and isinstance(node.get("name"),str):
                candidates.add(node["name"])
        keys=candidates.intersection(metadata_by_mesh)
        if not keys: continue
        records=metadata_by_mesh[next(iter(keys))]
        if any(metadata_by_mesh[key]!=records for key in keys):
            raise GlbContractError(f"Conflicting Shape Key metadata aliases for mesh {mesh_index}")
        extras=mesh.setdefault("extras",{}); names=extras.get("targetNames")
        if names is None: names=[r.get("name") for r in records]; extras["targetNames"]=names
        if not isinstance(names,list) or len(names)!=len(records): raise GlbContractError(f"Mesh {mesh_index} targetNames count mismatch")
        if any(r.get("name")!=names[i] for i,r in enumerate(records)): raise GlbContractError(f"Mesh {mesh_index} shape-key order mismatch")
        if "uvwMorphTargets" in extras and extras["uvwMorphTargets"]!=records: raise GlbContractError(f"Mesh {mesh_index} conflicting morph metadata")
        extras["uvwMorphTargets"]=records
        matched.update(key for key in keys if metadata_by_mesh[key]==records)
        matched_records.append(records)
    # Object and mesh datablock names are aliases for one authored Shape Key set.
    for key,records in metadata_by_mesh.items():
        if key in matched or records in matched_records: matched.add(key)
    missing=set(metadata_by_mesh)-matched
    if missing: raise GlbContractError("Exported meshes missing: "+", ".join(sorted(missing)))
    payload=json.dumps(doc,ensure_ascii=False,separators=(",",":")).encode(); payload+=b" "*((-len(payload))%4)
    out,seen=bytearray(struct.pack("<III",MAGIC,VERSION,0)),False
    for kind,chunk in chunks:
        if kind==JSON_CHUNK: chunk,seen=payload,True
        out+=struct.pack("<II",len(chunk),kind)+chunk
    if not seen: raise GlbContractError("GLB JSON chunk missing")
    struct.pack_into("<I",out,8,len(out))
    dst=Path(glb_path); tmp=dst.with_name(dst.name+".morph-tmp")
    try:
        tmp.write_bytes(out); checked,cs=read_glb(tmp); validate_morph_contract(checked,get_binary(checked,cs)); os.replace(tmp,dst)
    finally:
        if tmp.exists(): tmp.unlink()


def _validate_texcoord_accessor(doc, binary, accessor_index, position_count, label):
    accessors, views = doc.get("accessors", []), doc.get("bufferViews", [])
    if not isinstance(accessor_index, int) or isinstance(accessor_index, bool) or not 0 <= accessor_index < len(accessors):
        raise GlbContractError(f"{label} references an invalid accessor")
    accessor = accessors[accessor_index]
    component, normalized = accessor.get("componentType"), accessor.get("normalized", False)
    if accessor.get("type") != "VEC2" or component not in (5121, 5123, 5126):
        raise GlbContractError(f"{label} must be FLOAT/normalized-UNSIGNED VEC2")
    if (component == 5126 and normalized) or (component in (5121, 5123) and not normalized):
        raise GlbContractError(f"{label} has an invalid normalized flag")
    if int(accessor.get("count", 0)) != position_count:
        raise GlbContractError(f"{label} count does not match POSITION")
    if "bufferView" not in accessor or "sparse" in accessor:
        raise GlbContractError(f"{label} sparse or implicit accessor is unsupported")
    view_index = int(accessor["bufferView"])
    if not 0 <= view_index < len(views):
        raise GlbContractError(f"{label} references an invalid bufferView")
    view = views[view_index]
    if int(view.get("buffer", 0)) != 0:
        raise GlbContractError(f"{label} must use embedded buffer 0")
    width = {5121: 1, 5123: 2, 5126: 4}[component]
    size = width * 2
    view_start, view_length = int(view.get("byteOffset", 0)), int(view.get("byteLength", 0))
    start = view_start + int(accessor.get("byteOffset", 0))
    stride = int(view.get("byteStride", size))
    end = start + (position_count - 1) * stride + size
    if (view_start < 0 or view_length <= 0 or start < view_start or stride < size or
            stride % width or start % width or end > view_start + view_length or end > len(binary)):
        raise GlbContractError(f"{label} exceeds bufferView or has invalid stride")
    fmt = "<2f" if component == 5126 else ("<2B" if component == 5121 else "<2H")
    minimum, maximum = [math.inf, math.inf], [-math.inf, -math.inf]
    divisor = 255.0 if component == 5121 else (65535.0 if component == 5123 else 1.0)
    for vertex in range(position_count):
        values = struct.unpack_from(fmt, binary, start + vertex * stride)
        values = [float(value) / divisor for value in values]
        if any(not math.isfinite(value) for value in values):
            raise GlbContractError(f"{label} contains non-finite coordinates")
        for axis in range(2):
            minimum[axis] = min(minimum[axis], values[axis])
            maximum[axis] = max(maximum[axis], values[axis])
    return {"min": minimum, "max": maximum,
            "span": [maximum[axis] - minimum[axis] for axis in range(2)]}


def validate_skin_uv_contract(doc, binary, head_uv_set=0, body_uv_set=0):
    """Verify HeadMat/BodyMat roles and each primitive's requested UV channel."""
    roles = {"head": [], "body": []}
    for index, material in enumerate(doc.get("materials", [])):
        name = str(material.get("name", "")).lower()
        if "headmat" in name or "headskin" in name: roles["head"].append(index)
        if "bodymat" in name or "bodyskin" in name: roles["body"].append(index)
    for role in ("head", "body"):
        if len(roles[role]) != 1:
            raise GlbContractError(f"Expected exactly one {role.title()}Skin material role; found {len(roles[role])}")
    result = {}
    for role, uv_set in (("head", head_uv_set), ("body", body_uv_set)):
        if isinstance(uv_set, bool) or not isinstance(uv_set, int) or uv_set not in (0, 1, 2):
            raise GlbContractError(f"{role}_tex_coord_set must be 0, 1, or 2")
        material_index, semantic, uses = roles[role][0], f"TEXCOORD_{uv_set}", 0
        uv_min, uv_max = [math.inf, math.inf], [-math.inf, -math.inf]
        for mesh_index, mesh in enumerate(doc.get("meshes", [])):
            for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
                if int(primitive.get("material", 0)) != material_index: continue
                uses += 1
                attrs = primitive.get("attributes", {})
                if semantic not in attrs:
                    raise GlbContractError(f"{role.title()}Skin mesh {mesh_index} primitive {primitive_index} lacks {semantic}")
                accessors = doc.get("accessors", [])
                pos = attrs.get("POSITION", -1)
                if not isinstance(pos, int) or not 0 <= pos < len(accessors):
                    raise GlbContractError(f"{role.title()}Skin primitive has invalid POSITION")
                bounds = _validate_texcoord_accessor(doc, binary, attrs[semantic],
                    int(accessors[pos].get("count", 0)), f"{role.title()}Skin {semantic}")
                for axis in range(2):
                    uv_min[axis] = min(uv_min[axis], bounds["min"][axis])
                    uv_max[axis] = max(uv_max[axis], bounds["max"][axis])
        if uses == 0:
            raise GlbContractError(f"{role.title()}Skin material is not used by any mesh primitive")
        result[role] = {"material_index": material_index, "tex_coord_set": uv_set, "primitive_count": uses,
                        "uv_bounds": {"min": uv_min, "max": uv_max,
                                      "span": [uv_max[axis] - uv_min[axis] for axis in range(2)]}}
    return result


def collect_semantic_morphs(doc):
    """Return one canonical semantic definition per stable slider ID."""
    definitions = {}
    for mesh_index, mesh in enumerate(doc.get("meshes", [])):
        extras = mesh.get("extras", {})
        target_count = max((len(p.get("targets", [])) for p in mesh.get("primitives", [])), default=0)
        metadata, names = extras.get("uvwMorphTargets"), extras.get("targetNames")
        if target_count and (not isinstance(metadata, list) or len(metadata) != target_count):
            raise GlbContractError(f"Mesh {mesh_index} has morph targets without complete UVW semantic metadata")
        if not target_count: continue
        if not isinstance(names, list) or len(names) != target_count:
            raise GlbContractError(f"Mesh {mesh_index} morph targets require ordered targetNames")
        for index, item in enumerate(metadata):
            morph_id = item.get("morphId")
            if not isinstance(morph_id, str) or not morph_id.strip():
                raise GlbContractError(f"Mesh {mesh_index} morph {index} has no stable morphId")
            signature = {
                "morph_id": morph_id, "name": item.get("name", names[index]),
                "category": item.get("category"),
                "default_weight": float(item.get("defaultWeight", 0.0)),
                "min_weight": float(item.get("minWeight", 0.0)),
                "max_weight": float(item.get("maxWeight", 1.0)),
                "expression_tags": list(item.get("expressionTags", [])),
            }
            previous = definitions.get(morph_id)
            if previous is not None and previous != signature:
                raise GlbContractError(f"Morph ID {morph_id!r} has conflicting semantics within one gender")
            definitions[morph_id] = signature
    return definitions
