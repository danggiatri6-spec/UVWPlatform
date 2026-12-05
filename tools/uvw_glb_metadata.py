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
    if count <= 0 or stride < width or stride % width or start < int(view.get("byteOffset", 0)) or end > len(binary) or end > int(view.get("byteOffset", 0)) + int(view.get("byteLength", 0)):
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
            pos_count = int(accessors[pos].get("count", 0))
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
    bin_padding = b"\\0" * ((-len(binary)) % 4)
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
