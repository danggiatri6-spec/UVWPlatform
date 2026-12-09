from __future__ import annotations
import json, struct, tempfile, unittest
from pathlib import Path
from build_mpfb2_body_bundle import GlbContractError, build_manifest, jpeg_dimensions, png_dimensions, inspect_texture, safe_file
from uvw_glb_metadata import MAGIC, VERSION, JSON_CHUNK, BIN_CHUNK

def make_glb(path: Path, *, morph_id="body.height", morph_category="Body", morph_max=1.0, include_morph_metadata=True):
    binary, views, accessors = bytearray(), [], []
    def append(data, component, kind, count):
        while len(binary)%4: binary.append(0)
        offset=len(binary); binary.extend(data)
        views.append({"buffer":0,"byteOffset":offset,"byteLength":len(data)})
        accessors.append({"bufferView":len(views)-1,"componentType":component,"count":count,"type":kind})
        return len(accessors)-1
    pos=append(struct.pack("<9f",0,0,0,1,0,0,0,1,0),5126,"VEC3",3)
    source=append(struct.pack("<3H",0,1,2),5123,"SCALAR",3)
    indices=append(struct.pack("<3H",0,1,2),5123,"SCALAR",3)
    uv=append(struct.pack("<6f",0,0,1,0,0,1),5126,"VEC2",3)
    joints=append(bytes([0,0,0,0]*3),5121,"VEC4",3)
    weights=append(struct.pack("<12f",*([1,0,0,0]*3)),5126,"VEC4",3)
    ibm=append(struct.pack("<16f",1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1),5126,"MAT4",1)
    delta=append(struct.pack("<9f",0,.1,0,0,.1,0,0,.1,0),5126,"VEC3",3)
    meta=[{"name":morph_id,"morphId":morph_id,"category":morph_category,"defaultWeight":0.0,"minWeight":0.0,"maxWeight":morph_max,"expressionTags":["height"]}]
    extras={"targetNames":[morph_id]}
    if include_morph_metadata: extras["uvwMorphTargets"]=meta
    attrs={"POSITION":pos,"_UVW_SOURCE_VERTEX_ID":source,"TEXCOORD_0":uv,"JOINTS_0":joints,"WEIGHTS_0":weights}
    def primitive(material): return {"attributes":dict(attrs),"indices":indices,"material":material,"targets":[{"POSITION":delta}]}
    doc={"asset":{"version":"2.0","extras":{"uvwSourceTopology":"hm08","uvwSourceTopologyVersion":"1.0","uvwSourceVertexCount":3}},
         "buffers":[{"byteLength":len(binary)}],"bufferViews":views,"accessors":accessors,
         "materials":[{"name":"HeadMat"},{"name":"BodyMat"}],
         "meshes":[{"name":"MPFB2Body","extras":extras,"primitives":[primitive(0),primitive(1)]}],
         "nodes":[{"name":"MPFB2Body","mesh":0,"skin":0},{"name":"root"}],
         "skins":[{"joints":[1],"inverseBindMatrices":ibm}]}
    while len(binary)%4: binary.append(0)
    js=json.dumps(doc,separators=(",",":")).encode(); js+=b" "*((-len(js))%4)
    total=12+8+len(js)+8+len(binary)
    path.write_bytes(struct.pack("<III",MAGIC,VERSION,total)+struct.pack("<II",len(js),JSON_CHUNK)+js+struct.pack("<II",len(binary),BIN_CHUNK)+binary)

def png_fixture(width=1024,height=1024):
    return b"\x89PNG\r\n\x1a\n"+b"\0"*4+b"IHDR"+struct.pack(">II",width,height)

class TextureContractTests(unittest.TestCase):
    def inspect_bytes(self,data):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"texture.bin"; p.write_bytes(data); return inspect_texture(p,"fixture")
    def test_png_dimensions(self): self.assertEqual(png_dimensions(png_fixture(1024,2048)),(1024,2048))
    def test_jpeg_dimensions(self):
        data=b"\xff\xd8\xff\xc0"+struct.pack(">H",17)+bytes([8])+struct.pack(">HH",768,1024)+bytes([3])+b"\x01\x11\0\x02\x11\0\x03\x11\0"
        self.assertEqual(jpeg_dimensions(data),(1024,768))
    def test_rejects_oversized_texture(self):
        with self.assertRaisesRegex(GlbContractError,"maximum supported dimension"): self.inspect_bytes(png_fixture(4096,2048))
    def test_rejects_unknown_format(self):
        with self.assertRaisesRegex(GlbContractError,"PNG or JPEG"): self.inspect_bytes(b"not an image")
    def test_rejects_path_escape(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)/"bundle"; root.mkdir(); (Path(d)/"outside.txt").write_text("x")
            with self.assertRaisesRegex(GlbContractError,"remain inside the bundle directory"): safe_file(root,"../outside.txt","fixture")

class BodyBundleIntegrationTests(unittest.TestCase):
    def make_input(self,root,*,male_category="Body",male_max=1.0,head_uv=0,include_metadata=True):
        (root/"female").mkdir(); (root/"male").mkdir()
        make_glb(root/"female"/"body.glb")
        make_glb(root/"male"/"body.glb",morph_category=male_category,morph_max=male_max,include_morph_metadata=include_metadata)
        for gender in ("female","male"):
            (root/gender/"head.png").write_bytes(png_fixture())
            (root/gender/"body.png").write_bytes(png_fixture(2048,1024))
        source={"format":"uvw-mpfb2-body-bundle-input-v1","variants":[
            {"id":"female","glb":"female/body.glb","head_skin":"female/head.png","body_skin":"female/body.png"},
            {"id":"male","glb":"male/body.glb","head_skin":"male/head.png","body_skin":"male/body.png","head_tex_coord_set":head_uv}]}
        p=root/"body_bundle_input.json"; p.write_text(json.dumps(source),encoding="utf-8"); return p
    def test_builds_gender_packages_and_shared_slider_registry(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); inp=self.make_input(root); out=root/"uvw_mpfb2_body_bundle.json"
            manifest=build_manifest(inp,out)
            self.assertEqual([v["id"] for v in manifest["variants"]],["female","male"])
            self.assertEqual(len(manifest["shared_morph_sliders"]),1)
            self.assertEqual(manifest["shared_morph_sliders"][0]["morph_id"],"body.height")
            self.assertEqual(manifest["variants"][0]["validation"]["morph_target_bindings"],2)
            self.assertEqual(manifest["variants"][0]["skins"][0]["uv_contract"]["head"]["uv_bounds"]["min"],[0.0,0.0])
            self.assertEqual(manifest["variants"][0]["skins"][0]["uv_contract"]["head"]["uv_bounds"]["max"],[1.0,1.0])
            for variant in manifest["variants"]:
                pkg=json.loads((root/variant["skin_package_file"]).read_text(encoding="utf-8"))
                self.assertEqual(pkg["targetSourceTopology"],"hm08")
                self.assertEqual(pkg["targetSourceTopologyVersion"],"1.0")
                self.assertEqual(pkg["zones"]["HeadSkin"]["texCoordSet"],0)
                self.assertEqual(pkg["zones"]["BodySkin"]["texCoordSet"],0)
                self.assertEqual(pkg["zones"]["HeadSkin"]["mediaType"],"image/png")
                self.assertTrue(pkg["zones"]["HeadSkin"]["sha256"])
            first_package = manifest["variants"][0]["skin_package_file"]
            self.assertTrue(first_package.startswith("uvw_skin_female_base_"))
            self.assertTrue((root / first_package).is_file())
            self.assertTrue(out.is_file())

    def test_builds_multiple_head_body_skin_packages_for_one_gender(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); input_path=self.make_input(root)
            source=json.loads(input_path.read_text(encoding="utf-8"))
            female=next(item for item in source["variants"] if item["id"]=="female")
            female.pop("head_skin"); female.pop("body_skin")
            (root/"female"/"head_warm.png").write_bytes(png_fixture())
            (root/"female"/"body_warm.png").write_bytes(png_fixture(2048,1024))
            female["skins"]=[
                {"id":"base","display_name":"Base","head_skin":"female/head.png","body_skin":"female/body.png"},
                {"id":"warm","display_name":"Warm","head_skin":"female/head_warm.png","body_skin":"female/body_warm.png"}]
            input_path.write_text(json.dumps(source),encoding="utf-8")
            manifest=build_manifest(input_path,root/"bundle.json")
            female_record=manifest["variants"][0]
            self.assertEqual([skin["id"] for skin in female_record["skins"]],["base","warm"])
            self.assertEqual(female_record["validation"]["skin_package_count"],2)
            base_file = female_record["skins"][0]["skin_package_file"]
            warm_file = female_record["skins"][1]["skin_package_file"]
            self.assertTrue((root/base_file).is_file())
            self.assertTrue((root/warm_file).is_file())
            warm=json.loads((root/warm_file).read_text(encoding="utf-8"))
            self.assertEqual(warm["zones"]["HeadSkin"]["baseColorUri"],"female/head_warm.png")

    def test_rejects_duplicate_json_keys(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            input_path=root/"body_bundle_input.json"
            input_path.write_text('{"format":"uvw-mpfb2-body-bundle-input-v1","format":"uvw-mpfb2-body-bundle-input-v1","variants":[]}',encoding="utf-8")
            with self.assertRaisesRegex(GlbContractError,"duplicate object key: 'format'"):
                build_manifest(input_path,root/"bundle.json")

    def test_rejects_non_standard_json_numbers(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            input_path=root/"body_bundle_input.json"
            input_path.write_text('{"format":"uvw-mpfb2-body-bundle-input-v1","variants":[],"unexpected":NaN}',encoding="utf-8")
            with self.assertRaisesRegex(GlbContractError,"non-standard numeric constant: NaN"):
                build_manifest(input_path,root/"bundle.json")

    def test_rejects_duplicate_skin_ids(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); input_path=self.make_input(root)
            source=json.loads(input_path.read_text(encoding="utf-8"))
            female=next(item for item in source["variants"] if item["id"]=="female")
            female.pop("head_skin"); female.pop("body_skin")
            female["skins"]=[
                {"id":"base","head_skin":"female/head.png","body_skin":"female/body.png"},
                {"id":"base","head_skin":"female/head.png","body_skin":"female/body.png"}]
            input_path.write_text(json.dumps(source),encoding="utf-8")
            with self.assertRaisesRegex(GlbContractError,"duplicate skin id"):
                build_manifest(input_path,root/"bundle.json")


    def test_rejects_gender_bundles_without_a_shared_slider_id(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); input_path=self.make_input(root)
            make_glb(root/"male"/"body.glb",morph_id="body.height.male")
            with self.assertRaisesRegex(GlbContractError,"must share at least one stable UVW morph slider"):
                build_manifest(input_path,root/"bundle.json")

    def test_rejects_missing_requested_uv_channel(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); inp=self.make_input(root,head_uv=1)
            with self.assertRaisesRegex(GlbContractError,"lacks TEXCOORD_1"): build_manifest(inp,root/"bundle.json")
    def test_rejects_cross_gender_shared_slider_semantic_mismatch(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); inp=self.make_input(root,male_max=2.0)
            with self.assertRaisesRegex(GlbContractError,"incompatible slider semantics"): build_manifest(inp,root/"bundle.json")
    def test_rejects_morph_targets_without_uvw_metadata(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d); inp=self.make_input(root,include_metadata=False)
            with self.assertRaisesRegex(GlbContractError,"without complete UVW semantic metadata"): build_manifest(inp,root/"bundle.json")

if __name__=="__main__": unittest.main()
