# HiFi Asset Corpus Research (`K:\UVW\docs\HIFI_ASSET_CORPUS_RESEARCH.md`)

**Corpus Location:** `K:\UVW\research\hifi_asset_corpus\`  
**Summary Report:** [EXTRACTION_SUMMARY.md](file:///K:/UVW/research/hifi_asset_corpus/asset_reports/EXTRACTION_SUMMARY.md)

---

## 1. Technical Conclusions

1. **Corpus Acquisition & Integrity:** All **8** HiFi/Vircadia avatar repositories were cloned cleanly (`39` FBXs, `36` FSTs, `1` Blend, `9` standalone images = `93` repo files; `0` download errors, `0` FBX parse errors).
2. **Embedded Media Extraction:** **289** embedded textures were extracted bit-for-bit from binary FBX `Video` nodes (`extracted_textures/`), alongside **6** resolved external textures and **18** missing external references.
3. **Model & Skin Structure:**
   - **29 / 39** FBXs carry facial/body BlendShapes (typically Mixamo/Adobe Fuse ~50–190 shape keys, e.g., `mattberg88_Avatars` Fuse avatars, `Me_FuseSculpted.fbx`, `Bri.fbx`).
   - **38 / 39** FBXs have valid UVs (all humanoid avatars), and **2** models (`ty.fbx`, `mark_springfield4.fbx`) have distinct Head vs Body texture bindings.
   - Standard HiFi/Mixamo 54–67 bone hierarchies dominate the corpus.

## 2. License Risk Assessment (Critical)

- **0 / 8 repositories** include a valid `LICENSE` or `COPYING` grant (`Ali-Sha/Avatar`, `pravsha/Avatar`, `The1Bill/HiFi-Avatars` only contain minimal `README.md` notes; the remaining 5 have no license files at all).
- Many models appear to be **Adobe Fuse / Mixamo** or third-party exports uploaded by individual HiFi users.
- **Policy:** All **93** repo files and **289** extracted textures are strictly classified as **Unknown License (Research-Only)** and **MUST NOT** enter any commercial product asset library.

## 3. Open Issues & Next Steps

1. **18 Missing External Textures:** Primarily `BentLent_hifi-avatars/Avatars/arcaaenfemale/` and `mattberg88_Avatars` external paths referencing local author drives.
2. **Blender Version Note:** The pre-installed Blender on this host is `2.59` (lacks binary FBX 7.x import), so extraction and structural auditing were performed via **Python binary FBX `Video` parser + Godot 4.7.2 (`ufbx`)**.
3. **Next Step (Awaiting User Approval):** Keep corpus strictly for technical UV/BlendShape/material-pipeline research (`HiFi Skin Extractor`), and source only explicitly licensed (`CC0` / `Apache-2.0` / `CC-BY`) assets for production.
