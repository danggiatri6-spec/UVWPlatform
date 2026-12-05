from __future__ import annotations
import struct, tempfile, unittest
from pathlib import Path
from build_mpfb2_body_bundle import GlbContractError, jpeg_dimensions, png_dimensions, inspect_texture, safe_file

class TextureContractTests(unittest.TestCase):
    def inspect_bytes(self, data):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "texture.bin"; path.write_bytes(data)
            return inspect_texture(path, "fixture")
    def test_png_dimensions(self):
        data = b"\x89PNG\r\n\x1a\n" + b"\0"*4 + b"IHDR" + struct.pack(">II",1024,2048)
        self.assertEqual(png_dimensions(data), (1024,2048))
    def test_jpeg_dimensions(self):
        data = b"\xff\xd8\xff\xc0" + struct.pack(">H",17) + bytes([8]) + struct.pack(">HH",768,1024) + bytes([3]) + b"\x01\x11\0\x02\x11\0\x03\x11\0"
        self.assertEqual(jpeg_dimensions(data), (1024,768))
    def test_rejects_oversized_texture(self):
        data = b"\x89PNG\r\n\x1a\n" + b"\0"*4 + b"IHDR" + struct.pack(">II",4096,2048)
        with self.assertRaisesRegex(GlbContractError, "maximum supported dimension"): self.inspect_bytes(data)
    def test_rejects_unknown_format(self):
        with self.assertRaisesRegex(GlbContractError, "PNG or JPEG"): self.inspect_bytes(b"not an image")
    def test_rejects_path_escape(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "bundle"
            root.mkdir()
            outside = Path(directory) / "outside.txt"
            outside.write_text("not in bundle", encoding="utf-8")
            with self.assertRaisesRegex(GlbContractError, "escapes bundle directory"):
                safe_file(root, "../outside.txt", "fixture")

class AtomicJsonTests(unittest.TestCase):
    def test_writes_valid_json_atomically(self):
        import json
        from build_mpfb2_body_bundle import write_json_atomic
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "skin.json"
            write_json_atomic(path, {"format": "uvw-skin-override-v1", "value": 7})
            self.assertEqual(json.loads(path.read_text(encoding="utf-8"))["value"], 7)
            self.assertEqual(list(Path(directory).glob("*.tmp")), [])

if __name__ == "__main__": unittest.main()
