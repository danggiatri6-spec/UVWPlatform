"""Build a deterministic MPFB2 male/female body bundle manifest."""
from __future__ import annotations
import argparse, hashlib, json, os, re, struct, sys, tempfile
from pathlib import Path, PureWindowsPath
try:
    from uvw_glb_metadata import GlbContractError, get_binary, read_glb, validate, validate_skin_contract, validate_morph_contract, count_semantic_morph_sliders, validate_skin_uv_contract, collect_semantic_morphs
except ImportError:
    from tools.uvw_glb_metadata import GlbContractError, get_binary, read_glb, validate, validate_skin_contract, validate_morph_contract, count_semantic_morph_sliders, validate_skin_uv_contract, collect_semantic_morphs

INPUT_FORMAT = "uvw-mpfb2-body-bundle-input-v1"
OUTPUT_FORMAT = "uvw-mpfb2-body-bundle-v1"
VARIANTS = ("female", "male")
MAX_TEXTURE_DIMENSION = 2048

def _unique_json_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise GlbContractError(f"Input JSON contains duplicate object key: {key!r}")
        result[key] = value
    return result

def _reject_json_constant(value):
    raise GlbContractError(f"Input JSON contains non-standard numeric constant: {value}")

def load_strict_json(text):
    try:
        return json.loads(text, object_pairs_hook=_unique_json_object, parse_constant=_reject_json_constant)
    except json.JSONDecodeError as exc:
        raise GlbContractError(f"Input JSON is malformed: {exc}") from exc

def safe_file(root, relative, label):
    if not isinstance(relative, str) or not relative.strip():
        raise GlbContractError(f"{label} path must be a non-empty relative path")
    native_path, windows_path = Path(relative), PureWindowsPath(relative)
    if native_path.is_absolute() or windows_path.is_absolute() or windows_path.drive or ".." in native_path.parts or ".." in windows_path.parts:
        raise GlbContractError(f"{label} path must remain inside the bundle directory")
    base, path = root.resolve(), (root.resolve() / native_path).resolve()
    try: stored = path.relative_to(base).as_posix()
    except ValueError as exc: raise GlbContractError(f"{label} path escapes bundle directory") from exc
    if not path.is_file(): raise GlbContractError(f"{label} file does not exist: {relative}")
    return path, stored

def png_dimensions(data):
    if len(data) >= 24 and data[:8] == b"\x89PNG\r\n\x1a\n" and data[12:16] == b"IHDR":
        return struct.unpack_from(">II", data, 16)
    return None

def jpeg_dimensions(data):
    if len(data) < 4 or data[:2] != b"\xff\xd8": return None
    offset = 2
    sof = {0xC0,0xC1,0xC2,0xC3,0xC5,0xC6,0xC7,0xC9,0xCA,0xCB,0xCD,0xCE,0xCF}
    while offset + 4 <= len(data):
        if data[offset] != 0xFF: offset += 1; continue
        while offset < len(data) and data[offset] == 0xFF: offset += 1
        if offset >= len(data): break
        marker = data[offset]; offset += 1
        if marker in (0xD8,0xD9,0x01) or 0xD0 <= marker <= 0xD7: continue
        if offset + 2 > len(data): break
        length = struct.unpack_from(">H", data, offset)[0]
        if length < 2 or offset + length > len(data): break
        if marker in sof:
            if length < 7: break
            height, width = struct.unpack_from(">HH", data, offset + 3)
            return width, height
        offset += length
    return None

def inspect_texture(path, label):
    data = path.read_bytes()
    dims = png_dimensions(data) or jpeg_dimensions(data)
    if dims is None: raise GlbContractError(f"{label} must have a recognized PNG or JPEG header")
    width, height = dims
    if width <= 0 or height <= 0: raise GlbContractError(f"{label} has invalid dimensions")
    if max(width, height) > MAX_TEXTURE_DIMENSION:
        raise GlbContractError(f"{label} is {width}x{height}; maximum supported dimension is 2048px")
    return {"width": width, "height": height, "sha256": hashlib.sha256(data).hexdigest(),
            "mime_type": "image/png" if data.startswith(b"\x89PNG") else "image/jpeg"}

def asset_record(root, relative, label):
    path, stored = safe_file(root, relative, label)
    data = path.read_bytes()
    return {"path": stored, "sha256": hashlib.sha256(data).hexdigest(), "size_bytes": len(data)}

def write_json_atomic(path, value):
    path = Path(path).resolve()
    path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(value, ensure_ascii=False, indent=2) + "\n"
    fd, temporary = tempfile.mkstemp(prefix=path.name + ".", suffix=".tmp", dir=str(path.parent))
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as stream:
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        json.loads(Path(temporary).read_text(encoding="utf-8"))
        os.replace(temporary, path)
    except Exception:
        try: os.unlink(temporary)
        except OSError: pass
        raise


def build_manifest(input_path, output_path):
    input_path = input_path.resolve()
    root = input_path.parent
    try: source = load_strict_json(input_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError) as exc:
        raise GlbContractError(f"Cannot read input JSON: {exc}") from exc
    if not isinstance(source, dict) or source.get("format") != INPUT_FORMAT:
        raise GlbContractError(f"Input format must be {INPUT_FORMAT}")
    items = source.get("variants")
    if not isinstance(items, list): raise GlbContractError("variants must be an array")
    by_id = {}
    for item in items:
        if not isinstance(item, dict): raise GlbContractError("Each variant must be an object")
        key = item.get("id")
        if key not in VARIANTS or key in by_id:
            raise GlbContractError("Provide one unique female and one unique male entry")
        by_id[key] = item
    if set(by_id) != set(VARIANTS): raise GlbContractError("Bundle requires female and male variants")
    records = []
    morph_definitions_by_gender = {}
    for variant_id in VARIANTS:
        item = by_id[variant_id]
        glb_path, glb_rel = safe_file(root, item.get("glb"), f"{variant_id}.glb")
        doc, chunks = read_glb(glb_path)
        binary = get_binary(doc, chunks)
        extras = doc.get("asset", {}).get("extras", {})
        topology_id, topology_version = extras.get("uvwSourceTopology"), extras.get("uvwSourceTopologyVersion")
        count = extras.get("uvwSourceVertexCount")
        if not isinstance(topology_id, str) or not topology_id.strip():
            raise GlbContractError(f"{variant_id} GLB missing uvwSourceTopology metadata")
        if not isinstance(topology_version, str) or not topology_version.strip():
            raise GlbContractError(f"{variant_id} GLB missing uvwSourceTopologyVersion metadata")
        if isinstance(count, bool) or not isinstance(count, int) or count <= 0 or count > 0x100000000:
            raise GlbContractError(f"{variant_id} GLB has invalid uvwSourceVertexCount")
        primitive_count = validate(doc, binary, count)
        skinned_nodes = validate_skin_contract(doc, binary)
        morph_target_bindings = validate_morph_contract(doc, binary)
        semantic_morph_sliders = count_semantic_morph_sliders(doc)
        morph_definitions_by_gender[variant_id] = collect_semantic_morphs(doc)
        raw_skins = item.get("skins")
        legacy_skin_mode = raw_skins is None
        if raw_skins is None:
            raw_skins = [{"id":"base","head_skin":item.get("head_skin"),"body_skin":item.get("body_skin"),
                "head_tex_coord_set":item.get("head_tex_coord_set",0),"body_tex_coord_set":item.get("body_tex_coord_set",0),
                "skin_id":item.get("skin_id"),"display_name":item.get("skin_display_name"),"author":item.get("skin_author")}]
        elif "head_skin" in item or "body_skin" in item:
            raise GlbContractError(f"{variant_id} must use either skins[] or legacy head_skin/body_skin fields, not both")
        if not isinstance(raw_skins,list) or not raw_skins:
            raise GlbContractError(f"{variant_id} skins must be a non-empty array")
        skin_records, seen_skin_ids, seen_package_ids = [], set(), set()
        for skin_index, skin_item in enumerate(raw_skins):
            if not isinstance(skin_item,dict):
                raise GlbContractError(f"{variant_id} skin {skin_index} must be an object")
            skin_key=skin_item.get("id")
            if not isinstance(skin_key,str) or not re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,63}",skin_key):
                raise GlbContractError(f"{variant_id} skin {skin_index} id must be a lowercase slug")
            if skin_key in seen_skin_ids:
                raise GlbContractError(f"{variant_id} has duplicate skin id {skin_key!r}")
            seen_skin_ids.add(skin_key)
            head_uv=skin_item.get("head_tex_coord_set",item.get("head_tex_coord_set",0))
            body_uv=skin_item.get("body_tex_coord_set",item.get("body_tex_coord_set",0))
            uv_contract=validate_skin_uv_contract(doc,binary,head_uv,body_uv)
            skin={}
            for zone in ("head_skin","body_skin"):
                path,stored=safe_file(root,skin_item.get(zone),f"{variant_id}.{skin_key}.{zone}")
                record=inspect_texture(path,f"{variant_id}.{skin_key}.{zone}")
                record["path"]=stored
                skin[zone]=record
            package={
                "format":"uvw-skin-override-v1","layout":"two-part",
                "skinId":str(skin_item.get("skin_id") or (item.get("skin_id") if legacy_skin_mode else None) or f"mpfb2_{variant_id}_{skin_key}"),
                "displayName":str(skin_item.get("display_name") or (item.get("skin_display_name") if legacy_skin_mode else None) or f"MPFB2 {variant_id.title()} {skin_key.title()} Skin"),
                "author":str(skin_item.get("author") or item.get("skin_author") or "UVW MPFB2 Pipeline"),
                "targetSourceTopology":topology_id,"targetSourceTopologyVersion":topology_version,
                "zones":{
                    "HeadSkin":{"baseColorUri":skin["head_skin"]["path"],"sha256":skin["head_skin"]["sha256"],
                        "mediaType":skin["head_skin"]["mime_type"],"texCoordSet":head_uv},
                    "BodySkin":{"baseColorUri":skin["body_skin"]["path"],"sha256":skin["body_skin"]["sha256"],
                        "mediaType":skin["body_skin"]["mime_type"],"texCoordSet":body_uv},
                },
            }
            package_id = package["skinId"]
            if not package_id.strip() or package_id in seen_package_ids:
                raise GlbContractError(f"{variant_id} has an empty or duplicate SkinPackage skinId {package_id!r}")
            seen_package_ids.add(package_id)
            package_digest = hashlib.sha256(json.dumps(package, ensure_ascii=False, sort_keys=True, separators=(",", ":")).encode("utf-8")).hexdigest()[:16]
            package_file = f"uvw_skin_{variant_id}_{skin_key}_{package_digest}.json"
            skin_records.append({"id":skin_key,"display_name":package["displayName"],"skin":skin,
                "skin_package":package,"skin_package_file":package_file,"uv_contract":uv_contract})
        records.append({
            "id": variant_id, "display_name": str(item.get("display_name") or variant_id.title()),
            "topology": {"id": topology_id, "version": topology_version, "source_vertex_count": count},
            "glb": asset_record(root, glb_rel, f"{variant_id}.glb"),
            "skins": skin_records,
            "skin": skin_records[0]["skin"],
            "skin_package": skin_records[0]["skin_package"],
            "skin_package_file": skin_records[0]["skin_package_file"],
            "uv_contract": skin_records[0]["uv_contract"],
            "validation": {"source_topology_primitives": primitive_count, "skinned_mesh_nodes": skinned_nodes,
                           "morph_target_bindings": morph_target_bindings,
                           "semantic_morph_sliders": semantic_morph_sliders,
                           "skin_package_count": len(skin_records)},
        })
    female_morphs = morph_definitions_by_gender["female"]
    male_morphs = morph_definitions_by_gender["male"]
    shared_morph_sliders = []
    for morph_id in sorted(set(female_morphs).intersection(male_morphs)):
        if female_morphs[morph_id] != male_morphs[morph_id]:
            raise GlbContractError(f"Shared male/female morph ID {morph_id!r} has incompatible slider semantics")
        shared_morph_sliders.append(female_morphs[morph_id])
    if not shared_morph_sliders:
        raise GlbContractError("Female and male GLBs must share at least one stable UVW morph slider ID")
    manifest = {"format": OUTPUT_FORMAT, "version": 1, "texture_max_dimension": MAX_TEXTURE_DIMENSION,
                "texture_layout": "separate-head-and-body", "shared_morph_sliders": shared_morph_sliders,
                "variants": records}
    output_path = output_path.resolve()
    if output_path == input_path:
        raise GlbContractError("Manifest output must not overwrite the bundle input JSON")
    if output_path.parent != root.resolve():
        raise GlbContractError("Manifest output must be in the bundle input directory so SkinPackage relative paths remain portable")
    # Sidecars are written first; the bundle manifest is the release marker.
    package_files = {skin["skin_package_file"] for record in records for skin in record["skins"]}
    if output_path.name in package_files:
        raise GlbContractError("Manifest output collides with a generated SkinPackage sidecar")
    for record in records:
        for skin_record in record["skins"]:
            write_json_atomic(root / skin_record["skin_package_file"], skin_record["skin_package"])
    write_json_atomic(output_path, manifest)
    return manifest

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", required=True, type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    output = args.output or args.input.with_name("uvw_mpfb2_body_bundle.json")
    try: manifest = build_manifest(args.input, output)
    except (GlbContractError, OSError, ValueError) as exc:
        print(f"UVW_BUNDLE_ERROR: {exc}", file=sys.stderr); return 2
    texture_count = sum(len(variant["skins"]) * 2 for variant in manifest["variants"])
    skin_count = sum(len(variant["skins"]) for variant in manifest["variants"])
    print(f"UVW_BUNDLE_OK variants=2 skin_packages={skin_count} textures={texture_count} output={output.resolve()}")
    return 0

if __name__ == "__main__": raise SystemExit(main())
