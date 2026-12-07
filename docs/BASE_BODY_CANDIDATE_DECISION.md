# Base Body Candidate Decision Record

**Status:** PROPOSED — NOT APPROVED  
**Decision scope:** Select and qualify a production base-body candidate for UVW's single Universal Avatar System.  
**Decision:** Keep Ara3DGen / MakeHuman-derived Female and Male as the leading *technical candidate pair*, but do not designate either export as the canonical production body yet. No other inspected candidate currently has equivalent documented topology, rig, morph and skin evidence with a clear license chain.

## 1. Executive decision

The existing repository research supports the following provisional direction:

- Use a MakeHuman-derived female/male pair as the first controlled body candidate.
- Treat the pair as one UVW body family, not as proof that both exports are already one identical vertex-index topology.
- Keep one UVW canonical skeleton contract. The candidate's 69-bone Mixamo-like rig must be converted by an offline adapter into the approved UVW rig; it must not become a second runtime skeleton.
- Rebuild the body-shape export pipeline so permanent appearance sliders produce real mesh deltas or approved skeleton-proportion operations. Do not count build-time baked parameters as runtime Morph Targets.
- Split HeadSkin and BodySkin into independent material/UV zones, with each texture no larger than 2048×2048. Use separate 2K Head and 2K Body maps as the initial budget, subject to seam and visual validation.
- Do not ship the original candidate Albedo as a production skin. Its baked shading, scalp stubble/noise, watermark and missing normal map make it reference-only until remade.

This is a candidate-selection decision, not canonical approval.

## 2. Evidence already recorded in repository research

The following are claims from the repository's existing audit reports, not a fresh re-export performed by this PR.

### 2.1 Ara3DGen / MakeHuman candidate

Source: `docs/ARA3DGEN_AVATAR_AUDIT.md`

| Property | Female export | Male export |
|---|---:|---:|
| Height | 1.6045 m | 1.7414 m |
| Vertices | 63,988 | 63,982 |
| Triangles | 120,068 | 120,068 |
| Skeleton joints | 69 | 69 |
| Skin texture | 2048×2048 | 2048×2048 |
| Runtime morph targets in export | 34 | 34 |

Additional report findings:
- Body surface is one continuous body mesh, split into 8 material primitives/groups: Skin, Mouth, Skin details, Eyes, Eyebrows, Eyelashes, Teeth and Tongue.
- The reported UV overlap is 0.0004; no negative-area flipped triangles were found.
- The face front occupies about 9.64%–10.08% of the single 2K skin map (approximately 636–650 square-equivalent pixels).
- The original Albedo contains baked shadows, scalp stubble/noise and a MakeHuman watermark; no normal map or independent AO map was present. GLB had a 512×512 roughness image.
- The 34 exported targets are 20 facial expression targets plus 14 visemes. They are not the 110+ permanent appearance sliders.
- The report states that 606 MakeHuman body/gender/shape targets were baked into the exported vertices at build time, not exported as runtime Morph Targets.
- The report records an empty 153-byte `targets.pack` placeholder in the checked Ara3DGen environment; the audit team compiled a temporary 606-target pack from the vendor MakeHuman target source to generate the reported sex-specific shapes.

### 2.2 Important topology qualification

Female and male exports have **different vertex counts** (63,988 vs 63,982), despite equal triangle counts and the report's same-source topology claim.

Therefore, do not assume:
- vertex-index-identical female and male meshes;
- one Morph delta array can be applied unchanged to both;
- a shared UV index map is identical without a direct index/topology comparison.

Before selecting a shared topology, compare vertex order, face indices, UV seams, material partitions, skinning indices and per-vertex correspondence. If they differ, either:
1. maintain two topology variants with a shared semantic parameter catalog and variant-specific target deltas; or
2. regenerate both sexes from a single canonical topology and prove vertex correspondence.

The asset validator requires each Morph Target's position delta count to equal the target mesh vertex count. A cross-variant shared delta array cannot bypass that invariant.

### 2.3 Other candidate evidence

- `docs/PRISCILLA_SKIN_AUDIT_SUMMARY.md`: Priscilla resource acquisition failed (403 / historical paths unavailable); geometry, UV, maps and license are not verified. It is not a current base-skin candidate.
- `docs/HIFI_ASSET_CORPUS_RESEARCH.md`: the inspected 8-repository HiFi/Vircadia corpus has no valid LICENSE/COPYING grants. Keep it research-only; do not place its assets in production.
- `docs/STANDARD_AVATAR_AUDIT.md`: identifies the need for a controlled male/female body family, independent Head/Body skin zones, body proportion controls and a skin rendering bridge.

## 3. What Ara3DGen does and does not solve

### It provides a strong starting body and facial rig

- Detailed female/male meshes with matching reported triangle counts.
- Quad-derived topology retained in FBX.
- A 69-joint source rig with facial auxiliaries and complete finger chains.
- 34 exported facial/viseme targets.
- A MakeHuman target-generation source path for 606 shape targets.
- Reported CC0 MakeHuman asset basis and MIT Ara3DGen code basis.

### It does not provide the finished UVW canonical body

1. The source rig is not the approved UVW Canonical Rig. It needs an explicit offline mapping and validation.
2. The 606 body targets are baked at export time, not available as 606 runtime target arrays.
3. The 34 exported expression targets do not equal ARKit 52 and do not satisfy the permanent 110+ appearance catalog.
4. Female/male vertex counts differ; exact shared topology has not been proven.
5. Original skin textures fail UVW's quality target and must be repainted/rebuilt.
6. The audit's license summary is not a substitute for an asset-by-asset license/provenance manifest in the shipped package.
7. The report itself says UVW Runtime import/render behavior was not yet tested with these actual GLB/FBX assets.

## 4. Skin UV and texture budget decision

The candidate audit reports a natural neck UV seam and a split experiment that created separate Head and Body material regions without duplicating geometry vertices. The related standard-avatar audit reports:
- Head region: 31,130 triangles, separate 2K Head map, reported UV-area gain 1.97×.
- Body region: 74,224 triangles, separate Body map.
- Head and Body are compatible in concept with `MaterialSemanticRole::HeadSkin` / `BodySkin` and `SkinZone::Head` / `Body`.

These are existing repository experiment results and still require independent artifact inspection and engine validation.

**Texture budget for the candidate pipeline:**
- Head Albedo: maximum 2048×2048.
- Body Albedo: maximum 2048×2048.
- Head Normal / ORM: maximum 2048×2048 each.
- Body Normal / ORM: maximum 2048×2048 each.
- Lower resolutions are allowed when quality permits.
- Do not use 4K/8K maps to compensate for a poor UV layout.
- Use consistent color space, tangent basis, normal convention and texel-density policy across the neck seam.

A 2K+2K split is a budget proposal, not a visual-quality pass. Face close-up, ears, scalp, neck transition, hands and feet must be inspected at target camera distances.

## 5. Mapping into the UVW architecture

The candidate must be imported offline into the one UVW internal representation.

| Source asset concept | UVW destination |
|---|---|
| Female/Male body mesh | `AvatarAsset.meshes[]` |
| Source 69-joint rig | Offline rig adapter -> approved `deformSkeleton` + `canonicalRig` |
| Bind transforms / inverse binds | `BindPose`, verified against the converted skeleton |
| 34 expression / viseme targets | `MorphTargetData` with explicit target IDs and `MorphCategory::Expression` |
| MakeHuman 606 body-shape targets | Offline generation of permanent variant-specific Morph deltas and/or Stage 1 proportion operations |
| Head / Body skin material regions | `MaterialSemanticRole::HeadSkin` / `BodySkin` |
| Head / Body skin maps | `RuntimeSkinOverride` / `SkinPackage` resources |
| Clothing surface fits | `AppearanceData::clothingFits`, only after actual fit maps are generated and validated |

The source rig's extra joints (for example WeaponR, HeadTop_End and source-specific finger segments) must be explicitly mapped, dropped with diagnostics, or represented as approved extension bones. Do not silently renumber or force-fit them into existing Canonical Bone IDs.

## 6. Implementation blockers found in the current code

The repository has useful foundations:
- `MaterialSemanticRole::HeadSkin` and `BodySkin`;
- per-instance `RuntimeSkinOverride`;
- `SkinPackageManifest` with two-part Head/Body zones;
- `AvatarAsset.meshes[]`, multi-material submeshes and multiple UV sets;
- `MorphTargetData` with per-mesh delta arrays;
- clothing vertex-fit and hidden-face metadata.

But these foundations do not establish a working body pipeline. Remaining gates include:

1. **No production candidate asset checked into the repository:** the audit reports refer to local archive paths; the GitHub tree contains the reports and runtime code, not the candidate FBX/GLB/texture payloads.
2. **No validated importer round-trip for the actual candidate:** the current GLB/VRM importer must not be assumed to preserve all 69 joints, 34 targets, skinning, materials and UV partitions without a real test.
3. **No permanent body Morph target export:** the 606 build-time MakeHuman targets need a deterministic offline exporter that produces UVW mesh deltas and stable IDs, or a controlled canonical-topology regeneration pipeline.
4. **No approved female/male topology policy:** vertex correspondence is not proven by equal triangle counts.
5. **No final production skin maps:** the source Albedo is unsuitable without repainting and physically consistent normal/roughness authoring.
6. **No end-to-end rendering validation:** material roles and SkinPackage metadata do not themselves load/decode images or bind them in the Overte renderer.
7. **No complete clothing adaptation validation:** vertex-fit references exist as data, but a production garment set and deformation stress tests are still required.

### Code review note: SkinPackage application should be transactional

The current `applySkinPackage()` applies HeadSkin first and BodySkin second. If the HeadSkin override succeeds but the BodySkin material slot is absent or rejected, the function returns false while leaving the HeadSkin override applied. This creates a partial-application state.

Before marketplace use, change the operation to validate all requested zones and target slots first, then commit both overrides atomically (or restore the prior state on failure). Add a regression test for a package whose HeadSkin target exists but BodySkin target does not.

This is an implementation finding from reading `source/avatar_runtime/src/SkinPackage.cpp`; it has not been changed in this documentation-only proposal.

## 7. Required acceptance gates before canonical approval

### Gate A — Source and licensing
- Store original source URLs, exact source revision, asset-pack name, license text/version and SHA-256 for every source asset.
- Confirm the license applies to exported mesh, textures, target data and derived UV/texture work.
- Exclude the unknown-license HiFi corpus and inaccessible Priscilla asset.
- Ensure no empty `targets.pack` silently produces a neutral/malformed body.

### Gate B — Topology and geometry
- Verify exact vertex/face index correspondence between female and male, or formally approve variant-specific topology.
- Verify manifoldness, normals, UV seams, material partitions, no degenerate triangles and no unintended duplicate vertices.
- Verify dimensions, ground plane, A/T pose and anatomical proportions.
- Preserve the user's 2048×2048 per-map texture ceiling.

### Gate C — Skeleton and skinning
- Map source rig to the approved UVW canonical rig without a second runtime skeleton.
- Validate parent order, bind pose, inverse bind matrices and all skin weights.
- Measure deformation at shoulders, elbows, wrists, hips, knees, ankles, neck and jaw.
- Verify fingers, eye pivots, jaw and tongue capabilities accurately.

### Gate D — Morph and proportions
- Export real non-zero permanent shape deltas from the MakeHuman target source.
- Separate Stage 1 skeleton proportion controls from Stage 2 mesh Morphs.
- Maintain separate target buffers if female/male topology differs.
- Verify expression/viseme targets remain Stage 4 and cannot alter permanent body/face targets.
- Build the 110+ parameter catalog only after each parameter has a real driver and target binding.

### Gate E — Skin and clothing
- Produce clean Head/Body Albedo, Normal and ORM maps at <=2K per map.
- Verify neck seam continuity under lighting and head rotation.
- Verify skin color and roughness consistency across zones.
- Test clothing fit and hidden-face behavior across extreme body proportions.
- Validate SkinPackage atomic application, topology compatibility and missing-zone behavior.

### Gate F — Real engine proof
- Import the real female and male candidate files using the UVW importer.
- Inspect both with `avatar-inspector`.
- Render in the actual Overte integration path.
- Record screenshots and quantitative reports; a schema fixture or mock importer is not sufficient.

## 8. Proposed next execution sequence

1. Recover and checksum the exact audited female/male FBX and GLB files, MakeHuman target source and UV-split experiment outputs from the existing local archive.
2. Re-run topology/index correspondence checks and establish whether there is one shared topology or two variants.
3. Implement a deterministic MakeHuman target-to-UVW Morph exporter, starting with a small verified set (height, weight/body mass, shoulder, waist, hip, arm length, leg length and selected facial parameters) before scaling to 110+.
4. Fix SkinPackage atomic application and add regression tests.
5. Produce clean two-zone 2K skin maps; do not reuse the baked-shadow/watermarked source Albedo.
6. Run actual import, inspection and renderer tests before canonical-body approval.

## 9. Approval statement

This record proposes Ara3DGen / MakeHuman-derived Female and Male as the leading technical candidate pair. It does **not** approve the pair as UVW's canonical production body, does not certify the license chain, and does not claim that runtime body Morphs, skin rendering or clothing adaptation are complete.

Canonical approval requires all Gates A–F and an explicit architecture-owner decision.
