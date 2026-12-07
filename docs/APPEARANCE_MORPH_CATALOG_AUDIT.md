# Appearance Morph Catalog — Source Audit and Contract Gap

**Status:** PROPOSED — NOT APPROVED  
**Scope:** Documentation-only audit of the Universal Avatar Specification in the uploaded technical development document and the current `main` implementation.  
**Non-goal:** This document does not invent the missing 110+ parameter names, claim that a complete catalog exists, or add placeholder morph targets.

## 1. Executive finding

The technical development document requires a contract for **110+ classic appearance sliders** (Chapter 18 Architecture Gate, Stage 1) and describes six slider categories in §10.2.2. However, the source table enumerates only **25 parameter identifiers**:

| Category | Explicit identifiers | Count |
|---|---|---:|
| Face | `face.width`, `face.length`, `face.jaw_width`, `face.cheekbone`, `face.chin_length` | 5 |
| Eyes | `eyes.size`, `eyes.spacing`, `eyes.depth`, `eyes.tilt` | 4 |
| Nose | `nose.length`, `nose.width`, `nose.bridge` | 3 |
| Mouth | `mouth.width`, `mouth.upper_lip`, `mouth.lower_lip` | 3 |
| Body | `body.height`, `body.shoulder`, `body.chest`, `body.waist`, `body.hip`, `body.torso_len`, `body.arm_len`, `body.leg_len` | 8 |
| Detail | `detail.muscle`, `detail.neck_thick` | 2 |
| **Total explicitly listed** | | **25** |

Therefore, the source supports the existence of a 110+ target requirement, but it does **not** provide the remaining identifiers or a complete 110+ catalog. The 25 listed IDs are a partial inventory, not proof of 110+ coverage.

## 2. Source-derived behavior that must be preserved

The uploaded technical document establishes these rules:

1. Appearance parameters are normalized to float `[0.0, 1.0]`, with default `0.5`.
2. Network transmission and disk persistence use `uint16_t` quantization over `0..65535`.
3. The five-stage orthogonal pipeline separates:
   - Stage 1: skeleton static proportion adjustment;
   - Stage 2: permanent static appearance morphing;
   - Stage 3: clothing adaptation;
   - Stage 4: dynamic expression and lip-sync;
   - Stage 5: animation, IK, physics secondary motion and skinning.
4. Stage 2 consumes static shape keys with the `morph_*` prefix and bakes them into the customized base mesh.
5. Stage 4 consumes dynamic expression keys with the `expr_*` prefix and adds them at runtime; these must remain orthogonal to permanent appearance.
6. Clothing adaptation is specified as same-name Morph Target passthrough first, then RBF displacement transfer and normal extrapolation.
7. The six source categories and their stated drivers/constraints are reproduced below without expanding their semantics.

## 3. Category driver contract from the source

| Category | Source-stated driver | Source-stated dependency / effect |
|---|---|---|
| Face | Blendshape vertex displacement + Head fine-joint Local Scale | Adjust chin micro-expression joint positions; proportional scaling by `body.height` |
| Eyes | Blendshape + EyeLeft/EyeRight bone Translation | Constrain eyeball pivot so gaze IK remains stable |
| Nose | Vertex Blendshape only | Adjust `slot_glasses` Z/Y offset |
| Mouth | Vertex Blendshape only | Orthogonal to `expr_jawOpen`; update Jaw bone Rest angle |
| Body | Recursive Skeleton Translation/Scaling + Body Blendshape | Recompute Stage 1 Rest Transform; update capsule collider and IK chain lengths |
| Detail | Muscle Blendshape + normal-map + neck-bone Scale | Adjust collar mask and neck/collar gaps |

These are mixed driver domains. In particular, the source does not describe every slider as a vertex morph:
- Body parameters include skeleton proportion changes (Stage 1).
- Eye parameters include bone translation.
- Face parameters include fine-joint local scale.
- Detail parameters include normal-map and neck-bone scale effects.

An implementation that stores all six categories as undifferentiated mesh Morph Targets would not preserve the source's driver model.

## 4. Naming domains: parameter IDs are not mesh target IDs

The source uses dotted parameter identifiers in §10.2.2 (for example `face.width`) but separately specifies mesh-target prefixes `morph_*` and `expr_*` in §10.2.3.

This leaves a contract gap: no canonical mapping table is provided between:
- a persistent user-facing parameter ID (for example `face.width`);
- one or more static mesh Morph Target IDs (for example `morph_face_width`);
- skeleton proportion operations;
- material / normal-map parameter operations;
- runtime expression channels.

Do not silently treat these identifiers as interchangeable. A future approved catalog must explicitly define the mapping, cardinality (one-to-one or one-to-many), target domain, and missing-target behavior.

## 5. Current repository implementation audit (main)

Files inspected:
- `source/avatar_asset/include/uvw/asset/MorphTargetData.hpp`
- `source/avatar_asset/src/MorphTargetData.cpp`
- `source/avatar_asset/include/uvw/asset/AvatarAsset.hpp`
- `source/avatar_asset/include/uvw/asset/AppearanceData.hpp`
- `source/avatar_asset/src/AvatarAssetValidator.cpp`
- `source/avatar_runtime/include/uvw/runtime/avatar/RuntimeMorphState.hpp`
- `source/avatar_runtime/src/RuntimeMorphState.cpp`
- `source/avatar_runtime/src/RuntimeMorphEvaluator.cpp`

### Present

- `MorphTargetData` stores a `morphId`, display name, category, mesh index, position/normal/tangent deltas and weight range.
- `MorphCategory` currently has `Body`, `Face`, `Expression`, `Custom`, and `Muscle`.
- `LogicalExpression` binds a logical expression ID to one or more Morph Target IDs.
- `RuntimeMorphState` stores per-instance Morph Target weights and logical expression weights.
- `AppearanceData` stores appearance entries, material overrides, hidden face groups and clothing fit bindings.
- The validator checks Morph Target ID uniqueness, mesh index, delta array sizes, finite position deltas, and weight range validity.

### Not found in the inspected main-branch tree

- A canonical 110+ appearance slider catalog or versioned parameter registry.
- A parameter schema carrying the source-required normalized default of `0.5` and uint16 persistence/network encoding.
- A `MorphConstraints` dependency graph / constraint evaluator.
- A persistent Appearance Profile value store separate from per-mesh Morph Target weights.
- A defined mapping from dotted slider IDs to `morph_*` mesh targets, skeleton proportion operations, material controls or normal-map controls.
- A dedicated Stage 1 skeleton-proportion parameter evaluator.
- A defined diagnostic/capability contract for a parameter whose required target is absent.

The current `RuntimeMorphState` default weight is sourced from each target's `defaultWeight` (whose struct default is `0.0f`), not from a global appearance-slider default of `0.5`. These are different concepts and should remain separately modeled.

## 6. Required decisions before claiming 110+ compliance

The architecture owner must approve a complete versioned registry with, at minimum, the following fields:

| Field | Requirement |
|---|---|
| `parameterId` | Stable, unique dotted identifier; never silently renamed |
| `displayName` / localization key | User-facing label, separate from stable ID |
| `category` | One of the six source categories, unless formally amended |
| `valueRange` | Source-required normalized `[0,1]` |
| `defaultValue` | Source-required `0.5`, unless an explicit approved exception exists |
| `persistenceEncoding` | `uint16_t`, mapping `[0,1]` to `[0,65535]` |
| `driverDomain` | Mesh morph, skeleton proportion, bone translation/scale, material/normal-map, or explicitly composed |
| `targetBindings` | Explicit target IDs and weights / operations; no inferred name matching |
| `constraints` | Versioned dependencies, bounds and evaluation order |
| `stage` | Stage 1 or Stage 2; never Stage 4 for permanent appearance |
| `capabilityRequirement` | Required asset capability and behavior when absent |
| `version` | Catalog semantic version and compatibility policy |

### Missing-target behavior

A catalog entry must not fabricate a deformation. If an asset does not contain a required Morph Target or driver capability:
- preserve the user's parameter value;
- report the unsupported binding through structured diagnostics/capabilities;
- do not silently map it to an unrelated target;
- do not create zero-delta placeholder targets and count them as implemented.

### Separation rules

- Permanent appearance parameters belong to a persistent profile / appearance state.
- Static `morph_*` target weights are the mesh-deformation bindings consumed by Stage 2.
- Dynamic `expr_*` targets remain Stage 4 and must not modify permanent appearance categories.
- Skeleton proportion operations are Stage 1 data, not ordinary mesh Morph Targets.
- Material and normal-map controls must be represented in a material parameter domain, not misclassified as vertex deltas.

## 7. Acceptance criteria for the future implementation

1. The approved registry contains at least 110 unique, stable parameter IDs, with a traceable source or explicit architecture approval for every entry.
2. The six source categories and all 25 explicitly listed identifiers are preserved unless a reviewed specification amendment says otherwise.
3. Every parameter has a driver-domain declaration and explicit target binding(s).
4. Default value, normalization and uint16 encode/decode round-trip are tested, including boundary values 0, 0.5 and 1.
5. Constraint evaluation is deterministic, cycle-checked and independent of runtime expression evaluation.
6. Stage 1 skeleton proportion evaluation and Stage 2 static morph baking are independently testable.
7. Stage 4 expression weights cannot mutate persistent appearance state or permanent morph weights.
8. Missing target capabilities produce diagnostics; no placeholder morph is counted as coverage.
9. Clothing adaptation receives the final Stage 2 body displacement and is not recomputed as a per-frame expression operation.
10. Asset-level tests use real female and male assets with actual non-zero deformation deltas. A schema-only fixture is not sufficient to claim visual deformation quality.

## 8. Source traceability

Uploaded document: *基于 Overte 内核重构的全球虚拟世界平台技术开发文档.docx*
- §10.1.1: permanent appearance vs. dynamic expression separation (paragraphs 1130–1134).
- §10.1.2: five-stage orthogonal evaluation pipeline (paragraphs 1136–1143).
- §10.2.2: six slider categories, IDs, drivers and constraints (paragraphs 1153–1154 and its table).
- §10.2.3: `morph_*` / `expr_*` naming domains (paragraphs 1157–1161).
- Architecture Gate: 110+ Morph slider parameter contract (paragraph 762).

**Conclusion:** the source establishes a 110+ requirement but supplies only 25 explicit IDs. This audit records the gap; it does not fill it with invented parameters. The document is a proposal pending architecture-owner approval.
