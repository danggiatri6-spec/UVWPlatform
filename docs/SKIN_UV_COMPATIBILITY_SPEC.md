# Skin UV Compatibility Specification

**Status:** Architecture specification / implementation plan. This document does not declare any external human asset accepted as a UVW Canonical Body or Canonical Skin.

## 1. Purpose

Define how UVW determines whether a skin texture can be reused directly, must be reprojected, or cannot safely be used on a target avatar mesh.

The specification separates four independent compatibility dimensions:

1. **Skeleton compatibility** — whether the source rig can drive the target runtime rig.
2. **Geometry compatibility** — whether source and target surfaces have a meaningful spatial/anatomical correspondence.
3. **UV compatibility** — whether source and target UV coordinates represent the same surface regions in a compatible layout.
4. **Material/skin compatibility** — whether the texture channels, semantic zones, color encoding, and material assignment are valid for the target.

Passing one dimension MUST NOT be treated as proof that another dimension passes.

## 2. Terminology

- **Source mesh:** mesh from which skin appearance is sampled.
- **Target mesh:** mesh whose UV layout receives the baked appearance.
- **Source skin:** source texture set and its material/UV metadata.
- **Target UV profile:** versioned description of the target mesh UV layout and semantic regions.
- **Skin zone:** a material/mesh assignment domain such as Head or Body.
- **Semantic region:** an anatomical region label such as Head, Neck, Torso, LeftArm, RightArm, LeftHand, RightHand, LeftLeg, RightLeg, LeftFoot, or RightFoot.
- **Direct UV reuse:** using a source texture on a target without resampling or reprojection.
- **Reprojection:** sampling source appearance through a validated source-to-target surface correspondence and writing it into the target UV layout.
- **Registration:** estimating or applying a transform/deformation that aligns source and target anatomical surfaces. The current SurfaceMapper does not perform registration.

## 3. Compatibility outcomes

Every source-skin/target-mesh pair MUST resolve to one of these outcomes:

### 3.1 DirectUvCompatible

Direct reuse is permitted only when all of the following are established:

- The source texture is authored for the exact target UV profile, or for a separately versioned UV profile proven texel-compatible with it.
- UV set identity and coordinate conventions match.
- Semantic region assignments and material zones match.
- Texture dimensions, channel interpretation, color encoding, and alpha policy are supported.
- The asset manifest identifies the compatible UV profile and its version.

Similar-looking UV islands, matching topology counts, shared skeletons, or matching material names are not sufficient evidence.

### 3.2 ReprojectionRequired

Reprojection is required when source and target UV layouts differ but a valid anatomical surface correspondence can be established.

Before using the current geometric mapper, the pipeline MUST ensure:

- Source and target are in the same model coordinate frame, orientation, and unit scale.
- Their poses are comparable, or an explicit registration step has aligned them.
- Correspondence is constrained by semantic region where necessary.
- Left/right body regions cannot be confused.
- Mapping distance and normal agreement are within asset-specific configured limits.
- Low-confidence and unmapped regions are reported rather than silently accepted.

The current SurfaceMapper performs nearest-surface geometric matching only. It does not satisfy registration or semantic-region requirements by itself.

### 3.3 Unsupported

The pipeline MUST reject or quarantine the conversion when correspondence is ambiguous, anatomy is materially different, required regions are missing, UVs are invalid, texture metadata is unsupported, or quality gates fail.

It MUST NOT silently fall back to material-name guesses, unconstrained nearest-point mapping, or a visually plausible but unverified bake.

## 4. UV profile and semantic region model

### 4.1 Sex/body variants may use separate UV layouts

UVW SHOULD maintain separate versioned UV profiles for female and male canonical body variants unless actual asset measurements prove that one layout can serve both without quality loss.

The profiles SHOULD share the same semantic region vocabulary and material-channel contract. Shared semantic labels do not imply shared UV coordinates or direct texture interchangeability.

### 4.2 Initial semantic region vocabulary

The initial vocabulary is:

- Head
- Neck
- TorsoFront
- TorsoBack
- Pelvis
- LeftUpperArm
- LeftLowerArm
- LeftHand
- RightUpperArm
- RightLowerArm
- RightHand
- LeftUpperLeg
- LeftLowerLeg
- LeftFoot
- RightUpperLeg
- RightLowerLeg
- RightFoot

Additional regions may be introduced through a versioned schema change. Region labels are metadata/constraints; the current rasterizer and mapper do not infer them.

### 4.3 Head and Body skin zones

Head and Body remain distinct skin assignment zones. A FullBody skin package may address both zones, but the runtime must retain explicit material-role validation. UV compatibility does not authorize a skin package to overwrite eyes, teeth, hair, clothing, or accessories.

The explicit glTF material semantic contract is documented separately in `GLB_MATERIAL_SEMANTICS.md`. Material names alone are not semantic evidence.

### 4.4 Annotated UV maps

Each canonical UV profile SHOULD ship with an annotated reference image and machine-readable region metadata. The reference must identify the visible UV islands and their semantic regions, including seam boundaries and left/right orientation.

Annotated images are for human inspection. Automated conversion must consume structured region metadata, not attempt to infer region identity from the image.

## 5. Texture contract

### 5.1 Standard resolution

The standard Skin pipeline MUST default to a maximum output dimension of 2048 pixels per texture axis. Standard-profile assets larger than 2048 in either dimension MUST be rejected or explicitly downscaled through a documented preprocessing step; they must not silently enter the standard runtime asset set.

The output resolution is configurable up to this cap. A 2048 x 2048 output is the initial reference target, not a guarantee that every source can provide sufficient detail.

### 5.2 Initial channel scope

The first accepted bake channel is BaseColor.

Future channel support may include Normal, Roughness, Ambient Occlusion, Metallic, and masks, but each channel requires its own sampling and color/data interpretation rules. Data textures such as Normal and Roughness MUST NOT be treated as sRGB color images.

### 5.3 Image metadata

A skin asset manifest SHOULD record, per image:

- image role/channel;
- width and height;
- pixel format and channel count;
- color encoding (sRGB or Linear where applicable);
- alpha interpretation;
- source file hash;
- decoder and preprocessing version.

The current BaseColorBaker accepts an already-decoded, tightly packed RGBA8 image. It does not decode or encode PNG/JPEG/WebP files.

### 5.4 Padding and mipmaps

A production-ready atlas requires a defined island-padding/dilation policy and mipmap-safe seam treatment. These are not implemented by the current BaseColorBaker. A bake without padding may be used for intermediate diagnostics but MUST NOT be marked production-ready solely because its coverage mask is complete.

## 6. Current Milestone 1E implementation mapping

This section describes current code behavior, not future capability.

### 6.1 UV rasterization (B1)

Current `UvTriangleRasterizer`:

- rasterizes mesh UV0;
- expects finite UV coordinates in [0, 1];
- interprets indices as a triangle list;
- samples texel centers;
- stores target triangle index and target barycentric coordinates;
- reports invalid indices/UVs and overlap diagnostics.

It does not support UDIM, tiled/wrapped UVs, automatic UV repair, multiple selectable UV sets, or island padding.

### 6.2 Surface mapping (B2)

Current `SurfaceMapper`:

- builds a CPU BVH over source triangles;
- maps target UV texel samples to nearest source surface triangles;
- records source triangle index, source barycentrics, source position/normal, distance, normal agreement, and heuristic confidence;
- supports maximum-distance and normal-agreement rejection.

Source and target positions MUST already share the same model coordinate frame, orientation, and unit scale. Confidence is a heuristic score, not a calibrated probability. This module does not perform registration, anatomical landmark fitting, region constraints, or left/right disambiguation.

### 6.3 BaseColor baking (B3)

Current `BaseColorBaker`:

- consumes decoded tightly packed RGBA8 source images;
- interpolates source UV0 from source triangle barycentrics;
- bilinearly samples the source image;
- interpolates RGB in linear light;
- preserves the declared source encoding in the output;
- emits an image and coverage mask.

It does not decode/encode image files, dilate UV islands, heal seams, bake other material channels, support UDIM, or perform anatomical registration.

### 6.4 Pipeline preconditions

The three modules are primitives, not a complete production Skin conversion pipeline. A caller must ensure that the SurfaceMappingReport corresponds to the target rasterization and output dimensions. The caller must also validate registration, region semantics, mapping quality, image metadata, and final atlas padding.

## 7. Required conversion pipeline

The intended pipeline is:

1. **Manifest validation** — verify asset identity, license/provenance, mesh/image hashes, UV set, material roles, image metadata, units, and coordinate frame.
2. **Mesh validation** — validate indices, positions, normals, UVs, skin-zone/material assignments, and required semantic regions.
3. **Registration** — align source and target in a common frame; use landmarks or a more constrained registration method where simple transforms are insufficient.
4. **Region correspondence** — establish source-to-target region mapping and left/right constraints.
5. **Target UV rasterization** — rasterize the selected target UV profile.
6. **Surface mapping** — map target samples to source surface under distance, normal, and region constraints.
7. **Quality gate** — compute coverage, unmapped count, distance distribution, normal agreement distribution, confidence distribution, and per-region results.
8. **BaseColor bake** — sample the source BaseColor into target UV space.
9. **Padding/dilation** — expand island edge colors according to a versioned padding policy.
10. **Output validation** — validate dimensions, channels, encoding, alpha, coverage, seams, and file integrity.
11. **Provenance record** — write the conversion settings, source/target hashes, tool versions, and diagnostics to a reproducible report.

A failed stage MUST stop the standard asset-acceptance path. Diagnostic artifacts may still be emitted, but they must be clearly marked non-production.

## 8. Quality gates and diagnostics

No universal numeric thresholds are specified in this document because they must be calibrated against representative production assets. Thresholds MUST be explicit, configurable, recorded in the conversion report, and tested.

At minimum, report:

- total target UV texel count;
- rasterized texel count and overlap count;
- mapped/unmapped texel counts;
- per-region mapped coverage;
- rejected-by-distance and rejected-by-normal counts;
- mapping distance minimum/median/95th percentile/maximum;
- normal agreement distribution;
- confidence distribution;
- source UV out-of-range or invalid samples;
- bake coverage and uncovered texel count;
- island padding width and policy version;
- output dimensions, channel layout, and color encoding.

A global coverage percentage MUST NOT hide a missing or failed anatomical region. Acceptance must evaluate required regions independently.

## 9. Test plan

### 9.1 Deterministic unit tests

- direct UV compatibility requires matching UV profile IDs and versions;
- mismatched UV profile requires reprojection or rejection;
- invalid or missing region metadata fails closed;
- left/right region mismatch is rejected;
- source/target coordinate-frame mismatch is rejected before mapping;
- maximum-distance and normal-agreement limits are enforced;
- per-region coverage is computed correctly;
- low-confidence samples remain diagnosable and are not silently treated as valid;
- BaseColor output dimensions cannot exceed the standard 2048-pixel cap;
- sRGB and Linear source images preserve the documented color behavior;
- uncovered texels remain represented in the coverage mask;
- padding tests verify island-edge extension without bleeding across unrelated islands;
- output validation catches malformed image storage and invalid metadata.

### 9.2 Integration fixtures

Create small synthetic meshes with known correspondences:

- identical mesh and identical UV profile (direct reuse);
- same geometry with different UV layout (reprojection);
- known translated/rotated source and target requiring explicit registration;
- adjacent but semantically different surfaces that defeat unconstrained nearest-neighbor matching;
- mirrored left/right limb surfaces;
- head/body split with a controlled neck seam;
- partial coverage and intentionally missing regions;
- overlapping UV islands;
- degenerate and reversed-normal triangles.

### 9.3 Production asset acceptance

No external candidate is accepted based only on its publisher description or triangle/bone counts. Acceptance requires the actual binary asset, license evidence, reproducible measurements, and successful conversion/visual inspection.

The initial candidate set may include MakeHuman base meshes and system proxies, Innerscene male/female GLBs, and Blender Studio human base meshes. Their actual UV compatibility, topology, weights, and texture quality remain to be measured.

## 10. Canonical body decision policy

Canonical Body selection is separate from Skin profile selection and Rig selection.

A candidate must be evaluated independently for:

- topology suitability and deformation;
- UV layout and region coverage;
- neck/head/body seam strategy;
- material segmentation;
- skinning quality and bind pose;
- morph/shape extensibility;
- texture resolution and appearance quality;
- license/provenance;
- conversion repeatability and runtime cost.

A candidate MUST NOT become Canonical Body solely because it has a convenient rig, a high-quality texture, a low triangle count, or an existing MakeHuman/Overte/VRM adapter.

## 11. Explicit non-goals of this specification

This document does not:

- select a final male or female Canonical Body;
- assert that male and female UV layouts are identical;
- assert that any Innerscene, MakeHuman, Blender Studio, Ara 3D Gen, or Overte asset has passed binary inspection;
- claim that the current SurfaceMapper performs anatomical registration;
- claim that the current baker produces production-ready atlases;
- define final numeric quality thresholds without empirical calibration;
- authorize texture/material assignment based on names alone.

## 12. Implementation sequence

1. Add a machine-readable UV profile and semantic-region metadata model.
2. Add a compatibility classifier with DirectUvCompatible / ReprojectionRequired / Unsupported outcomes.
3. Add preflight checks for coordinate frames, units, UV set, and region metadata.
4. Add region-constrained mapping inputs and per-region diagnostics.
5. Add registration as a separate stage; do not hide it inside SurfaceMapper.
6. Add per-region quality gates and reproducible conversion reports.
7. Add image decoder/encoder integration and the 2048-pixel standard profile cap.
8. Add UV island dilation/padding and mipmap seam tests.
9. Validate against real male/female assets before choosing Canonical Body.

---

**Acceptance status:** Specification only. No new runtime code, binary asset measurements, or visual Skin conversion acceptance is claimed by this document.
