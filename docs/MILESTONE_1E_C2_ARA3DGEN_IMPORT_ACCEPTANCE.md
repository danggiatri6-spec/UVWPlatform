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

The GLB importer source was audited on the separate integration line `feature/platform-world-runtime-core` at commit `3c2af9545aaeff51a66e876150c7e7847e8aaa33` (importer blob `19ea866531f1440a842cd886c6c1871de92f30b5`). This code is **not present in the C2 PR's own base branch**; the repository currently has separate development lines for skin conversion (PR #14–#16) and the full MPFB2/avatar importer (PR #11–#13). PR #17 is the integration-line follow-up for explicit material semantics.

The audited importer already reads GLB JSON/BIN chunks; PBR material factors and texture references; embedded image bytes from bufferViews and base64 data URIs; external image URIs; primitive POSITION/NORMAL/TANGENT/UV attributes; JOINTS_0/1 and WEIGHTS_0/1; the first skin's inverse-bind matrices; and primitive morph POSITION/NORMAL/TANGENT deltas with target names and UVW morph metadata. It is therefore incorrect to describe image-resource preservation, morph import, or inverse-bind-matrix reading as wholly unimplemented. The current tests are synthetic; they do not prove Ara asset compatibility or image decoding/rendering.

It is **not yet sufficient to accept the Ara 3D Gen assets**:

1. **Image resource pipeline:** image payloads and material texture references are preserved, but image bytes are not decoded to inspect dimensions, channel format, color profile, alpha, or actual pixel content. Sampler state is not fully represented. There is no end-to-end image decode, GPU upload, or rendered-material acceptance.
2. **Morph acceptance:** primitive `targets` are decoded for POSITION/NORMAL/TANGENT and `extras.targetNames` plus UVW morph metadata/default weights are supported. However, the reported 34 facial/viseme targets have not been independently counted or verified on the actual Ara files, nor checked against the UVW facial control contract.
3. **Inverse-bind validation:** the importer reads the first skin's FLOAT MAT4 inverse-bind accessor and maps matrices into UVW joint order when the counts and mapping are complete. Invalid/missing data can leave this optional array empty; no source-vs-runtime bind-pose equivalence test has been run on Ara assets.
4. **Material semantics:** the audited importer version infers semantic roles from material names (for example, `HeadMat` / `BodyMat`). This is not a trusted source of skin identity and conflicts with the fail-closed policy. PR #17 replaces name inference with explicit `material.extras.uvwSemanticRole`; until that change is integrated and CI-verified, untrusted names must not authorize skin overrides.
5. **Accessor validation:** the reader performs basic bufferView/accessor range, count, element-size, and stride bounds checks, but does not implement sparse accessors or the complete glTF component/type/alignment/stride validation matrix. Several unsupported optional attributes are skipped rather than consistently causing a hard import failure. Production input needs strict fail-closed validation.
6. **Skeleton and scene hierarchy:** the audited importer reads only the first skin. It builds the deform skeleton from skin-joint nodes and links a joint to its parent only when that parent is also in the skin's joint list; non-joint helper ancestors are not preserved in this importer path. Mesh-node and ancestor transforms are rejected unless identity, and multiple node instances of one mesh are rejected. Rest-pose/model-space equivalence still requires explicit evidence.
7. **Skin-weight safety:** invalid or unresolved influences are currently skipped, and a vertex with no usable influences receives a joint-0 fallback. That behavior is not acceptable as a silent production acceptance path; malformed/incomplete weights must be diagnosed and rejected or explicitly reported under a documented static/unskinned policy.
8. **Production texture output:** the importer does not perform the planned Head/Body texture split, de-lighting, UV repacking, or texture baking.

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
- Image resource payload/reference preservation: **IMPLEMENTED IN THE SEPARATE IMPORTER BRANCH; image decoding/dimension inspection/rendering NOT IMPLEMENTED**.
- Morph delta and inverse-bind parsing: **IMPLEMENTED IN THE SEPARATE IMPORTER BRANCH; actual Ara asset correctness NOT VERIFIED**.
- Explicit material semantics: **IN PROGRESS IN PR #17; not yet integrated or CI-verified**.
- Accessor strictness, helper-joint hierarchy, and fail-closed skin-weight validation: **REMAINING IMPORTER GAPS**.
- UVW runtime visual acceptance: **NOT RUN**.
- C1 skin semantic guard: Ubuntu Debug and Release CI passed in run [47742401431](https://github.com/danggiatri6-spec/uvw/actions/runs/47742401431); this validates the C1 code/tests only and does not change the real-asset status.

**Exit condition:** do not promote Ara 3D Gen to Canonical Body until both real source binaries pass the evidence table above and the generated UVW assets pass runtime and visual acceptance.
