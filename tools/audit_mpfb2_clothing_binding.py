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
    owners = [mesh.get("extras", {})]
    owners.extend(p.get("extras", {}) for p in mesh.get("primitives", []))
    keys = ("uvwSourceTopology", "uvwSourceTopologyVersion", "uvwSourceVertexCount")
    contracts = []
    for owner in owners:
        if any(key in owner for key in keys):
            if not all(key in owner for key in keys):
                raise GlbContractError(f"GLB mesh {mesh_index} has incomplete source-topology metadata")
            contracts.append(tuple(owner[key] for key in keys))
    if not contracts or len(set(contracts)) != 1:
        raise GlbContractError(f"GLB mesh {mesh_index} has missing or conflicting mesh/primitive source metadata")
    topology, version, count = contracts[0]
    if not isinstance(topology, str) or not topology or not isinstance(version, str) or not version:
        raise GlbContractError(f"GLB mesh {mesh_index} has invalid topology ID/version")
    if isinstance(count, bool) or not isinstance(count, int) or count <= 0:
        raise GlbContractError(f"GLB mesh {mesh_index} has invalid source vertex count")
    return {"topology_id": topology, "topology_version": version, "source_vertex_count": count}


def _primitive_source_ids(doc, binary, mesh, mesh_index, contract):
    accessors = doc.get("accessors", [])
    result = []
    for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
        attrs = primitive.get("attributes", {})
        if "POSITION" not in attrs or ATTRIBUTE not in attrs:
            raise GlbContractError(f"GLB mesh {mesh_index} primitive {primitive_index} lacks POSITION/source IDs")
        pos_index = int(attrs["POSITION"])
        if pos_index < 0 or pos_index >= len(accessors):
            raise GlbContractError("Invalid POSITION accessor")
        pos = accessors[pos_index]
        if (pos.get("componentType") != 5126 or pos.get("type") != "VEC3"
                or pos.get("normalized", False)):
            raise GlbContractError("POSITION must be non-normalized FLOAT VEC3")
        component, count, stride, start = resolve_source_accessor(
            doc, binary, int(attrs[ATTRIBUTE]))
        if count != int(pos.get("count", -1)):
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
        result.append({"primitive_index": primitive_index, "render_vertex_count": count,
                       "source_id_min": min(values), "source_id_max": max(values),
                       "unique_source_ids": len(set(values))})
    if not result:
        raise GlbContractError(f"GLB mesh {mesh_index} has no primitives")
    return result


def _parse_mhclo(path, body_source_count):
    basemesh = None
    fits = []
    deleted = set()
    section = None
    with Path(path).open("r", encoding="utf-8", errors="strict") as stream:
        for line_number, line in enumerate(stream, 1):
            if line.lstrip().startswith("#"):
                continue
            words = line.split("#", 1)[0].split()
            if not words:
                section = None
                continue
            if section is None and words[0] == "basemesh":
                if len(words) != 2 or basemesh is not None:
                    raise GlbContractError(f"MHCLO line {line_number}: invalid/duplicate basemesh")
                basemesh = words[1]
                continue
            if section is None and words[0] == "verts":
                section = "verts"
                continue
            if section is None and words[0] == "delete_verts":
                section = "delete_verts"
                continue
            if section == "verts":
                if words[0] in ("material",) or words[0].startswith("vertexboneweights"):
                    continue
                try:
                    refs = [int(value) for value in words[:3]]
                except ValueError:
                    section = None
                    continue
                if len(words) == 1:
                    refs = [refs[0]]
                elif len(words) < 9:
                    raise GlbContractError(f"MHCLO line {line_number}: weighted fit requires 9 fields")
                else:
                    weights = [float(value) for value in words[3:6]]
                    offsets = [float(value) for value in words[6:9]]
                    if (not all(math.isfinite(value) for value in weights)
                            or abs(sum(weights) - 1.0) > 1e-3):
                        raise GlbContractError(f"MHCLO line {line_number}: invalid barycentric weights")
                    if not all(math.isfinite(value) for value in offsets):
                        raise GlbContractError(f"MHCLO line {line_number}: non-finite fit offset")
                if any(value < 0 or value >= body_source_count for value in refs):
                    raise GlbContractError(f"MHCLO line {line_number}: body reference outside body OBJ source domain")
                fits.append({"line": line_number, "body_source_vertices": refs})
                continue
            if section == "delete_verts":
                i = 0
                while i < len(words):
                    try:
                        first = int(words[i])
                    except ValueError:
                        section = None
                        break
                    i += 1
                    last = first
                    if i < len(words) and words[i] == "-":
                        if i + 1 >= len(words):
                            raise GlbContractError(f"MHCLO line {line_number}: incomplete delete_verts range")
                        last = int(words[i + 1])
                        i += 2
                    if first < 0 or last < first or last >= body_source_count:
                        raise GlbContractError(f"MHCLO line {line_number}: delete_verts outside body source domain")
                    deleted.update(range(first, last + 1))
    if not basemesh:
        raise GlbContractError("MHCLO is missing its basemesh declaration")
    if not fits:
        raise GlbContractError("MHCLO contains no clothing fit records")
    return {"basemesh": basemesh, "fit_record_count": len(fits),
            "body_source_reference_count": sum(len(item["body_source_vertices"]) for item in fits),
            "delete_vertex_count": len(deleted), "delete_vertex_max": max(deleted) if deleted else None}


def _materials_for_mesh(doc, mesh, mesh_index):
    materials = doc.get("materials", [])
    result = []
    for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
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
            if position_index < 0 or position_index >= len(accessors):
                continue
            position = accessors[position_index]
            if (position.get("type") != "VEC3" or position.get("componentType") != 5126
                    or int(position.get("count", 0)) <= 0):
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
    body_primitives = _primitive_source_ids(doc, binary, body_mesh, body_glb_mesh_index, body_contract)
    clothing_primitives = _primitive_source_ids(doc, binary, clothing_mesh, clothing_glb_mesh_index, clothing_contract)
    nodes = [{"node_index": ni, "name": str(node.get("name", "")), "mesh_index": node.get("mesh"),
              "skin": node.get("skin")}
             for ni, node in enumerate(doc.get("nodes", []))
             if node.get("mesh") in (body_glb_mesh_index, clothing_glb_mesh_index)]
    for mesh_index, label in ((body_glb_mesh_index, "body"), (clothing_glb_mesh_index, "clothing")):
        attached = [node for node in nodes if node["mesh_index"] == mesh_index]
        if not attached or any(node["skin"] is None for node in attached):
            raise GlbContractError(f"Selected {label} GLB mesh must be attached to a node with a glTF skin")
    report = {
        "format": "uvw-mpfb2-clothing-source-audit-v1",
        "status": "PASS",
        "glb": str(Path(args.glb).resolve()),
        "viewer_mesh_indices": {"body": args.body_mesh_index, "clothing": args.clothing_mesh_index},
        "glb_mesh_indices": {"body": body_glb_mesh_index, "clothing": clothing_glb_mesh_index},
        "glb_primitive_indices": {"body": body_primitive_index, "clothing": clothing_primitive_index},
        "body": {"source_obj": str(Path(args.body_source_obj).resolve()),
                 "raw_source_vertex_count": len(body_obj), "topology": body_contract,
                 "primitives": body_primitives, "materials": _materials_for_mesh(doc, body_mesh, body_glb_mesh_index)},
        "clothing": {"source_obj": str(Path(args.garment_source_obj).resolve()),
                     "raw_source_vertex_count": len(garment_obj), "topology": clothing_contract,
                     "primitives": clothing_primitives, "materials": _materials_for_mesh(doc, clothing_mesh, clothing_glb_mesh_index)},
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
