from __future__ import annotations

import json
import struct
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

try:
    from audit_mpfb2_clothing_binding import audit
    from uvw_glb_metadata import MAGIC, VERSION, JSON_CHUNK, BIN_CHUNK
except ImportError:
    from tools.audit_mpfb2_clothing_binding import audit
    from tools.uvw_glb_metadata import MAGIC, VERSION, JSON_CHUNK, BIN_CHUNK


def write_glb(path: Path, *, body_topology="hm08", body_count=3, clothing_count=3,
              body_primitive_count=1, body_source_ids=(0, 1, 2), body_indices=(0, 1, 2),
              body_positions=((0, 0, 0), (1, 0, 0), (0, 1, 0)),
              skip_first_body_primitive=False, omit_body_primitive_metadata=False):
    binary = bytearray()
    views, accessors = [], []

    def append(payload, component, kind, count):
        while len(binary) % 4:
            binary.append(0)
        offset = len(binary)
        binary.extend(payload)
        views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(payload)})
        accessors.append({"bufferView": len(views) - 1, "componentType": component,
                          "count": count, "type": kind})
        return len(accessors) - 1

    meshes = []
    for name, topology, source_count in (
        ("BodyMat", body_topology, body_count),
        ("Shirt", "shirt-v1", clothing_count),
    ):
        position_values = body_positions if name == "BodyMat" else ((0, 0, 1), (1, 0, 1), (0, 1, 1))
        position_payload = tuple(value for point in position_values for value in point)
        position = append(struct.pack("<9f", *position_payload), 5126, "VEC3", 3)
        source_values = body_source_ids if name == "BodyMat" else (0, 1, 2)
        index_values = body_indices if name == "BodyMat" else (0, 1, 2)
        source = append(struct.pack("<3H", *source_values), 5123, "SCALAR", 3)
        indices = append(struct.pack("<3H", *index_values), 5123, "SCALAR", 3)
        contract = {"uvwSourceTopology": topology, "uvwSourceTopologyVersion": "v1",
                    "uvwSourceVertexCount": source_count}
        primitive = {"attributes": {"POSITION": position, "_UVW_SOURCE_VERTEX_ID": source},
                     "indices": indices, "material": 0 if name == "BodyMat" else 1,
                     "extras": contract}
        if name == "BodyMat" and omit_body_primitive_metadata:
            primitive.pop("extras")
        primitive_count = body_primitive_count if name == "BodyMat" else 1
        primitives = [dict(primitive) for _ in range(primitive_count)]
        if name == "BodyMat" and skip_first_body_primitive and primitives:
            primitives[0]["attributes"] = {"_UVW_SOURCE_VERTEX_ID": source}
        meshes.append({
            "name": name, "extras": contract,
            "primitives": primitives,
        })

    doc = {
        "asset": {"version": "2.0"},
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": views, "accessors": accessors,
        "materials": [{"name": "BodyMat"}, {"name": "ShirtMat"}],
        "meshes": meshes,
        "nodes": [{"name": "BodyMat", "mesh": 0, "skin": 0},
                  {"name": "Shirt", "mesh": 1, "skin": 0},
                  {"name": "root"}],
        "skins": [{"joints": [2], "inverseBindMatrices": 0}],
    }
    # The audit does not consume skin accessors; add a valid-looking index slot
    # only to keep the document shape representative of an exported GLB.
    while len(binary) % 4:
        binary.append(0)
    payload = json.dumps(doc, separators=(",", ":")).encode()
    payload += b" " * ((-len(payload)) % 4)
    binary_payload = bytes(binary)
    total = 12 + 8 + len(payload) + 8 + len(binary_payload)
    with path.open("wb") as stream:
        stream.write(struct.pack("<III", MAGIC, VERSION, total))
        stream.write(struct.pack("<II", len(payload), JSON_CHUNK))
        stream.write(payload)
        stream.write(struct.pack("<II", len(binary_payload), BIN_CHUNK))
        stream.write(binary_payload)


class ClothingBindingAuditTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.glb = self.root / "body_clothing.glb"
        self.body_obj = self.root / "body.obj"
        self.garment_obj = self.root / "shirt.obj"
        self.mhclo = self.root / "shirt.mhclo"
        self.body_obj.write_text("v 0 0 0\nv 1 0 0\nv 0 1 0\n", encoding="utf-8")
        self.garment_obj.write_text("v 0 0 1\nv 1 0 1\nv 0 1 1\n", encoding="utf-8")
        self.mhclo.write_text("basemesh hm08\nverts 0\n0\n1\n2\n", encoding="utf-8")
        write_glb(self.glb)

    def tearDown(self):
        self.temp.cleanup()

    def args(self):
        return SimpleNamespace(
            glb=self.glb, body_mesh_index=0, clothing_mesh_index=1,
            body_source_obj=self.body_obj, garment_source_obj=self.garment_obj,
            mhclo=self.mhclo,
        )

    def test_accepts_aligned_body_garment_and_mhclo_domains(self):
        report = audit(self.args())
        self.assertEqual(report["status"], "PASS")
        self.assertEqual(report["body"]["raw_source_vertex_count"], 3)
        self.assertEqual(report["clothing"]["topology"]["topology_id"], "shirt-v1")
        self.assertEqual(report["mhclo"]["fit_record_count"], 3)
        self.assertEqual(report["glb_mesh_indices"], {"body": 0, "clothing": 1})

    def test_rejects_body_topology_mismatch(self):
        write_glb(self.glb, body_topology="other")
        with self.assertRaisesRegex(ValueError, "MHCLO basemesh"):
            audit(self.args())

    def test_rejects_body_source_count_mismatch(self):
        write_glb(self.glb, body_count=4)
        with self.assertRaisesRegex(ValueError, "body OBJ raw vertex count"):
            audit(self.args())

    def test_rejects_garment_fit_record_count_mismatch(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 999\n0\n1\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "MHCLO fit record count 2 != garment OBJ raw vertex count 3"):
            audit(self.args())

    def test_verts_argument_is_reserved_start_index_not_fit_record_count(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 999\n0\n1\n2\n",
            encoding="utf-8",
        )
        report = audit(self.args())
        self.assertEqual(report["mhclo"]["fit_record_count"], 3)

    def test_viewer_indices_flatten_all_glb_primitives(self):
        write_glb(self.glb, body_primitive_count=2)
        args = self.args()
        args.body_mesh_index = 1
        args.clothing_mesh_index = 2
        report = audit(args)
        self.assertEqual(report["glb_mesh_indices"], {"body": 0, "clothing": 1})
        self.assertEqual(report["glb_primitive_indices"], {"body": 1, "clothing": 0})

    def test_viewer_index_skips_unimportable_primitive_without_shifting_source_primitive_ids(self):
        write_glb(self.glb, body_primitive_count=2, skip_first_body_primitive=True)
        args = self.args()
        args.body_mesh_index = 0
        args.clothing_mesh_index = 1
        report = audit(args)
        self.assertEqual(report["glb_primitive_indices"], {"body": 1, "clothing": 0})
        self.assertEqual(
            [item["primitive_index"] for item in report["body"]["primitives"]],
            [1],
        )

    def test_accepts_weighted_fits_and_delete_vertex_ranges(self):
        rows = "0 1 2 0.2 0.3 0.5 0 0 0\n" * 3
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n" + rows + "\ndelete_verts\n0 - 2\n",
            encoding="utf-8",
        )
        report = audit(self.args())
        self.assertEqual(report["mhclo"]["fit_record_count"], 3)
        self.assertEqual(report["mhclo"]["delete_vertex_count"], 3)

    def test_rejects_malformed_weighted_body_reference(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n"
            "0 nope 2 0.2 0.3 0.5 0 0 0\n1\n2\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "malformed weighted fit"):
            audit(self.args())

    def test_rejects_malformed_delete_vertex_list(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\n1\n2\n\n"
            "delete_verts\n0 nope\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "malformed delete_verts list"):
            audit(self.args())

    def test_rejects_body_reference_missing_from_selected_render_mesh(self):
        write_glb(
            self.glb, body_source_ids=(0, 1, 1),
            body_positions=((0, 0, 0), (1, 0, 0), (1, 0, 0)),
        )
        with self.assertRaisesRegex(ValueError, "not mapped by the selected Viewer body mesh"):
            audit(self.args())

    def test_rejects_weighted_fit_without_matching_body_triangle(self):
        write_glb(self.glb, body_indices=(0, 1, 1))
        rows = "0 1 2 0.2 0.3 0.5 0 0 0\n" * 3
        self.mhclo.write_text("basemesh hm08\nverts 0\n" + rows, encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "do not identify one unique triangle"):
            audit(self.args())

    def test_rejects_delete_vertices_above_selected_body_source_map_maximum(self):
        write_glb(
            self.glb, body_source_ids=(0, 1, 1),
            body_positions=((0, 0, 0), (1, 0, 0), (1, 0, 0)),
        )
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\n1\n1\n\n"
            "delete_verts\n0 - 2\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "exceeds the maximum source ID"):
            audit(self.args())

    def test_rejects_body_seam_duplicates_with_inconsistent_positions(self):
        write_glb(self.glb, body_source_ids=(0, 1, 1))
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\n1\n1\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "inconsistent positions"):
            audit(self.args())

    def test_name_metadata_inside_vertices_terminates_fit_section(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\nname Shirt\n1\n2\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "MHCLO fit record count 1 != garment OBJ raw vertex count 3"):
            audit(self.args())

    def test_material_metadata_inside_vertices_does_not_terminate_fit_section(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\nmaterial shirt.mhmat\n1\n2\n",
            encoding="utf-8",
        )
        report = audit(self.args())
        self.assertEqual(report["mhclo"]["fit_record_count"], 3)

    def test_comments_and_vertexboneweights_metadata_do_not_terminate_fit_section(self):
        self.mhclo.write_text(
            "basemesh hm08\\nverts 0\\n0\\n# retained comment\\n"
            "vertexboneweights_file shirt.mhw\\n1\\n2\\n",
            encoding="utf-8",
        )
        report = audit(self.args())
        self.assertEqual(report["mhclo"]["fit_record_count"], 3)

    def test_delete_verts_without_blank_separator_is_consumed_as_vertices_terminator(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\n1\n2\ndelete_verts\n0 - 2\n",
            encoding="utf-8",
        )
        report = audit(self.args())
        self.assertEqual(report["mhclo"]["delete_vertex_count"], 0)

    def test_rejects_inline_delete_comment_like_runtime_parser(self):
        self.mhclo.write_text(
            "basemesh hm08\nverts 0\n0\n1\n2\n\n"
            "delete_verts\n0 # inline comment\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(ValueError, "malformed delete_verts list"):
            audit(self.args())

    def test_rejects_missing_per_primitive_topology_metadata(self):
        write_glb(self.glb, omit_body_primitive_metadata=True)
        with self.assertRaisesRegex(ValueError, "primitive 0 has missing/incomplete"):
            audit(self.args())


if __name__ == "__main__":
    unittest.main()
