# Canonical Rig Decision Record

- Status: **PROPOSED — NOT YET APPROVED**
- Date: 2026-12-07
- Scope: Canonical Humanoid Rig count, tier semantics, facial extensions, stable BoneID policy
- Supersedes: Nothing. This record is a decision proposal and does not silently amend existing normative specifications or generated registry data.

## 1. Executive decision proposal

Do **not** freeze the current implementation as a 65-bone Core Rig.

Retain the repository's existing three-tier model as the implementation baseline:

1. **Core Rig**: 22 registered semantic body bones (15 required, 7 optional).
2. **Extended Rig**: optional detailed bones, currently 42 registered entries:
   - 30 finger bones;
   - 4 facial auxiliary bones (LeftEye, RightEye, Jaw, Tongue);
   - 8 twist bones.
3. **Custom Rig**: user/content-specific bones in the existing custom ID namespace.

This is a proposal to clarify the meaning of the existing implementation, **not** a claim that it satisfies the uploaded platform development document's 65-core-bone requirement. That requirement remains an unresolved specification conflict and must be formally amended or implemented from a complete, reviewed 65-bone list before Architecture Gate approval.

## 2. Evidence and conflict

### 2.1 Uploaded platform development document

The uploaded document states:

- §11.2 / paragraph 1011: the Universal Rig Subsystem maintains a standard Canonical Humanoid Rig containing **65 core joints** and maps Second Life Bento, VRM 1.0 Humanoid and glTF 2.0 skeletons.
- §11.2 / paragraph 1149: **65 core trunk bones**, aligned with VRM 1.0 Humanoid and HiFi core chains, explicitly including Hips, Spine, Chest, UpperChest, Neck, Head, shoulders, upper/lower arms, hands, complete five-finger joints and both legs.
- §11.2 / paragraph 1150: **32+ facial micro-expression extension bones**, including eyes, jaw, upper/lower tongue, upper/lower lip, cheek and eyebrow subdivisions.
- §18 / paragraph 762: Stage 1 freezes the topology of **65 trunk bones**, the ARKit 52 expression list and 110+ Morph slider contract.

The document does not provide a complete 65-entry name/ID/parent table in those passages. Therefore, the exact membership and topology of the 65-bone set cannot be independently reconstructed from the stated count alone.

### 2.2 Current repository registry on main

Source of truth: `source/avatar_core/schema/canonical_bones.json`.

The file currently contains 64 registered entries:

| Tier / category | Count | Current IDs / notes |
|---|---:|---|
| Core | 22 | IDs 1–25 with reserved gaps; 15 required + 7 optional |
| Finger Extended | 30 | IDs 256–285 |
| Facial auxiliary Extended | 4 | IDs 512–515: LeftEye, RightEye, Jaw, Tongue |
| Twist Extended | 8 | IDs 576–583 |
| **Total** | **64** | Current registry entries, not a platform-wide maximum |

The generated table is `source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp`, generated from the JSON registry.

### 2.3 Existing Canonical Rig document

`docs/CANONICAL_RIG_AND_UVWA_SPEC.md` defines:
- 22 Core bones (15 required + 7 optional);
- 30 finger bones in Extended;
- four facial auxiliary bones;
- additional Extended/custom extension space.

It explicitly says Extended bones may be absent without preventing normal loading, while `hasCoreComplete` is the load-blocking capability based on the 15 required Core bones.

### 2.4 Validation document count discrepancy

`docs/AVATAR_VALIDATION_SPEC.md` describes 22 Core + 30 finger + 4 facial bones (56), omitting the eight Twist entries that are present in the JSON registry and generated C++ table.

The validator documentation must distinguish:
- the total registered standard-bone count (currently 64);
- the Core tier count (22);
- the required Core count (15);
- category-specific Extended counts.

It must not hardcode a stale total independently of the JSON registry.

## 3. Proposed normative vocabulary

To prevent future count ambiguity, use these terms consistently:

- **Core Rig (22)**: minimum stable semantic body-bone vocabulary currently registered by UVW. Fifteen are required for the current loading gate; seven are optional.
- **Extended Rig**: optional standard bones that enrich hand articulation, facial auxiliary motion, twist distribution and future non-human/secondary-motion capabilities. Missing Extended bones must not invalidate a Core-compatible asset.
- **Custom Rig**: asset- or creator-defined bones, with stable custom IDs and explicit parent/role metadata.
- **Canonical Humanoid Rig**: the complete logical rig contract consisting of Core + supported Extended + Custom entries. Do not use this phrase as a synonym for the 22-bone Core tier.
- **Source Skeleton / Actual Deform Skeleton / Canonical Semantic Rig** remain distinct concepts as defined in the existing Canonical Rig specification.

The number 65 must only be used with an explicitly named set and a published list. “65 Core”, “65 trunk bones” and “65 total standard bones” are not interchangeable.

## 4. Facial bones and ARKit 52 are separate contracts

The platform development document's 32+ facial extension bones describe a skeletal capability. ARKit 52 describes a blendshape/expression parameter set. They are not interchangeable and must not be added together as if they were one bone count.

Current registry facial auxiliary entries are only:
- LeftEye;
- RightEye;
- Jaw;
- Tongue.

The proposed next step is a separate facial-rig specification that classifies each requested facial feature as:
1. skeletal joint (requires a stable BoneID and parent);
2. morph/blendshape channel (does not receive a BoneID);
3. runtime procedural/control parameter (does not receive a BoneID).

Do not allocate 28+ additional facial BoneIDs until a real asset and deformation/animation use case demonstrates that each item needs a joint.

## 5. Stable ID and compatibility rules

Retain the existing compatibility commitments:

- Never renumber or reuse a published BoneID.
- Never derive BoneID from array position or source joint index.
- New standard bones receive new IDs in the appropriate reserved range; the registry and generator remain the single source of truth.
- Missing optional Core/Extended bones must be handled by explicit semantic fallbacks and capability flags, not by silently rewriting the source deform skeleton.
- Semantic mapping, animation retarget mapping and deformation mapping remain separate contracts.
- A source asset's extra joints must be preserved in the Actual Deform Skeleton even when they do not map to a standard semantic BoneID.

## 6. Required changes before this proposal can be approved

1. Product/architecture owner reviews whether the platform development document's 65-core requirement is to be:
   - formally revised to the tiered 22-Core + Extended model; or
   - retained, in which case a complete 65-entry normative table (stable IDs, names, parents, requiredness, symmetry, semantic role) must be supplied and reconciled with existing IDs.
2. Update `docs/UNIVERSAL_AVATAR_SPEC.md` and `docs/CANONICAL_RIG_AND_UVWA_SPEC.md` so terminology and counts agree.
3. Update `docs/AVATAR_VALIDATION_SPEC.md` to report counts from the JSON registry and cover all Extended categories, including Twist.
4. Add automated checks that:
   - count entries by tier and category from `canonical_bones.json`;
   - verify unique IDs and names;
   - verify parent references and symmetry-pair references;
   - verify generated C++ output matches the JSON source;
   - assert the required Core set separately from optional Core and Extended sets.
5. Define facial skeletal joints separately from ARKit 52 blendshape channels and the 110+ body/face Morph slider contract.
6. Validate the selected rig against real Male and Female assets, including bind pose, inverse bind matrices, skin weights, finger articulation, retargeting and missing-bone fallback.

## 7. Acceptance gate

This proposal is **not approved** until the 65-bone conflict is explicitly resolved by the architecture owner and the source specifications, registry and tests agree.

Approval requires:
- one normative, versioned registry;
- a complete named membership list for every frozen count;
- no duplicate or reused BoneIDs;
- reproducible generated-table validation;
- tests for required/optional Core and missing Extended capability behavior;
- evidence from at least one real Male and one real Female avatar asset.

Until then, the implementation may continue using the existing 22-Core tier as a development baseline, but it must not be represented as having met the document's 65-core-bone Architecture Gate.

## 8. Files reviewed

- Uploaded: `基于 Overte 内核重构的全球虚拟世界平台技术开发文档.docx`, paragraphs 1011, 1149–1150, 762.
- `source/avatar_core/schema/canonical_bones.json`
- `source/avatar_core/include/uvw/avatar/CanonicalBoneRegistry.hpp`
- `source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp`
- `docs/CANONICAL_RIG_AND_UVWA_SPEC.md`
- `docs/UNIVERSAL_AVATAR_SPEC.md`
- `docs/AVATAR_VALIDATION_SPEC.md`

