# Milestone 1E-C2 — Ara 3D Gen Male/Female Import Acceptance Gate

**Status:** Audit gate defined; real-asset import is blocked pending repository access to the source binaries and importer capability work.

## 1. Decision

Ara 3D Gen remains a **candidate base-mesh and rig source**, not an accepted UVW Canonical Body.

The existing research report records promising source characteristics: female/male meshes of approximately 63,988/63,982 vertices and 120,068 triangles each; a shared MakeHuman-derived topology and UV layout; 69 game-rig joints; 34 facial/viseme morph targets; and an original 2048×2048 skin image. These are reported measurements from the earlier asset audit, not measurements independently reproduced by UVW's current importer.

The audited files are referenced under the workstation path `K:\UVW\research\avatar_candidate_audit\ara3dgen\`. They are not present as binary assets in the inspected Git branch. The report's `file:///` links are local workstation references, not repository assets. Therefore this increment does not claim that either candidate was imported, rendered, or accepted.

## 2. Evidence reviewed

- `docs/ARA3DGEN_AVATAR_AUDIT.md`: source model measurements, material groups, UV allocation, skin image caveats, rig, weights, morph inventory, and source/license assertions.
- `docs/STANDARD_AVATAR_AUDIT.md`: UVW standard-avatar direction, Head/Body UV split experiment, and remaining canonical rig/morph/runtime gaps.
- `research/MILESTONE_1D_4_SKIN_INTEGRATION_AUDIT.md`: confirms that resource URI resolution, image decoding, GPU texture creation, and Avatar rendering were not implemented in that audited state.
- `source/avatar_import/src/GlbVrmImporter.cpp`, `GlbVrmImporter.hpp`, `source/avatar_asset/...`: current importer and asset model contracts.

## 3. Current importer capability and blockers

The existing `GlbVrmImporter` is a real, limited GLB/VRM binary importer. Its current code reads GLB JSON/BIN chunks, basic PBR material factors, the first skin's joint list, POSITION/NORMAL/TEXCOORD_0, triangle indices, and JOINTS_0/WEIGHTS_0 into the current AvatarAsset builder. The existing GLB test is a synthetic 15-joint triangle fixture.

It is **not yet sufficient to accept the Ara 3D Gen assets**:

1. **Images and textures:** the importer does not parse `images`, `textures`, samplers, embedded image bufferViews, or image dimensions, and does not create ResourceRefs for the source texture payloads. The asset model can refer to resources, but there is no end-to-end image decode/upload/render path.
2. **Morph targets:** the importer does not decode primitive `targets` or preserve `extras.targetNames`; the reported 34 facial/viseme targets would be lost.
3. **Inverse bind matrices:** the importer does not read `skins[0].inverseBindMatrices`; the AvatarAsset bind pose is built from imported joint transforms. This requires explicit comparison against the source IBM data before accepting skin deformation.
4. **Material semantics:** imported materials default to `MaterialSemanticRole::Generic`. Material names must not be guessed into skin roles. The C1 fail-closed runtime contract requires explicit `HeadSkin` and `BodySkin` roles before skin overrides are permitted.
5. **Accessor validation:** the current accessor reader does not fully enforce glTF accessor component/type contracts before reading vertex attributes. It must be hardened against unsupported component types, sparse accessors, invalid stride/alignment, and malformed data before production asset ingestion.
6. **Scene transforms and hierarchy:** the current joint extraction uses skin-joint nodes and their direct parent relation only. Non-joint helper ancestors and mesh-node transforms need explicit coverage; source rest-pose/model-space equivalence must be demonstrated, not inferred from matching joint names.
7. **Production texture output:** the current importer does not perform the planned Head/Body texture split, de-lighting, UV repacking, or texture baking.

Until these gaps are addressed, a successful `ImportResult` from the current importer is not a complete Ara asset acceptance result.

## 4. Required acceptance evidence

Both female and male source assets must be tested independently, with source hashes recorded. Acceptance is a paired result: passing one sex does not imply the other passes.

| Area | Required evidence | Acceptance rule |
|---|---|---|
| Provenance | Original source URL/revision, exporter version, exact file SHA-256, license files and asset-level license chain | Commercial-use rights verified for the exact mesh, textures, morphs and any included third-party data |
| Geometry | Mesh/primitive inventory, POSITION accessor counts, triangle counts, bounds, connected-component report | Expected source counts are reproduced; no missing body regions or accidental duplicate mesh instances |
| Shared topology | Female/male topology signature and vertex/index correspondence report | Same intended topology domain is proven; near-equal counts alone are insufficient |
| UV | TEXCOORD_0 bounds, flipped/degenerate/overlap report, seam inventory | UV data is finite and valid; Head/Body split preserves seam correspondence and does not introduce cracks |
| Skin texture | Embedded image dimensions, MIME, color-space declaration, alpha, image hash | Final target uses separate Head and Body maps, each no larger than 2048×2048; original baked shadows/watermark are not accepted as final albedo |
| PBR | BaseColor, Normal, Roughness, AO, metallic channel and sampler audit | No fabricated maps; missing channels are explicitly reported; output channel conventions are documented |
| Materials | Primitive-to-material map and explicit semantic-role manifest | Only actual skin surface slots are tagged HeadSkin/BodySkin; Eyes, Teeth, Tongue, Eyelashes, Eyebrows, Hair and Clothing are never inferred to be skin |
| Skeleton | All joint names, parent indices, rest local/model transforms, skin joint order, inverse-bind matrices | Expected 69-joint source rig is fully accounted for; helper ancestors and joint-index mapping are preserved or deliberately baked |
| Skinning | JOINTS_0/WEIGHTS_0 component types, influence counts, per-vertex sums, zero-weight vertices | Every deforming vertex has valid in-range influences; weights normalize within tolerance; no silent fallback to joint 0 |
| Morphs | Target count, names, per-mesh target arrays and delta counts | All 34 reported facial/viseme targets are preserved and mapped; body/face macro morph availability is separately declared |
| Runtime | AvatarAssetValidator output, AvatarInstance creation, pose/morph/skin tests, visual comparison | Import, skin deformation, face morphs, Head/Body skin assignment and seam appearance all pass in UVW; CI alone is not visual acceptance |

## 5. 2K texture policy

The source audit reports that the original single 2048×2048 skin atlas gives the frontal face only about 9.64%–10.08% of atlas area (roughly 636–650 square-equivalent pixels). This is not adequate evidence for the final face-quality target.

The target pipeline should produce:
- `HeadSkin`: one 2048×2048 BaseColor map, with matching-size Normal/Roughness only when those maps are genuinely authored or baked from valid source data.
- `BodySkin`: one 2048×2048 BaseColor map, with matching-size Normal/Roughness only when available.
- Shared neck boundary coordinates and a seam validation report.

No default output map may exceed 2048×2048. The 512×512 source roughness image must not be silently upscaled and described as newly gained detail. Any higher-resolution optional tier requires a separate memory/loading decision.

## 6. Required importer work before real-asset acceptance

Implement and test, in separate reviewable increments:

1. Harden GLB container/accessor parsing and reject unsupported or malformed accessors instead of silently skipping or substituting data.
2. Preserve source skin joint ordering, full node ancestry/rest transforms, and inverse-bind matrices with explicit coordinate-space rules.
3. Import morph target deltas and target names without losing per-mesh target indexing.
4. Parse embedded image/texture/material references and preserve image bytes plus dimensions/encoding metadata; keep image decoding as a separately testable resource-pipeline stage.
5. Add an explicit, versioned material-role manifest for this source asset. Do not infer skin roles from material names at runtime.
6. Add a Head/Body UV split/bake acceptance path and tests for neck continuity, UV coverage, and the 2K budget.

## 7. Current acceptance result

- Candidate selection: **RETAIN AS RESEARCH CANDIDATE**.
- Actual female GLB import: **NOT RUN — binary not present in inspected repository branch**.
- Actual male GLB import: **NOT RUN — binary not present in inspected repository branch**.
- Texture decode and 2K Head/Body output: **NOT IMPLEMENTED / NOT VERIFIED**.
- Morph and inverse-bind preservation by current GLB importer: **NOT IMPLEMENTED**.
- UVW runtime visual acceptance: **NOT RUN**.
- C1 skin semantic guard: Ubuntu Debug and Release CI passed in run [47742401431](https://github.com/danggiatri6-spec/uvw/actions/runs/47742401431); this validates the C1 code/tests only and does not change the real-asset status.

**Exit condition:** do not promote Ara 3D Gen to Canonical Body until both real source binaries pass the evidence table above and the generated UVW assets pass runtime and visual acceptance.
