"""Audit a real MPFB2 GLB/MHCLO/OBJ source-correspondence bundle."""
from __future__ import annotations

import argparse
import json
import math
import struct
import sys
from pathlib import Path

try:
    from uvw_glb_metadata import (
        ATTRIBUTE, FORMAT, GlbContractError, get_binary, read_glb,
        resolve_source_accessor,
    )
    from uvw_source_vertex_map import read_obj_positions
except ImportError:
    from tools.uvw_glb_metadata import (
        ATTRIBUTE, FORMAT, GlbContractError, get_binary, read_glb,
        resolve_source_accessor,
    )
    from tools.uvw_source_vertex_map import read_obj_positions


def _mesh_contract(mesh, mesh_index):
    keys = ("uvwSourceTopology", "uvwSourceTopologyVersion", "uvwSourceVertexCount")

    def read_contract(owner, label):
        if not isinstance(owner, dict) or any(key not in owner for key in keys):
            raise GlbContractError(f"GLB mesh {mesh_index} {label} has missing/incomplete source-topology metadata")
        topology, version, count = (owner[key] for key in keys)
        if not isinstance(topology, str) or not topology or not isinstance(version, str) or not version:
            raise GlbContractError(f"GLB mesh {mesh_index} {label} has invalid topology ID/version")
        if isinstance(count, bool) or not isinstance(count, int) or count <= 0:
            raise GlbContractError(f"GLB mesh {mesh_index} {label} has invalid source vertex count")
        return topology, version, count

    mesh_contract = read_contract(mesh.get("extras", {}), "mesh")
    for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
        primitive_contract = read_contract(primitive.get("extras", {}),
                                            f"primitive {primitive_index}")
        if primitive_contract != mesh_contract:
            raise GlbContractError(
                f"GLB mesh {mesh_index} primitive {primitive_index} conflicts with mesh source metadata"
            )
    topology, version, count = mesh_contract
    return {"topology_id": topology, "topology_version": version, "source_vertex_count": count}

def _primitive_source_ids(doc, binary, mesh, mesh_index, contract, check_duplicate_positions=False):
    accessors = doc.get("accessors", [])
    result = {}
    for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
        attrs = primitive.get("attributes", {})
        if not isinstance(attrs, dict) or "POSITION" not in attrs:
            continue
        try:
            position_count, position_stride, position_start = _position_accessor_slice(
                doc, binary, int(attrs["POSITION"]))
        except (GlbContractError, ValueError, TypeError):
            # GlbVrmImporter skips primitives whose POSITION accessor cannot be resolved.
            continue
        if ATTRIBUTE not in attrs:
            raise GlbContractError(
                f"Importable GLB mesh {mesh_index} primitive {primitive_index} lacks source IDs"
            )
        component, count, stride, start = resolve_source_accessor(
            doc, binary, int(attrs[ATTRIBUTE]))
        if count != position_count:
            raise GlbContractError(
                f"GLB mesh {mesh_index} primitive {primitive_index} source-ID count differs from POSITION"
            )
        values = [struct.unpack_from(FORMAT[component], binary, start + i * stride)[0]
                  for i in range(count)]
        invalid = next((value for value in values if value >= contract["source_vertex_count"]), None)
        if invalid is not None:
            raise GlbContractError(
                f"GLB mesh {mesh_index} primitive {primitive_index} source ID {invalid} is outside its topology domain"
            )
        if check_duplicate_positions:
            first_position_by_source = {}
            for vertex, source_id in enumerate(values):
                position = struct.unpack_from("<3f", binary, position_start + vertex * position_stride)
                if source_id in first_position_by_source:
                    reference = first_position_by_source[source_id]
                    distance_squared = sum((position[axis] - reference[axis]) ** 2 for axis in range(3))
                    if (not all(math.isfinite(value) for value in position + reference)
                            or distance_squared > 1e-12):
                        raise GlbContractError(
                            f"GLB mesh {mesh_index} primitive {primitive_index} source ID {source_id} "
                            "maps to render vertices with inconsistent positions"
                        )
                else:
                    first_position_by_source[source_id] = position
        result[primitive_index] = {
            "primitive_index": primitive_index, "render_vertex_count": count,
            "source_id_min": min(values), "source_id_max": max(values),
            "unique_source_ids": len(set(values)), "_source_ids": values,
        }
    if not result:
        raise GlbContractError(f"GLB mesh {mesh_index} has no importable primitives with source IDs")
    return result

def _position_accessor_slice(doc, binary, accessor_index):
    accessors, views = doc.get("accessors", []), doc.get("bufferViews", [])
    if accessor_index < 0 or accessor_index >= len(accessors):
        raise GlbContractError("Invalid POSITION accessor index")
    accessor = accessors[accessor_index]
    if (accessor.get("componentType") != 5126 or accessor.get("type") != "VEC3"
            or accessor.get("normalized", False) or "bufferView" not in accessor
            or "sparse" in accessor):
        raise GlbContractError("POSITION must be a dense non-normalized FLOAT VEC3 accessor")
    view_index = int(accessor["bufferView"])
    if view_index < 0 or view_index >= len(views):
        raise GlbContractError("Invalid POSITION bufferView")
    view = views[view_index]
    if int(view.get("buffer", 0)) != 0:
        raise GlbContractError("POSITION must use embedded buffer 0")
    count = int(accessor.get("count", 0))
    width = 12
    stride = int(view.get("byteStride", width))
    view_start = int(view.get("byteOffset", 0))
    start = view_start + int(accessor.get("byteOffset", 0))
    view_end = view_start + int(view.get("byteLength", 0))
    end = start + (count - 1) * stride + width
    if (count <= 0 or stride < width or stride % 4 or start % 4
            or start < view_start or end > view_end or end > len(binary)):
        raise GlbContractError("POSITION accessor exceeds bufferView or has invalid stride/count")
    return count, stride, start


def _read_position_count(doc, binary, accessor_index):
    return _position_accessor_slice(doc, binary, accessor_index)[0]


def _body_triangle_source_keys(doc, binary, primitive, source_ids):
    if primitive.get("mode", 4) != 4:
        raise GlbContractError("Selected body primitive must use glTF TRIANGLES mode")
    if "indices" not in primitive:
        indices = list(range(len(source_ids)))
    else:
        component, count, stride, start = resolve_source_accessor(
            doc, binary, int(primitive["indices"]))
        if component not in (5121, 5123, 5125) or count % 3:
            raise GlbContractError("Selected body primitive indices must be unsigned scalar triangles")
        indices = [struct.unpack_from(FORMAT[component], binary, start + i * stride)[0]
                   for i in range(count)]
    if len(indices) % 3 or any(index >= len(source_ids) for index in indices):
        raise GlbContractError("Selected body primitive contains invalid triangle indices")
    keys = []
    for offset in range(0, len(indices), 3):
        keys.append(tuple(sorted(source_ids[index] for index in indices[offset:offset + 3])))
    counts = {}
    for key in keys:
        counts[key] = counts.get(key, 0) + 1
    return {key for key, count in counts.items() if count == 1}, {
        key for key, count in counts.items() if count > 1
    }

def _parse_mhclo(path, body_source_count):
    basemesh = None
    fits = []
    deleted = set()
    section = None
    declared_fit_count = None
    section_fit_count = 0

    def finish_fit_section(line_number):
        if section == "verts" and declared_fit_count is not None and section_fit_count != declared_fit_count:
            raise GlbContractError(
                f"MHCLO line {line_number}: verts declares {declared_fit_count} fit records "
                f"but contains {section_fit_count}"
            )

    with Path(path).open("r", encoding="utf-8", errors="strict") as stream:
        for line_number, line in enumerate(stream, 1):
            # Match splitWords(): a standalone '#' token starts a comment.
            words = line.split()
            if not words:
                finish_fit_section(line_number)
                section = None
                continue
            if words[0] == "#":
                continue
            # Runtime importer permits the MPFB name declaration between fit rows.
            if words[0] == "name":
                continue
            # Section directives are valid after a preceding section without
            # requiring a blank line (matching MPFB2's token-based parser).
            if words[0] == "basemesh":
                finish_fit_section(line_number)
                if len(words) != 2 or basemesh is not None:
                    raise GlbContractError(f"MHCLO line {line_number}: invalid/duplicate basemesh")
                basemesh = words[1]
                section = None
                continue
            if words[0] == "verts":
                finish_fit_section(line_number)
                if len(words) != 2 or not words[1].isdigit() or int(words[1]) <= 0:
                    raise GlbContractError(f"MHCLO line {line_number}: invalid verts declaration")
                declared_fit_count = int(words[1])
                section_fit_count = 0
                section = "verts"
                continue
            if words[0] == "delete_verts":
                finish_fit_section(line_number)
                if len(words) != 1:
                    raise GlbContractError(f"MHCLO line {line_number}: malformed delete_verts declaration")
                section = "delete_verts"
                continue
            if section == "verts":
                if words[0] in ("material",) or words[0].startswith("vertexboneweights"):
                    continue
                try:
                    first_ref = int(words[0])
                except ValueError:
                    finish_fit_section(line_number)
                    section = None
                    continue
                weighted = len(words) != 1
                if not weighted:
                    refs = [first_ref]
                else:
                    if len(words) < 9:
                        raise GlbContractError(f"MHCLO line {line_number}: weighted fit requires 9 fields")
                    try:
                        refs = [int(value) for value in words[:3]]
                        weights = [float(value) for value in words[3:6]]
                        offsets = [float(value) for value in words[6:9]]
                    except ValueError as exc:
                        raise GlbContractError(f"MHCLO line {line_number}: malformed weighted fit record") from exc
                    if (not all(math.isfinite(value) for value in weights)
                            or abs(sum(weights) - 1.0) > 1e-3):
                        raise GlbContractError(f"MHCLO line {line_number}: invalid barycentric weights")
                    if not all(math.isfinite(value) for value in offsets):
                        raise GlbContractError(f"MHCLO line {line_number}: non-finite fit offset")
                if any(value < 0 or value >= body_source_count for value in refs):
                    raise GlbContractError(f"MHCLO line {line_number}: body reference outside body OBJ source domain")
                fits.append({"line": line_number, "body_source_vertices": refs, "weighted": weighted})
                section_fit_count += 1
                continue
            if section == "delete_verts":
                i = 0
                while i < len(words):
                    try:
                        first = int(words[i])
                    except ValueError as exc:
                        if i == 0:
                            section = None
                            break
                        raise GlbContractError(f"MHCLO line {line_number}: malformed delete_verts list") from exc
                    i += 1
                    last = first
                    if i < len(words) and words[i] == "-":
                        if i + 1 >= len(words):
                            raise GlbContractError(f"MHCLO line {line_number}: incomplete delete_verts range")
                        try:
                            last = int(words[i + 1])
                        except ValueError as exc:
                            raise GlbContractError(f"MHCLO line {line_number}: invalid delete_verts range endpoint") from exc
                        i += 2
                    if first < 0 or last < first or last >= body_source_count:
                        raise GlbContractError(f"MHCLO line {line_number}: delete_verts outside body source domain")
                    deleted.update(range(first, last + 1))
    finish_fit_section(line_number if "line_number" in locals() else 1)
    if not basemesh:
        raise GlbContractError("MHCLO is missing its basemesh declaration")
    if not fits:
        raise GlbContractError("MHCLO contains no clothing fit records")
    return {"basemesh": basemesh, "fit_record_count": len(fits),
            "body_source_reference_count": sum(len(item["body_source_vertices"]) for item in fits),
            "delete_vertex_count": len(deleted), "delete_vertex_max": max(deleted) if deleted else None,
            "fit_records": fits}


def _materials_for_mesh(doc, mesh, mesh_index):
    materials = doc.get("materials", [])
    result = []
    for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
        if not materials and "material" not in primitive:
            result.append({"primitive_index": primitive_index, "material_index": None,
                           "material_name": "DefaultGlbMaterial"})
            continue
        material_index = int(primitive.get("material", 0))
        if material_index < 0 or material_index >= len(materials):
            raise GlbContractError(f"GLB mesh {mesh_index} primitive {primitive_index} has invalid material index")
        result.append({"primitive_index": primitive_index, "material_index": material_index,
                       "material_name": str(materials[material_index].get("name", ""))})
    return result


def audit(args):
    doc, chunks = read_glb(args.glb)
    binary = get_binary(doc, chunks)
    meshes = doc.get("meshes", [])
    # The UVW importer emits one runtime MeshData per glTF primitive.
    runtime_meshes = []
    accessors = doc.get("accessors", [])
    for mesh_index, mesh in enumerate(meshes):
        for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
            attrs = primitive.get("attributes", {})
            if not isinstance(attrs, dict) or "POSITION" not in attrs:
                continue
            position_index = int(attrs["POSITION"])
            try:
                _read_position_count(doc, binary, position_index)
            except (GlbContractError, ValueError, TypeError):
                continue
            runtime_meshes.append((mesh_index, primitive_index, primitive))
    if args.body_mesh_index >= len(runtime_meshes) or args.clothing_mesh_index >= len(runtime_meshes):
        raise GlbContractError(
            f"Viewer mesh index outside imported primitive range [0, {len(runtime_meshes)})"
        )
    body_glb_mesh_index, body_primitive_index, _ = runtime_meshes[args.body_mesh_index]
    clothing_glb_mesh_index, clothing_primitive_index, _ = runtime_meshes[args.clothing_mesh_index]
    if args.body_mesh_index == args.clothing_mesh_index:
        raise GlbContractError("Body and clothing Viewer mesh indices must differ")
    body_mesh = meshes[body_glb_mesh_index]
    clothing_mesh = meshes[clothing_glb_mesh_index]
    body_contract = _mesh_contract(body_mesh, body_glb_mesh_index)
    clothing_contract = _mesh_contract(clothing_mesh, clothing_glb_mesh_index)
    body_obj = read_obj_positions(args.body_source_obj)
    garment_obj = read_obj_positions(args.garment_source_obj)
    mhclo = _parse_mhclo(args.mhclo, len(body_obj))

    if body_contract["topology_id"] != mhclo["basemesh"]:
        raise GlbContractError(
            f"Body GLB topology ID {body_contract['topology_id']!r} != MHCLO basemesh {mhclo['basemesh']!r}"
        )
    if body_contract["source_vertex_count"] != len(body_obj):
        raise GlbContractError(
            f"Body GLB source count {body_contract['source_vertex_count']} != body OBJ raw vertex count {len(body_obj)}"
        )
    if clothing_contract["source_vertex_count"] != len(garment_obj):
        raise GlbContractError(
            f"Clothing GLB source count {clothing_contract['source_vertex_count']} != garment OBJ raw vertex count {len(garment_obj)}"
        )
    if mhclo["fit_record_count"] != len(garment_obj):
        raise GlbContractError(
            f"MHCLO fit record count {mhclo['fit_record_count']} != garment OBJ raw vertex count {len(garment_obj)}"
        )
    body_primitives = _primitive_source_ids(
        doc, binary, body_mesh, body_glb_mesh_index, body_contract,
        check_duplicate_positions=True)
    clothing_primitives = _primitive_source_ids(doc, binary, clothing_mesh, clothing_glb_mesh_index, clothing_contract)
    selected_body_primitive = runtime_meshes[args.body_mesh_index][2]
    if body_primitive_index not in body_primitives or clothing_primitive_index not in clothing_primitives:
        raise GlbContractError("Selected Viewer primitive does not carry an importable source-ID mapping")
    selected_body_ids = body_primitives[body_primitive_index]["_source_ids"]
    if (mhclo["delete_vertex_max"] is not None
            and mhclo["delete_vertex_max"] > max(selected_body_ids)):
        raise GlbContractError(
            "MHCLO delete_verts exceeds the maximum source ID represented by the selected Viewer body mesh"
        )
    unique_triangles, ambiguous_triangles = _body_triangle_source_keys(
        doc, binary, selected_body_primitive, selected_body_ids)
    mapped_body_ids = set(selected_body_ids)
    for fit in mhclo["fit_records"]:
        refs = fit["body_source_vertices"]
        if any(ref not in mapped_body_ids for ref in refs):
            raise GlbContractError(
                f"MHCLO line {fit['line']}: body reference is not mapped by the selected Viewer body mesh"
            )
        if fit["weighted"]:
            key = tuple(sorted(refs))
            if key in ambiguous_triangles or key not in unique_triangles:
                raise GlbContractError(
                    f"MHCLO line {fit['line']}: weighted body references do not identify one unique triangle in the selected Viewer body mesh"
                )
    for primitive in list(body_primitives.values()) + list(clothing_primitives.values()):
        primitive.pop("_source_ids", None)
    mhclo.pop("fit_records", None)
    nodes = [{"node_index": ni, "name": str(node.get("name", "")), "mesh_index": node.get("mesh"),
              "skin": node.get("skin")}
             for ni, node in enumerate(doc.get("nodes", []))
             if node.get("mesh") in (body_glb_mesh_index, clothing_glb_mesh_index)]
    for mesh_index, label in ((body_glb_mesh_index, "body"), (clothing_glb_mesh_index, "clothing")):
        attached = [node for node in nodes if node["mesh_index"] == mesh_index]
        if len(attached) != 1 or attached[0]["skin"] is None:
            raise GlbContractError(
                f"Selected {label} GLB mesh must have exactly one node instance with a glTF skin"
            )
    report = {
        "format": "uvw-mpfb2-clothing-source-audit-v1",
        "status": "PASS",
        "glb": str(Path(args.glb).resolve()),
        "viewer_mesh_indices": {"body": args.body_mesh_index, "clothing": args.clothing_mesh_index},
        "glb_mesh_indices": {"body": body_glb_mesh_index, "clothing": clothing_glb_mesh_index},
        "glb_primitive_indices": {"body": body_primitive_index, "clothing": clothing_primitive_index},
        "body": {"source_obj": str(Path(args.body_source_obj).resolve()),
                 "raw_source_vertex_count": len(body_obj), "topology": body_contract,
                 "primitives": [body_primitives[i] for i in sorted(body_primitives)], "materials": _materials_for_mesh(doc, body_mesh, body_glb_mesh_index)},
        "clothing": {"source_obj": str(Path(args.garment_source_obj).resolve()),
                     "raw_source_vertex_count": len(garment_obj), "topology": clothing_contract,
                     "primitives": [clothing_primitives[i] for i in sorted(clothing_primitives)], "materials": _materials_for_mesh(doc, clothing_mesh, clothing_glb_mesh_index)},
        "mhclo": {"path": str(Path(args.mhclo).resolve()), **mhclo},
        "nodes": nodes,
        "notes": [
            "This audit checks source-domain metadata and count alignment, not coordinate-space correctness.",
            "A PASS does not prove that the authoring transform was correct or that every source ID maps to the intended OBJ position.",
            "Visual fit, Body Mask behavior, and material appearance still require a real Viewer run and captures."
        ]
    }
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--glb", required=True, type=Path)
    parser.add_argument("--body-mesh-index", required=True, type=int,
                        help="UVW Viewer imported mesh index (one per glTF primitive)")
    parser.add_argument("--clothing-mesh-index", required=True, type=int,
                        help="UVW Viewer imported mesh index (one per glTF primitive)")
    parser.add_argument("--body-source-obj", required=True, type=Path)
    parser.add_argument("--garment-source-obj", required=True, type=Path)
    parser.add_argument("--mhclo", required=True, type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    try:
        report = audit(args)
        payload = json.dumps(report, ensure_ascii=False, indent=2) + "\n"
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            temporary = args.report.with_name(args.report.name + ".uvw-tmp")
            temporary.write_text(payload, encoding="utf-8")
            temporary.replace(args.report)
        print(payload, end="")
        return 0
    except (GlbContractError, OSError, ValueError, IndexError, KeyError, struct.error) as exc:
        print(f"UVW_CLOTHING_AUDIT_ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
