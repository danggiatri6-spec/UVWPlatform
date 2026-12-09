# SL Mesh Avatar Internal Asset Specification

**Status:** Draft for architecture review  
**Scope:** UVW internal asset and appearance model for Second Life (SL) Mesh Avatar compatibility  
**Target:** SL Legacy Skeleton + optional Project Bento extensions; multi-part rigged mesh composition  
**Out of scope:** SL Inventory/Viewer login protocols, SL content services, universal cross-format avatar support, and production DAE parsing in Phase 1.

This document turns the SL compatibility direction in the master technical specification (§18.3.2, §18.3.3, §19.5) into a reviewable internal data contract. It is a proposal, not an implementation claim. Field names and enums are conceptual until approved and mapped to the existing C++ types.

## 1. Design goals and non-goals

### 1.1 Goals

1. Represent one avatar as one shared skeleton plus multiple independently stored Mesh Parts.
2. Preserve each Mesh Part's source-local skin joint palette, source joint ordering, vertex weights, and bind matrices.
3. Map source joint identities to stable UVW avatar joint identities without confusing source IDs, stable IDs, array indices, or UVW Canonical Bone IDs.
4. Support SL Legacy Skeleton as the base joint set and Bento joints as optional extensions.
5. Represent rigid and rigged attachments without creating independent skeleton instances for each part.
6. Preserve wearable-provided Joint Position Override candidates and resolve conflicts deterministically.
7. Represent material slots, per-part material assignments, alpha-mask/visibility behavior, and ordered appearance composition.
8. Keep all SL/DAE-specific parsing and source quirks at the importer boundary.
9. Preserve the existing ownership split: immutable shared AvatarAsset, mutable AvatarInstance, immutable per-frame AvatarFrameState.

### 1.2 Non-goals

- No requirement to import VRM, generic glTF/GLB, FBX, MakeHuman, or scanned-human assets.
- No SL Inventory, account, login, Viewer network protocol, or hosted content-service implementation.
- No requirement that every Mesh Part use every skeleton joint.
- No fixed 65-joint SL skeleton requirement.
- No assumption that every SL asset contains Bento extensions, facial channels, ARKit 52 expressions, or morph targets.
- No claim of full SL Viewer appearance fidelity until real, licensed fixtures and reference behavior are available.

## 2. Identity domains — MUST remain separate

The implementation must not collapse the following identity domains:

| Identity | Meaning | Stable across reordering? | Used by |
|---|---|---:|---|
| `SourceJointId` | Joint identity/name/path as represented by the source DAE/SL asset | Source-defined | Import diagnostics and provenance |
| `AvatarJointId` | Stable UVW identity for one joint in the SL-compatible AvatarSkeleton | Yes | Skeleton references, attachments, overrides |
| `JointIndex` | Dense index into one concrete SkeletonDefinition array | No | Runtime pose arrays and fast evaluation |
| `PaletteIndex` | Dense index into one Mesh Part's local skin palette | No | Per-part vertex skin influences |
| `BoneID` | Existing UVW Canonical Bone semantic identity | Yes within its registry | Optional semantic/animation mapping only |
| `SourceAttachmentPointId` | SL attachment-point numeric identity/name from the source ecosystem | Source-defined | Import provenance and source mapping |
| `AttachmentPointId` | Stable UVW identity for one supported attachment socket | Yes | AttachmentBinding and runtime socket lookup |

Rules:

- A source joint name or source path is not automatically a stable AvatarJointId.
- A JointIndex is not a persistent ID and must never be serialized as a stable external identity.
- A PaletteIndex is local to exactly one SkinBinding and cannot be reused by another Mesh Part.
- Canonical BoneID is not a substitute for SL joint identity or deform-skeleton JointIndex.
- An SL attachment-point ID is not a joint ID. Attachment points may be associated with one or more joints and require their own stable mapping domain.
- Mapping between domains must be explicit, validated, and diagnosable.

## 3. Coordinate and transform contract

The UVW internal convention remains:

- Right-handed coordinate system.
- +Y is Up; +Z is Forward.
- Linear distance unit is meters.
- GLM column-major matrix storage.
- Transform composition is T * R * S.
- Quaternion representation and multiplication order follow the existing UVW math contract.
- Skeleton joints are stored parent-before-child.
- Linear Blend Skinning (LBS) is the baseline deformation method; DQS may be added as an explicitly versioned capability.

All source coordinate-system, unit, bind-shape, joint bind, and inverse-bind conversions occur in the importer/normalization boundary. Runtime structures contain normalized UVW-space values only. The importer must preserve source values/provenance when a conversion is lossy or ambiguous.

A SkinBinding must make the bind-space relationship unambiguous. The normalized deformation matrix for a palette entry must be derived from the agreed mesh bind transform, joint bind transform, and inverse-bind convention. Do not infer the convention from matrix names alone; record it in the importer contract and test it with known reference vertices.

## 4. Core object model

The conceptual relationship is:

```text
AvatarAsset (immutable, shared)
 ├── AvatarSkeleton
 │    ├── SL Legacy joints
 │    └── optional Bento extension joints
 ├── MeshPartAsset[0..N]
 │    ├── MeshData
 │    ├── SkinBinding (optional for rigid/unskinned parts)
 │    ├── MaterialSlot[]
 │    └── AttachmentBinding (optional)
 ├── MaterialAsset[]
 ├── JointOverrideSet[] (candidate data supplied by wearable items)
 └── AvatarAppearanceDefinition
      ├── wearable/part entries
      ├── visibility and alpha-mask rules
      └── ordered material/texture layer references

AvatarInstance (mutable, per world avatar)
 ├── shared AvatarAsset handle
 ├── one evaluated skeleton pose
 ├── equipped/visible appearance selection
 ├── resolved JointOverrideState
 └── resolved per-instance material/visibility state

AvatarFrameState (immutable snapshot)
 ├── one skeleton pose snapshot
 ├── resolved part transforms / visibility
 └── renderer-facing material and deformation references
```

One AvatarInstance has one AvatarSkeleton definition and one current pose. Every rigged Mesh Part consumes that same pose through its own SkinBinding. A part may use a subset of the skeleton. A rigid attachment uses a joint/socket transform and does not require a skin palette.

## 5. Object specifications

### 5.1 AvatarSkeleton

**Responsibility:** Define the shared joint topology and stable identity mapping for one SL-compatible avatar rig.

Conceptual fields:

| Field | Type | Required | Description |
|---|---|---:|---|
| `schemaVersion` | uint32 | Yes | Version of this internal schema |
| `skeletonId` | StableId | Yes | Stable identity of this skeleton definition |
| `profile` | enum | Yes | `SL_LEGACY` or `SL_LEGACY_WITH_BENTO` |
| `joints` | AvatarJointDefinition[] | Yes | Ordered joint list, parent before child |
| `sourceMappings` | SourceJointMapping[] | Yes | Source joint name/path/alias to AvatarJointId |
| `attachmentPoints` | AttachmentPointDefinition[] | Yes | Supported SL attachment sockets mapped to stable UVW AttachmentPointId values |
| `capabilities` | SkeletonCapabilities | Yes | Present joint groups/extensions and validation flags |
| `referencePoseId` | StableId | Yes | Identifies normalized reference/bind pose |
| `provenance` | SourceProvenance | Yes | Source profile/version and conversion notes |

Conceptual AvatarJointDefinition:

| Field | Type | Description |
|---|---|---|
| `id` | AvatarJointId | Stable UVW identity; never derived from array position |
| `canonicalName` | string | Normalized internal name |
| `sourceNames` | string[] | Accepted source aliases; not identity |
| `parentId` | AvatarJointId? | Stable parent identity; null only for root |
| `parentIndex` | JointIndex | Resolved dense index for this SkeletonDefinition instance |
| `localBindTransform` | Transform | Normalized local bind transform |
| `extensionGroup` | enum | Legacy, BentoBody, BentoFace, BentoWing, OtherApproved |
| `requiredness` | enum | RequiredBase, OptionalExtension |
| `sourcePath` | string? | Original source hierarchy path, for diagnostics |

Evidence note: the official Second Life Project Bento Skeleton Guide states that Bento added 106 new bones, documents the new joint groups (hands, face, spine, wings, hind limbs, tail and groin), and explicitly permits partial skeletons to omit unused/missing bones from rigged content. The published guide is the inventory source to reconcile with the viewer's authoritative skeleton definition before numeric UVW IDs are frozen. See [Project Bento Skeleton Guide](https://wiki.secondlife.com/wiki/Project_Bento_Skeleton_Guide).

Rules:

1. Legacy and Bento joint IDs must be defined from a verified joint inventory and frozen mapping table. This specification does not invent or assign the actual numeric IDs.
2. The complete verified joint inventory is a separate prerequisite for implementation.
3. Optional Bento joints may be absent. Missing optional joints produce capability diagnostics, not automatic whole-avatar rejection. This rule applies to the selected AvatarSkeleton profile and to per-part palettes separately; a Mesh Part's partial palette must never be used to infer or truncate the shared AvatarSkeleton.
4. Missing required base joints, duplicate stable IDs, invalid parent references, cycles, or parent-after-child ordering are validation errors.
5. Multiple source aliases may map to one AvatarJointId only when the mapping table explicitly permits it and reports ambiguity resolution.
6. Legacy and Bento hierarchy profiles must be versioned explicitly. The 2013 legacy snapshot and current Viewer XML have the same 26 base-joint names and identical `pos`, `pivot`, `rot` and `scale` fields for those joints, but the parent of `mTorso` changes from `mPelvis` to `mSpine2`, and the parent of `mChest` changes from `mTorso` to `mSpine4` after insertion of the four spine extension joints. When normalizing a Bento hierarchy to a Legacy profile, omitted intermediate-joint transforms must be composed into the retained descendant's local bind transform so that absolute bind transforms remain unchanged. Never implement this conversion by deleting joints while leaving child-local transforms untouched.
7. A partial SkinBinding palette is not a partial AvatarSkeleton. The former is expected per SL rigged part; the latter must follow a named, validated skeleton profile.
8. The SkeletonDefinition dense JointIndex is generated after stable IDs and hierarchy are validated. Its array order is an implementation detail; serialized assets refer to AvatarJointId.
AttachmentPointDefinition:

| Field | Type | Description |
|---|---|---|
| `id` | AttachmentPointId | Stable UVW identity, distinct from AvatarJointId |
| `sourceIds` | SourceAttachmentPointId[] | Source numeric IDs/names accepted by this mapping |
| `sourceNames` | string[] | Source attachment-point aliases |
| `anchorKind` | enum | SingleJoint, MultiJointRule, or FixedSkeletonTransform |
| `anchorJointIds` | AvatarJointId[] | One or more stable joints used by the anchor rule |
| `anchorRuleId` | StableId? | Versioned evaluator for a documented multi-joint anchor |
| `localTransform` | Transform | Normalized attachment socket transform |
| `availability` | enum | Base, BentoExtension, Optional |
| `provenance` | SourceProvenance | Source and mapping evidence |

Rules:
- An attachment point is a socket definition, not a bone. A rigid attachment references AttachmentPointId; it does not directly reinterpret the source attachment number as a joint index.
- If the official Viewer defines an attachment point through more than one joint or a special anchor rule, encode that exact rule and version it. Do not choose one joint heuristically.
- Unsupported attachment points remain diagnosable and are not silently remapped to a nearby joint.

### 5.2 MeshPartAsset

**Responsibility:** Represent one independently stored/rendered piece of an avatar, such as body, head, hair, clothing, footwear, or accessory.

Conceptual fields:

| Field | Type | Required | Description |
|---|---|---:|---|
| `meshPartId` | StableId | Yes | Stable identity within AvatarAsset |
| `name` | string | Yes | Human-readable diagnostic name |
| `role` | enum | Yes | Body, Head, Hair, Clothing, Footwear, Accessory, Other |
| `meshResource` | ResourceId | Yes | References immutable MeshData |
| `skinBindingId` | StableId? | Conditional | Required for a rigged mesh part |
| `materialSlots` | MaterialSlotBinding[] | Yes | Maps source/submesh slots to MaterialAsset |
| `attachmentBindingId` | StableId? | Conditional | Used for rigid/rigged attachment semantics |
| `visibilityGroup` | string? | No | Group used by appearance rules |
| `sourceProvenanceId` | StableId | Yes | Links to original source object/controller |
| `extensions` | versioned map | No | Namespaced optional data |

Rules:

- Geometry is stored in existing renderer-agnostic MeshData; MeshPartAsset is the semantic ownership and binding record.
- A Mesh Part has zero or one primary SkinBinding in the initial schema. If a source asset contains multiple controllers or incompatible binding domains for one geometry, importer must split the part or reject/report it; it must not merge incompatible controllers silently.
- Rigid attachments may omit SkinBinding and instead require AttachmentBinding.
- Material slot indices must resolve to valid MaterialAsset entries.
- Mesh Part identity is independent of its source filename and vector position.
- Parts can be hidden or replaced by appearance composition without deleting their immutable geometry.

### 5.3 SkinBinding

**Responsibility:** Bind one Mesh Part's vertex influences to the shared AvatarSkeleton while preserving the source-local palette and bind data.

Conceptual fields:

| Field | Type | Required | Description |
|---|---|---:|---|
| `skinBindingId` | StableId | Yes | Stable binding identity |
| `meshPartId` | StableId | Yes | Owning MeshPartAsset |
| `skeletonId` | StableId | Yes | Shared AvatarSkeleton reference |
| `palette` | SkinPaletteEntry[] | Yes | Ordered local palette for this Mesh Part |
| `vertexInfluences` | CSRInfluenceData | Yes | Per-vertex PaletteIndex + weight |
| `meshBindTransform` | Transform/Matrix | Yes | Normalized mesh bind transform, per agreed convention |
| `bindShapeTransform` | Transform/Matrix? | Conditional | Preserve when present and semantically applicable |
| `sourceControllerId` | string? | No | Source skin-controller identity |
| `deformationMethod` | enum | Yes | LBS initially |
| `validation` | SkinBindingDiagnostics | Yes | Weight, palette and bind consistency results |

SkinPaletteEntry:

| Field | Type | Description |
|---|---|---|
| `paletteIndex` | PaletteIndex | Dense local index; equals its position in this palette |
| `sourceJoint` | SourceJointId | Original source joint reference |
| `avatarJointId` | AvatarJointId | Stable shared-skeleton target |
| `resolvedJointIndex` | JointIndex | Runtime-resolved dense index; rebuilt, not a persistent identity |
| `inverseBindMatrix` | Mat4 | Normalized inverse bind matrix for this palette entry |
| `alternateInverseBindMatrix` | Mat4? | Optional source alternate IBM associated with a joint-position override; preserve translation semantics separately |
| `sourceInverseBind` | SourceMatrixRecord | Optional original matrix and source convention for audit/debug |

Vertex influence records reference PaletteIndex, never a global JointIndex in the serialized Mesh Part data.

Rules:

1. Palette order is preserved exactly as required to interpret source vertex joint indices. Do not sort the palette after reading weights.
2. PaletteIndex is local to one SkinBinding. PaletteIndex 4 in one part has no relationship to PaletteIndex 4 in another part.
3. Each palette entry must resolve to exactly one AvatarJointId in the referenced AvatarSkeleton.
4. Missing required joint mapping is an import error. Missing optional Bento mapping is an explicit unsupported-feature diagnostic; the importer may only drop/rewrite it under a documented policy and must report the loss.
5. Vertex weights must be finite and non-negative. Each vertex must meet the configured influence-count and normalization policy. The policy must not silently truncate influences.
6. The importer must preserve source influence ordering where required for reproducibility, while runtime may create a derived optimized representation.
7. Bind-pose validation must compare the imported deformation result against known source/reference vertices. Matrix identity checks alone are insufficient.
8. Existing SkinningData currently stores global deform-skeleton JointIndex influences. It can remain a derived runtime-friendly representation, but it cannot be the only persisted representation if source-local palettes and per-controller bind data are to be preserved.
9. Preserve SL-specific upload/runtime constraints separately from the general UVW representation. The published SL Mesh Asset Format documents up to four influences per vertex, joint indices 0–31, a skin joint-name list, one bind-shape matrix per skin, inverse-bind matrices per influenced joint, optional alternate inverse-bind matrices for joint offsets, and an optional pelvis offset. These are constraints of the documented SL mesh asset encoding; do not assume that every raw DAE exporter has already encoded its data within those limits. Validate at the appropriate boundary and report incompatible data explicitly. See [SL Mesh Asset Format](https://wiki.secondlife.com/wiki/Mesh/Mesh_Asset_Format).

### 5.4 JointOverrideSet

**Responsibility:** Preserve joint-position override candidates supplied by a wearable/attachment and provide deterministic resolution for an AvatarInstance.

Conceptual fields:

| Field | Type | Required | Description |
|---|---|---:|---|
| `overrideSetId` | StableId | Yes | Stable candidate-set identity |
| `providerItemId` | StableId | Yes | Wearable/attachment supplying the candidates |
| `providerPartId` | StableId? | No | Mesh Part provenance |
| `candidates` | JointOverrideCandidate[] | Yes | Candidate joint overrides |
| `sourcePriority` | int32? | No | Only if a verified source rule supplies one |
| `pelvisOffset` | Vec3? | Optional skin-level pelvis correction, preserved as a separate candidate |
| `sourceProvenance` | SourceProvenance | Yes | Original metadata and conversion diagnostics |

JointOverrideCandidate:

| Field | Type | Description |
|---|---|---|
| `targetJointId` | AvatarJointId | Joint to override |
| `positionOffset` | Vec3 | Normalized local joint-position offset |
| `space` | enum | Local joint space or explicitly defined source space |
| `alternateInverseBindMatrix` | Mat4? | Optional source alt-IBM, when that is the encoded override representation |
| `sourceValue` | SourceVectorRecord | Original source value/convention for diagnostics |

Resolution output (runtime state, not immutable source asset):

| Field | Type | Description |
|---|---|---|
| `targetJointId` | AvatarJointId | Resolved target |
| `winningProviderItemId` | StableId | Deterministic winning provider |
| `resolvedOffset` | Vec3 | Applied offset |
| `losingCandidates` | CandidateDiagnostic[] | Conflicts and reasons |
| `resolutionPolicyVersion` | uint32 | Reproducibility/version marker |

**Proposed UVW deterministic policy (requires architecture approval):**

1. Validate every candidate against the AvatarSkeleton; invalid or unsupported targets are rejected with diagnostics.
2. Apply only candidates from currently equipped and enabled appearance items.
3. If official SL reference behavior and a licensed fixture establish a source-defined precedence, implement that precedence as a named policy version.
4. Until source precedence is verified, do not claim Viewer-equivalent conflict behavior. For deterministic UVW preview/testing only, use an explicit user-selected provider when present; otherwise choose the candidate by a stable tuple `(approvedPriority descending, providerItemId ascending)`. If approvedPriority is absent, treat all candidates as equal priority.
5. Never use file parse order, vector insertion order, network arrival order, or thread scheduling as a tie-break.
6. Record all losing candidates. A conflict must not be silently discarded.
7. The resolution result must be identical for the same equipped item set and policy version regardless of load order.

This is a UVW determinism proposal, not a statement that it reproduces Second Life Viewer precedence. Exact SL parity remains an evidence-gated decision.

### 5.5 AttachmentBinding

**Responsibility:** Attach a rigid object to a named attachment point/socket or identify a rigged Mesh Part as part of the same avatar composition. Attachment-point identity is separate from skeleton joint identity.

The official Bento guide documents new SL attachment points numbered 41–55: Left/Right Ring Finger, Tail Base/Tip, Left/Right Wing, Jaw, Alt Left/Right Ear, Alt Left/Right Eye, Tongue, Groin, and Left/Right Hind Foot. These source numeric IDs must be preserved as SourceAttachmentPointId and mapped to stable UVW AttachmentPointId values. For the pinned Viewer compatibility profile, use the actual per-point `joint`, local `position`, and `rotation` records in `indra/newview/character/avatar_lad.xml`; that file resolves each of 41–55 to one joint (including separate left/right ring-finger and ear sockets). The guide's descriptive paired-joint wording must not override this Viewer mapping. A future source profile may model a multi-joint anchor only when its authoritative runtime configuration explicitly defines one. See [Project Bento Skeleton Guide](https://wiki.secondlife.com/wiki/Project_Bento_Skeleton_Guide) and [pinned Viewer avatar_lad.xml](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_lad.xml).

Conceptual fields:

| Field | Type | Required | Description |
|---|---|---:|---|
| `attachmentBindingId` | StableId | Yes | Stable binding identity |
| `meshPartId` | StableId | Yes | Attached part |
| `kind` | enum | Yes | Rigid or Rigged |
| `targetAttachmentPointId` | AttachmentPointId? | Rigid SL socket binding | Stable UVW attachment-point identity |
| `directJointId` | AvatarJointId? | Optional non-SL/internal direct joint socket | Stable joint identity; not a substitute for an SL attachment point |
| `localOffset` | Transform | Yes | Normalized attachment-local transform |
| `skinBindingId` | StableId? | Rigged only | Rigged part binding to shared skeleton |
| `visibilityCondition` | ConditionId? | No | Appearance visibility condition |
| `sourceAttachmentName` | string? | No | Original attachment-point name |
| `provenance` | SourceProvenance | Yes | Source metadata |

Rules:

- Rigid attachment transform is computed from the resolved attachment-point definition and current shared skeleton pose, plus its local offset. For the pinned Bento profile, the attachment-point registry resolves to the single Viewer-declared joint plus its source local transform; a multi-joint anchor rule is allowed only for another explicitly verified source profile.
- A rigged attachment is a MeshPartAsset with a SkinBinding to the same AvatarSkeleton; it is not an independent AvatarInstance or independent skeleton.
- A binding cannot be both rigid and rigged.
- Missing required target joints/points fail validation; optional attachment points can be unavailable with a capability diagnostic.
- Attachment point names and source numeric IDs are aliases/provenance resolved through a frozen mapping table, not persistent UVW identity keys.

### 5.6 AvatarAppearanceComposition

**Responsibility:** Describe which Mesh Parts are equipped/visible, their ordering, material/texture overrides, alpha/visibility behavior, and related override providers.

Separate the immutable definition from the per-instance selection:

**AvatarAppearanceDefinition** (inside AvatarAsset):

| Field | Type | Required | Description |
|---|---|---:|---|
| `compositionId` | StableId | Yes | Definition identity |
| `items` | AppearanceItemDefinition[] | Yes | Available default/wearable items |
| `layerRules` | AppearanceLayerRule[] | Yes | Explicit composition order |
| `maskRules` | AlphaMaskRule[] | Yes | Mask-to-part visibility behavior |
| `materialBindings` | MaterialLayerBinding[] | Yes | Per-part slot and texture/material assignments |
| `overrideSetRefs` | StableId[] | Yes | Candidate JointOverrideSet references |

**AppearanceItemDefinition**:

| Field | Type | Description |
|---|---|---|
| `itemId` | StableId | Stable wearable/item identity |
| `slot` | enum | Body, Head, Hair, Clothing, Footwear, Accessory, Other |
| `meshPartIds` | StableId[] | Mesh Parts contributed by this item |
| `defaultEnabled` | bool | Default selection |
| `layerOrder` | int32 | Explicit, versioned ordering key |
| `overrideSetIds` | StableId[] | Joint override candidates supplied |
| `tags` | string[] | Semantic labels for visibility rules |

**AlphaMaskRule**:

| Field | Type | Description |
|---|---|---|
| `ruleId` | StableId | Rule identity |
| `sourceItemId` | StableId | Item providing the mask |
| `maskResourceId` | ResourceId | Texture/mask resource |
| `targetMeshPartId` | StableId | Part affected |
| `targetRegion` | string | Explicit face group/submesh/region identity |
| `operation` | enum | Mask, reveal, hide, or other approved operation |
| `threshold` | float | Explicit alpha threshold where applicable |

Alpha mask texture semantics and geometric hidden-face groups are distinct mechanisms. The implementation must not treat one as a substitute for the other. If the source data cannot be mapped to a known target region, emit a diagnostic rather than hiding an arbitrary mesh range.

**MaterialLayerBinding**:

| Field | Type | Description |
|---|---|---|
| `itemId` | StableId | Contributing wearable/item |
| `meshPartId` | StableId | Target part |
| `materialSlot` | uint32 | Target slot |
| `materialId` | StableId | Base material |
| `textureLayerRefs` | ResourceId[] | Ordered texture/layer inputs |
| `layerOrder` | int32 | Stable ordering key |
| `blendMode` | enum | Only explicitly supported modes |

**AvatarAppearanceSelection** (mutable AvatarInstance state):

- Equipped/enabled item IDs.
- Per-instance visibility toggles.
- User-selected override provider where supported.
- Resolved material/texture layer list.
- Resolved alpha/hidden-region state.
- Resolution diagnostics.

Rules:

1. Composition ordering is explicit and stable; do not rely on file or load order.
2. Material slots always resolve to a valid material or a documented fallback.
3. Alpha mask texture operations and hidden-face geometry operations are separately represented.
4. The same selection must produce the same composed state regardless of asset load order.
5. Appearance selection never mutates immutable MeshData, MaterialData, AvatarSkeleton, or SkinBinding resources.
6. UVW does not claim full SL wearable or applier parity without reference fixtures and a declared supported subset.

## 6. Validation contract

Validation runs in layers and returns structured diagnostics with stable codes, severity, source location, and affected object IDs.

### 6.1 Skeleton validation

- Unique AvatarJointId values.
- Parent IDs resolve; no cycles.
- Parent-before-child resolved JointIndex ordering.
- Required Legacy joints present according to the approved profile.
- Optional Bento joints may be absent and are reflected in capabilities.
- Source aliases are unambiguous or resolved by an explicit rule.
- Bind transforms are finite and normalized.
- Legacy-to-Bento and Bento-to-Legacy profile conversion preserves the absolute bind transforms of all retained base joints, including the inserted-spine chain collapse for `mTorso` and `mChest`.

### 6.2 Mesh Part and SkinBinding validation

- Mesh resource exists and has valid vertex/index ranges.
- Mesh Part references valid material slots and optional attachment binding.
- SkinBinding references the same AvatarSkeleton as its owning AvatarAsset.
- PaletteIndex values are contiguous and in range.
- Every palette entry resolves to a valid AvatarJointId and runtime JointIndex.
- CSR offsets have vertexCount + 1 elements, are monotonic, and end at influenceCount.
- All weights are finite and non-negative; zero-sum vertices are rejected or handled only by an explicit fallback policy.
- Weight normalization/tolerance is explicit and recorded.
- Inverse-bind and bind transforms are finite and convention-consistent.
- The SL-target compatibility validator checks the documented SL mesh asset constraints (maximum four encoded influences per vertex and joint indices 0–31) when validating compatibility with that encoded asset format; the internal UVW data model may retain a richer influence representation before an explicit target conversion step.
- Reference-pose deformation error is measured on known test vertices.

### 6.3 Attachment and override validation

- Rigid SL attachments resolve a valid AttachmentPointId and its verified anchor rule; direct joint sockets are a distinct internal binding type.
- Rigged attachments resolve a valid SkinBinding on the shared skeleton.
- Override candidates target valid joints and use supported coordinate spaces.
- Conflicting candidates are all reported.
- Resolution is deterministic for a fixed equipped-item set and policy version.
- Load-order permutation tests produce identical results.

### 6.4 Appearance validation

- All item/part/material/resource references resolve.
- Layer ordering is stable and has deterministic tie handling.
- Alpha mask target region exists.
- Mask and hidden-face rules are independently testable.
- Unsupported texture channels/blend modes are reported, not silently ignored.

## 7. Mapping to the current UVW codebase

The current source already provides a useful foundation:

| Current type | Current responsibility | Required evolution |
|---|---|---|
| `uvw::asset::AvatarAsset` | Shared skeleton, bind pose, meshes, materials, skinning, morphs, expressions, appearance | Add/own AvatarSkeleton identity profile, MeshPartAsset records, SkinBinding records, attachment and override candidate sets, appearance definition |
| `uvw::avatar::SkeletonDefinition` | Ordered joint array with name, parent index, local bind transform | Preserve existing evaluation model; add stable AvatarJointId mapping/profile metadata without treating JointIndex as stable identity |
| `uvw::asset::MeshData` | Geometry, UV0/UV1, submeshes/material indices | Retain as geometry payload referenced by MeshPartAsset |
| `uvw::asset::SkinningData` | CSR influences currently referencing global JointIndex | Add source-preserving local palette binding; keep any global-index form as a derived runtime representation |
| `uvw::asset::MaterialData` | PBR factors, texture references, alpha mode | Retain base material; add explicit source texture-channel/layer mapping only where required by validated SL fixtures |
| `uvw::asset::AppearanceData` | Entries, material overrides, hidden face groups, clothing fit | Evolve into explicit item composition, attachment, alpha-mask and deterministic layer semantics; do not overload clothing-fit with SL semantics |
| `uvw::runtime::avatar::AvatarInstance` | Mutable pose, morph and appearance state over shared asset | Add equipped-item selection and resolved override/composition state; keep the shared skeleton pose singular |
| `IAvatarImporter` | Import boundary abstraction | Add real SL COLLADA importer only in the approved Phase 1.5 scope |

This is a proposed mapping, not a statement that these changes are already present. Do not create empty placeholder classes during Phase 1 to make the design appear implemented.

## 8. Import pipeline contract (Phase 1.5)

The real SL COLLADA importer should follow this conceptual pipeline:

1. Read DAE document and preserve source object/controller identifiers.
2. Parse source coordinate system, unit scale, node hierarchy, geometry, materials, skin controllers, joint names, vertex weights, bind matrices, attachment metadata, and supported appearance metadata.
3. Validate source-local references before normalization.
4. Resolve source joints to the frozen SL Legacy/Bento mapping table.
5. Normalize coordinate axes, units, transform conventions, bind matrices and geometry into UVW conventions.
6. Build one AvatarSkeleton and N MeshPartAsset records.
7. Build one SkinBinding per rigged Mesh Part, preserving its source-local palette and per-palette inverse-bind matrix.
8. Build MaterialAsset, AttachmentBinding, JointOverrideSet and AvatarAppearanceDefinition records where the source subset supports them.
9. Run layered validation and emit structured diagnostics, including unsupported source features and conversion loss.
10. Produce immutable AvatarAsset only when all required invariants pass.

Importer failure policy:

- Never silently drop skin weights, joints, bind matrices, material slots, attachment semantics or joint overrides.
- If an unsupported feature is optional, import may continue only when the loss is explicitly represented in diagnostics and the selected compatibility tier allows it.
- If a required feature is ambiguous or cannot be represented without changing deformation semantics, fail the import.
- Keep parser-specific and COLLADA-specific types outside Avatar Core, Avatar Runtime and renderer-facing interfaces.

## 9. Versioning and serialization

- Every persisted schema root carries `schemaVersion`.
- Stable IDs are serialized; JointIndex and PaletteIndex are derived dense indices and are rebuilt on load.
- Unknown namespaced extension fields may be retained opaquely only when their owner and version are known; unknown fields must not affect core evaluation.
- A schema migration must preserve source provenance and emit diagnostics for dropped/rewritten fields.
- Changes to palette semantics, bind-matrix convention, override resolution, or appearance layer ordering require a schema/policy version change.
- Deterministic composition and override outputs must be reproducible from the asset data, selection state, and policy version.

## 10. Texture and resource policy

- UVW-owned or UVW-baked texture outputs should default to a maximum dimension of 2048 × 2048 unless a documented quality/performance exception is approved.
- Imported source textures are not silently rescaled during parsing. Any resampling is an explicit asset-processing step with source and output provenance.
- Texture channel, color-space, alpha interpretation, and UV set are explicit metadata. A texture reference alone is insufficient to infer SL applier semantics.
- Resources are immutable and referenced by ResourceId; no renderer/GPU object is stored in AvatarAsset.

## 11. Test fixture and acceptance plan

### Phase 1 (current boundary)

- Keep synthetic/mock fixtures for core skeleton, shared pose and data-model invariants.
- Mock fixtures must exercise more than one Mesh Part and distinct local palettes.
- No claim of real SL DAE compatibility.
- No full SL appearance or Viewer parity gate.

### Phase 1.5 (real importer)

Build a licensed or redistributable fixture set with provenance and expected results:

1. Legacy skeleton rigged mesh part.
2. Bento extension rigged mesh part.
3. Multi-part body/head/clothing composition sharing one skeleton.
4. Part with a partial local joint palette.
5. Rigid attachment and rigged attachment.
6. Alpha mask and hidden-region behavior.
7. Joint Position Override candidate and a conflicting multi-item case.
8. Multiple material slots and texture channels.
9. Invalid/missing joint, malformed weight, invalid matrix, missing material and unsupported feature cases.

### Required assertions

- Legacy and Bento skeleton profiles preserve equivalent absolute bind transforms for the 26 base joints; specifically verify `mTorso` and `mChest` when the four inserted spine joints are collapsed or expanded.
- Shared pose deforms all rigged Mesh Parts consistently.
- Each part's PaletteIndex resolves to the intended shared AvatarJointId.
- Bind-pose output matches fixture reference vertices within a documented tolerance.
- Missing optional Bento joints degrade with diagnostics; missing required base joints fail.
- Rigid attachment transforms follow the shared pose.
- Joint override resolution is invariant under permutations of item load order.
- Alpha mask and hidden-face behavior are separately verified.
- Material/texture composition order is deterministic.
- Importer diagnostics identify source object/controller and exact unsupported feature.
- Headless Core/Runtime remain free of Qt, QObject, Viewer and graphics API dependencies.

Compatibility tier is reported independently:
- Tier 1: single real rigged mesh part.
- Tier 2: real multi-part composition and attachments/alpha behavior.
- Tier 3: Bento, partial palettes and joint override conflicts.
- Tier 4: only the explicitly selected appearance fidelity subset.

## 12. Source-backed SL facts and implementation consequences

The following are source-derived constraints, not generic model assumptions:

1. The SL rigged-mesh upload guide describes COLLADA (.dae) input, the Skin Weights and Joint Positions upload options, and warns that joint positions can override avatar skeleton positions. See [Uploading and wearing a rigged mesh](https://wiki.secondlife.com/wiki/Mesh/Uploading_and_wearing_a_rigged_mesh).
2. The Project Bento Skeleton Guide states that 106 new bones were added and that unused/missing bones may be omitted from rigged-content skinning data. It documents the Bento joint groups and attachment points 41–55. See [Project Bento Skeleton Guide](https://wiki.secondlife.com/wiki/Project_Bento_Skeleton_Guide).
3. The pinned official Viewer file `indra/newview/character/avatar_skeleton.xml` at commit `477f45be8c7d9ed129074ebdc330647bd2e613f6` declares 133 bone nodes: 26 `support="base"` and 107 `support="extended"`, plus 26 separate collision volumes. These are source attributes, not a proven one-to-one Legacy/Bento classification. The Project Bento guide says 106 new bones, so the 107 `extended` entries require historical reconciliation before freezing that split. A full extracted name/parent/alias/pivot inventory is recorded in [`SL_AVATAR_SKELETON_SOURCE_INVENTORY.md`](SL_AVATAR_SKELETON_SOURCE_INVENTORY.md).
4. The 2013 Viewer skeleton snapshot at commit `83c62e7094df5ae355efc11b26ac6aa0b0c60da0` contains 26 `<bone>` elements; their names match the current pinned file's 26 `support="base"` names exactly. This is a strong historical Legacy base-name candidate, but hierarchy, bind transforms, aliases and requiredness still need verification. The extracted comparison is recorded in [`SL_AVATAR_SKELETON_SOURCE_INVENTORY.md`](SL_AVATAR_SKELETON_SOURCE_INVENTORY.md).
5. The pinned Viewer `indra/newview/character/avatar_lad.xml` at commit `477f45be8c7d9ed129074ebdc330647bd2e613f6` defines the actual Bento attachment-point IDs 41–55, each with one resolved joint, local position, rotation, and first-person visibility flag. This is more precise for Viewer socket mapping than the Bento guide's descriptive paired-joint prose; the exact mapping and 2016-to-current skeleton-name/parent changes are extracted in [`SL_AVATAR_SKELETON_SOURCE_INVENTORY.md`](SL_AVATAR_SKELETON_SOURCE_INVENTORY.md).
6. The published SL Mesh Asset Format describes a skin block with a joint-name list, bind-shape matrix, inverse-bind matrices, optional alternate inverse-bind matrices for joint offsets, and optional pelvis offset. It also documents up to four influences per vertex and joint indices no greater than 31 in that encoded mesh asset format. See [Mesh Asset Format](https://wiki.secondlife.com/wiki/Mesh/Mesh_Asset_Format).

Consequences: (a) partial palettes are a normal supported SL case, not an error; (b) attachment-point identity must be modelled separately from joint identity; (c) alternate inverse-bind and pelvis-offset data must not be discarded; (d) generic UVW influence capacity and SL encoded-output limits must be validated as separate layers; and (e) raw DAE input and simulator-produced SL mesh asset encoding must not be conflated. The published Mesh Asset Format page may not fully reflect every later Bento extension; reconcile it with the Bento guide and authoritative viewer implementation before treating its joint list as exhaustive.

## 13. Decisions required before implementation

The following items remain open and must be approved/frozen before implementation begins:

1. **Verified SL joint inventory:** use the pinned source inventory as the extraction baseline, but reconcile `support="extended"` against pre-Bento history and viewer semantics before classifying joints as Legacy/Bento or assigning stable UVW AvatarJointId values.
2. **Stable ID allocation:** numeric/string representation, reserved ranges, migration rules and no-reuse policy.
3. **Bind-matrix convention:** exact source-to-UVW equations, bind-shape handling, mesh-space convention and reference fixture proving correctness.
4. **SL joint override parity:** verified source precedence and behavior. Until verified, the deterministic UVW preview policy in §5.4 must not be marketed as Viewer-equivalent.
5. **Attachment-point inventory:** exact supported rigid attachment names/IDs and mapping to AttachmentPointId, distinct from AvatarJointId.
6. **Appearance subset:** exact supported alpha mask channels, texture channels, layer operations, material semantics and unsupported-feature behavior.
7. **Mesh Part splitting rule:** how to handle one source geometry with multiple controllers or incompatible skin bindings.
8. **Fixture licensing:** redistributable test asset list and provenance.
9. **Schema ownership:** confirm whether MeshPartAsset and SkinBinding are first-class fields inside AvatarAsset or referenced sub-assets, consistent with the immutable asset/resource lifecycle.
10. **CanonicalRigBinding relationship:** confirm it remains an optional semantic/animation mapping layer and does not become the identity source for SL deformation joints.
11. **SL input artifact scope:** decide whether the supported user workflow is creator-supplied COLLADA (.dae) only, or also import of simulator-produced SL Mesh Asset binary blocks. The second option requires a distinct decoder and explicit access/licensing/provenance review; it is not provided by a DAE importer and does not automatically imply implementing SL Inventory or Viewer login protocols.

## 14. Explicit implementation boundary

This document does not authorize implementation of the real SL DAE importer before the existing Phase 1 acceptance gate is approved. It does not authorize renumbering current BoneID/JointId values, changing the existing canonical bone table, adding new runtime dependencies, or claiming SL compatibility tiers as passed.

The immediate next engineering task after architecture approval is to freeze the verified SL Legacy/Bento joint and attachment-point inventory, then conduct a small schema/validator design review against the current `AvatarAsset`, `SkeletonDefinition`, `SkinningData`, `AppearanceData`, and `AvatarInstance` types. Implementation should then proceed in the phase order approved by the master technical specification.
