from __future__ import annotations
import tempfile
import unittest
from pathlib import Path
from uvw_source_vertex_map import SourceVertexMapError, build_source_vertex_map, read_obj_positions

class SourceVertexMapTests(unittest.TestCase):
    def test_maps_reordered_subset_and_seam_duplicates(self):
        source = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0)]
        target = [(1, 1, 0), (0, 0, 0), (1, 1, 0)]
        self.assertEqual(build_source_vertex_map(source, target), [3, 0, 3])

    def test_tolerance_accepts_small_coordinate_rounding(self):
        self.assertEqual(build_source_vertex_map([(0, 0, 0), (1, 0, 0)], [(1.0000002, 0, 0)], 1e-6), [1])

    def test_rejects_unmatched_target_vertex(self):
        with self.assertRaisesRegex(SourceVertexMapError, "no OBJ source"):
            build_source_vertex_map([(0, 0, 0)], [(2, 0, 0)])

    def test_rejects_ambiguous_duplicate_source_coordinates(self):
        with self.assertRaisesRegex(SourceVertexMapError, "ambiguously"):
            build_source_vertex_map([(0, 0, 0), (0, 0, 0)], [(0, 0, 0)])

    def test_rejects_two_nearby_source_candidates(self):
        with self.assertRaisesRegex(SourceVertexMapError, "ambiguously"):
            build_source_vertex_map([(0, 0, 0), (0.0000005, 0, 0)], [(0.0000002, 0, 0)], 1e-6)

    def test_rejects_invalid_tolerance(self):
        with self.assertRaisesRegex(SourceVertexMapError, "positive"):
            build_source_vertex_map([(0, 0, 0)], [(0, 0, 0)], 0)

    def test_applies_obj_homogeneous_vertex_weight(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "weighted.obj"
            path.write_text("v 2 4 6 2\\n", encoding="utf-8")
            self.assertEqual(read_obj_positions(path), [(1.0, 2.0, 3.0)])

    def test_reads_raw_obj_vertex_order(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "source.obj"
            path.write_text("# source\nv 0 0 0\nv 1 2 3 1.0\nf 1 2 1\n", encoding="utf-8")
            self.assertEqual(read_obj_positions(path), [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0)])

    def test_rejects_nonfinite_obj_coordinate(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "bad.obj"
            path.write_text("v nan 0 0\n", encoding="utf-8")
            with self.assertRaisesRegex(SourceVertexMapError, "non-finite"):
                read_obj_positions(path)

if __name__ == "__main__":
    unittest.main()
