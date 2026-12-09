# SL Skeleton Profile Mapping Design

**Status:** Architecture proposal; not approved for stable-ID allocation or implementation.  
**Repository:** `danggiatri6-spec/uvw`  
**Branch:** `docs/sl-mesh-avatar-internal-asset-spec`  
**Source baseline:** Second Life Viewer skeleton and attachment definitions pinned at `477f45be8c7d9ed129074ebdc330647bd2e613f6`; historical Legacy candidate at `83c62e7094df5ae355efc11b26ac6aa0b0c60da0`.

## 1. Purpose and boundary

This document defines the proposed mapping and conversion rules between the SL source skeleton and UVW's shared `AvatarSkeleton` profiles. It is a design artifact only.

It does not:
- allocate or approve numeric/string `AvatarJointId` or `AttachmentPointId` values;
- declare every current Viewer `support="extended"` joint to be a Bento addition;
- claim full Second Life Viewer parity;
- authorize a real DAE importer or simulator-produced Mesh Asset decoder;
- change existing UVW Canonical BoneID values or runtime behavior.

The immediate product target remains SL Mesh Avatar compatibility, not equal-priority support for unrelated avatar ecosystems.

## 2. Identity and indexing model

The following domains remain separate:

| Domain | Meaning | Persistence |
|---|---|---|
| `SourceJointName` / source alias | Name found in DAE, Viewer XML or source mesh palette | Preserve as provenance |
| `AvatarJointId` | Stable UVW identity for one supported SL-compatible joint | Serialized |
| `JointIndex` | Dense index in one validated runtime `SkeletonDefinition` | Derived; never serialized as identity |
| `PaletteIndex` | Index into one Mesh Part's source-local skin palette | Per SkinBinding; never global |
| `SourceAttachmentPointId` | SL numeric attachment ID/name | Preserve as provenance |
| `AttachmentPointId` | Stable UVW socket identity | Serialized |

A source name or alias is resolved through a versioned mapping table to one `AvatarJointId`. A per-part palette entry then resolves that stable identity to the current runtime `JointIndex`. A rigid attachment resolves its source socket to `AttachmentPointId`, then uses the socket's verified anchor rule. It must not reinterpret an attachment ID as a joint index.

## 3. Legacy base-joint candidate set

The 2013 pinned historical Viewer snapshot contains 26 bone elements. Their names match the current pinned Viewer XML's 26 `support="base"` names exactly. This is the candidate Legacy base-name set, not yet an approved stable-ID registry.

| Candidate source joint | 2013 Legacy parent | Current Viewer parent | Known source aliases |
|---|---|---|---|
| `mPelvis` | (root) | (root) | `hip`, `avatar_mPelvis` |
| `mTorso` | `mPelvis` | `mSpine2` | `abdomen`, `avatar_mTorso` |
| `mChest` | `mTorso` | `mSpine4` | `chest`, `avatar_mChest` |
| `mNeck` | `mChest` | `mChest` | `neck`, `avatar_mNeck` |
| `mHead` | `mNeck` | `mNeck` | `head`, `avatar_mHead` |
| `mSkull` | `mHead` | `mHead` | `figureHair`, `avatar_mSkull` |
| `mEyeRight` | `mHead` | `mHead` | `avatar_mEyeRight` |
| `mEyeLeft` | `mHead` | `mHead` | `avatar_mEyeLeft` |
| `mCollarLeft` | `mChest` | `mChest` | `lCollar`, `avatar_mCollarLeft` |
| `mShoulderLeft` | `mCollarLeft` | `mCollarLeft` | `lShldr`, `avatar_mShoulderLeft` |
| `mElbowLeft` | `mShoulderLeft` | `mShoulderLeft` | `lForeArm`, `avatar_mElbowLeft` |
| `mWristLeft` | `mElbowLeft` | `mElbowLeft` | `lHand`, `avatar_mWristLeft` |
| `mCollarRight` | `mChest` | `mChest` | `rCollar`, `avatar_mCollarRight` |
| `mShoulderRight` | `mCollarRight` | `mCollarRight` | `rShldr`, `avatar_mShoulderRight` |
| `mElbowRight` | `mShoulderRight` | `mShoulderRight` | `rForeArm`, `avatar_mElbowRight` |
| `mWristRight` | `mElbowRight` | `mElbowRight` | `rHand`, `avatar_mWristRight` |
| `mHipRight` | `mPelvis` | `mPelvis` | `rThigh`, `avatar_mHipRight` |
| `mKneeRight` | `mHipRight` | `mHipRight` | `rShin`, `avatar_mKneeRight` |
| `mAnkleRight` | `mKneeRight` | `mKneeRight` | `rFoot`, `avatar_mAnkleRight` |
| `mFootRight` | `mAnkleRight` | `mAnkleRight` | `avatar_mFootRight` |
| `mToeRight` | `mFootRight` | `mFootRight` | `avatar_mToeRight` |
| `mHipLeft` | `mPelvis` | `mPelvis` | `lThigh`, `avatar_mHipLeft` |
| `mKneeLeft` | `mHipLeft` | `mHipLeft` | `lShin`, `avatar_mKneeLeft` |
| `mAnkleLeft` | `mKneeLeft` | `mKneeLeft` | `lFoot`, `avatar_mAnkleLeft` |
| `mFootLeft` | `mAnkleLeft` | `mAnkleLeft` | `avatar_mFootLeft` |
| `mToeLeft` | `mFootLeft` | `mFootLeft` | `avatar_mToeLeft` |

**Requiredness proposal:** all 26 joints belong to the complete `SL_LEGACY` shared skeleton profile. This does not mean every Mesh Part must skin to all 26 joints. A part's `SkinBinding` may contain only the subset it actually uses. Whether selected base joints may be absent from a valid profile is an explicit architecture decision and must be resolved before the registry is frozen.

## 4. Named skeleton profiles

### 4.1 `SL_LEGACY`

- Contains the 26 candidate Legacy base joints.
- Uses the historical Legacy parent graph as its profile topology.
- Uses source-derived Legacy reference transforms from the pinned 2013 snapshot after parser semantics are verified.
- Does not contain Bento-only joints.
- A source asset that references a non-Legacy joint cannot be silently truncated to this profile.

### 4.2 `SL_LEGACY_WITH_BENTO`

- Contains the same 26 base-joint identities plus an explicitly approved set of extension joints from a pinned Viewer skeleton profile.
- Preserves the pinned source parent graph and complete local transform definitions.
- Does not equate `support="extended"` with “added by Project Bento”.
- Extension inventory, rename aliases and version transitions remain unapproved until reconciled against Bento release history and authoritative Viewer behavior.

### 4.3 Profile versioning

A profile key must include at least:
- profile family (`SL_LEGACY` or `SL_LEGACY_WITH_BENTO`);
- source skeleton revision / pinned source commit;
- UVW mapping-table version;
- transform-convention version.

A changed parent, alias resolution, bind transform, attachment anchor or joint availability policy requires a new profile/mapping version or an explicit migration.

## 5. Hierarchy conversion rules

### 5.1 Viewer transform semantics: do not assume generic matrix-chain multiplication

A source audit of the pinned Viewer implementation adds an important constraint to the conversion algorithm:

- `LLAvatarAppearance::loadSkeletonNode()` assigns XML `pos` to `LLJoint::setPosition`, converts XML Euler `rot` through `mayaQ(..., LLQuaternion::XYZ)`, assigns XML `scale` to `setScale`, and assigns XML `pivot` to `setSkinOffset`.
- `LLJoint::init()` enables `mXform.setScaleChildOffset(true)`.
- `LLXformMatrix::update()` computes child world position by scaling the child's local position by the immediate parent's local scale, rotating it by the parent's world rotation, and adding the parent's world position. It computes world rotation as local rotation multiplied by parent world rotation. `updateMatrix()` builds the joint world matrix from the joint's own local scale, computed world rotation and computed world position.
- The XML `pivot` is therefore not interchangeable with `pos`; it is passed to the skin-offset path and must be preserved separately for skin deformation.

This Viewer PRS propagation is not safely replaceable by blindly multiplying generic affine matrices. In particular, non-uniform scale and rotation must be evaluated using the pinned Viewer rules; do not assume arbitrary shear can be represented by a local TRS tuple.

For one parent-child step, the pinned Viewer behavior is conceptually:

```
childWorldPosition =
    rotate(parentWorldRotation,
           childLocalPosition * parentLocalScale)
    + parentWorldPosition

childWorldRotation =
    childLocalRotation * parentWorldRotation

childWorldMatrix =
    matrix(childLocalScale, childWorldRotation, childWorldPosition)
```

The implementation must mirror the exact Viewer vector/quaternion conventions rather than relying on the pseudocode's notation.

### 5.2 Bento to Legacy: collapse omitted transform chains

The Legacy profile omits the four inserted spine joints `mSpine1`–`mSpine4`. They must not be deleted while leaving child-local transforms unchanged.

The safe conversion procedure is:
1. Evaluate the pinned Bento hierarchy to obtain the retained child's desired world position and world rotation using Viewer-compatible PRS propagation.
2. Evaluate the retained Legacy parent's world position, world rotation and local scale.
3. Solve the retained child's new local position and rotation so that the Viewer evaluator produces the same world position and world rotation relative to the retained parent.
4. Preserve the retained child's own local scale and its skin offset/pivot unless the source profile explicitly requires a separately verified migration.
5. Reject or explicitly diagnose cases that cannot be represented under the target profile's TRS semantics; do not silently approximate.

For the pinned `scaleChildOffset=true` behavior, the conceptual inverse is:

```
childLocalPosition =
    inverseRotate(parentWorldRotation,
                  childWorldPosition - parentWorldPosition)
    / parentLocalScale

childLocalRotation =
    childWorldRotation * inverse(parentWorldRotation)
```

Use the exact Viewer math operations and guard zero/near-zero parent scale components. These equations are a derivation target to be verified by tests, not a substitute for implementing the source quaternion convention.

The first required regression cases are:
- `mTorso`: current parent `mSpine2` -> Legacy parent `mPelvis`, collapsing `mSpine1` and `mSpine2`;
- `mChest`: current parent `mSpine4` -> Legacy parent `mTorso`, collapsing `mSpine3` and `mSpine4`.

### 5.3 Legacy to Bento: expand using pinned reference extension transforms

A Legacy pose does not contain enough information to infer arbitrary animated values for omitted Bento joints. Therefore:
- construct the Bento reference hierarchy from the pinned Bento source profile;
- preserve the 26 base joints' absolute reference/bind transforms;
- initialize extension joints from their pinned reference transforms;
- animate extension joints only when a Bento-capable animation/pose source supplies values;
- never invent extension transforms by evenly distributing the Legacy parent-child distance.

The conversion must distinguish reference-pose expansion from animation retargeting. This rule does not promise to reconstruct a historical Bento animation from Legacy joint data.

### 5.4 Transform comparison

For each retained base joint (j), compare the Viewer-evaluated world position, world rotation and resulting joint world matrix:

```
PRS_world_legacy(j) ~= PRS_world_bento_normalized(j)
```

The comparison must include translation, rotation and the resulting matrix, not just accumulated position. Also compare skin-offset/pivot data and transformed test points/reference vertices. This catches errors in quaternion convention, parent-scale propagation and bind/skin-offset handling.

### 5.5 Viewer Joint Position/Scale Override arbitration (source-audited)

The pinned Viewer implementation has a concrete arbitration rule for attachment-provided joint overrides; “last loaded item wins” is not supported by the audited code:

- `LLJoint::addAttachmentPosOverride()` and `addAttachmentScaleOverride()` store values in maps keyed by the attaching mesh's `LLUUID`.
- `LLVector3OverrideMap::findActiveOverride()` uses `std::max_element` with a comparator that compares the map keys. The active entry is therefore the greatest mesh UUID under the map key ordering, not the most recently loaded attachment.
- Removing the active entry exposes the next-greatest remaining key; removing the final entry restores the saved pre-override value.
- `LLJoint::setPosition()` / `setScale()` apply the active override when their `apply_attachment_overrides` argument is enabled.

This is a source-code behavior observation for the pinned Viewer revision. UVW should preserve the source mesh identity and override provenance if it later chooses to emulate this behavior. A UVW policy based on explicit priority, user ordering, or load order is a product-level alternative and must be labelled as non-Viewer-parity. The implementation should not infer that the lexicographic UUID winner is semantically “highest priority”; it is simply what this Viewer code selects.

Required additional tests if Viewer override parity is selected:
- Add two position overrides with deliberately ordered UUID keys in both insertion orders; the greatest key must win in both cases.
- Remove the winning key; the next-greatest override must become active.
- Remove all overrides; the pre-override position must be restored.
- Repeat the same cases for scale overrides.
- Verify that a no-override update preserves the base skeleton transform and that override application is gated by the same call path as the Viewer.

### 5.6 Separate the classic avatar-joint skin path from rigged Mesh Parts

The word “pivot” is overloaded in avatar discussions. The Viewer has distinct deformation paths, and they must not be collapsed into one UVW formula:

**Classic avatar joint-mesh path**
- The legacy `LLSkinJoint::setupSkinJoint()` path computes cumulative skin offsets (with the Bento helper filtering to `SUPPORT_BASE` joints), stores root-to-joint / root-to-parent skin offsets, and the classic joint-mesh renderer uploads joint pivot data.
- This path consumes the skeleton's `skinOffset` / XML `pivot` data through its own pivot-based deformation procedure.
- It is not the same representation as a rigged Mesh Part's per-joint inverse-bind palette.

**Rigged Mesh Part path**
- The mesh skin record carries a source-local `joint_names` palette, one inverse-bind matrix per palette entry, a bind-shape matrix, and optional alternate bind matrices / pelvis offset.
- The Viewer rigged-mesh palette path constructs each joint matrix from the corresponding inverse-bind matrix and the resolved joint world matrix (Viewer operation order: `inverseBind * jointWorld`).
- The per-vertex path blends the palette matrices by the vertex's local palette influences, transforms the source position by the bind-shape matrix, then applies the blended skin matrix. In Viewer operation notation:

```
jointPalette[i] = inverseBind[i] * jointWorld[resolve(jointName[i])]
weightedSkin = weightedBlend(jointPalette[influences])
resultPosition = weightedSkin * (bindShape * sourcePosition)
```

The expression above documents the observed operation order; it is not yet a UVW GLM expression. UVW must first lock down the exact Viewer matrix storage, vector convention and multiplication semantics against the pinned source revision before translating it to column-vector GLM notation.

**Critical consequence for UVW:** do not automatically inject XML `pivot` / `skinOffset` as an extra translation into every rigged Mesh Part's inverse-bind matrix. The classic avatar-joint path uses skin offsets; the rigged Mesh Part path described above is driven by bind-shape, inverse-bind and joint world matrices. Keep the source pivot value as provenance / skeleton metadata, but only apply it in a deformation path whose Viewer parity is demonstrated by a fixture.

The code-path cross-check for this distinction was made against Viewer source-tree implementations of `LLAvatarJointMesh::LLSkinJoint`, `LLSkinningUtil`, and the rigged-volume skinning call site. **The exact file blobs at this document's pinned Viewer commit still need to be re-read and hash-recorded before this distinction is marked pinned-baseline verified.** Therefore this is an implementation finding to validate, not a claim that the pinned-source audit is complete.

Required regression cases:
- **SLP-015 — Rigged mesh bind-pose identity:** with the mesh's reference joint world transforms and its inverse-bind matrices, verify the expected bind-pose result using the Viewer operation order.
- **SLP-016 — Bind-shape placement:** a non-identity bind-shape matrix is applied to the source vertex before the blended joint palette, matching the Viewer deformation path.
- **SLP-017 — Pivot-path isolation:** changing only skeleton `skinOffset` / XML `pivot` must not silently add a second pivot translation to the rigged Mesh Part palette path; separately test the classic avatar-joint path where skin offsets are consumed.
- **SLP-018 — Per-part matrix independence:** two Mesh Parts sharing the same avatar skeleton but carrying different inverse-bind / bind-shape data produce independently correct results.
- **SLP-019 — Alternate bind / joint override:** validate the optional alternate-bind data and joint position/scale override path separately from ordinary inverse-bind deformation; do not substitute alternate-bind matrices into the normal palette without reproducing the Viewer call path.
- **SLP-020 — Matrix convention fixture:** compare palette matrices and transformed reference vertices against a pinned Viewer-generated fixture, including non-identity rotation and translation.

## 6. Attachment-point mapping

The source inventory already records Viewer-resolved Bento attachment points 41–55 from pinned `avatar_lad.xml`. This design adopts that table as the source mapping candidate:

| Source ID | Name | Pinned Viewer joint |
|---:|---|---|
| 41 | Left Ring Finger | `mHandRing1Left` |
| 42 | Right Ring Finger | `mHandRing1Right` |
| 43 | Tail Base | `mTail1` |
| 44 | Tail Tip | `mTail6` |
| 45 | Left Wing | `mWing4Left` |
| 46 | Right Wing | `mWing4Right` |
| 47 | Jaw | `mFaceJaw` |
| 48 | Alt Left Ear | `mFaceEar1Left` |
| 49 | Alt Right Ear | `mFaceEar1Right` |
| 50 | Alt Left Eye | `mFaceEyeAltLeft` |
| 51 | Alt Right Eye | `mFaceEyeAltRight` |
| 52 | Tongue | `mFaceTongueTip` |
| 53 | Groin | `mGroin` |
| 54 | Left Hind Foot | `mHindLimb4Left` |
| 55 | Right Hind Foot | `mHindLimb4Right` |

The authoritative mapping record must also retain each Viewer socket's local position, local rotation and first-person visibility flag from the source inventory. The table above is a readable index, not a replacement for the complete transform data.

Source IDs 41–55 are not UVW stable IDs. No numeric `AttachmentPointId` values are assigned here. The 2016/current skeleton rename differences mean a socket mapping must be resolved against a named source profile, not a bare joint-name string shared across all revisions.

## 7. Extension and rename handling

The pinned source inventory identifies:
- 133 current Viewer bone elements: 26 `support="base"` and 107 `support="extended"`;
- 2016 candidate: 123 elements, 26 base / 97 extended;
- 20 names present in the current source but absent from the 2016 candidate;
- 10 names present in the 2016 candidate but absent from the current source;
- nine existing mouth/face joints with changed parents.

These facts are insufficient to classify every extension as a Bento addition or infer one-to-one renames. Therefore the mapping system must support:
- exact source-name mapping;
- explicitly approved alias mapping with source-version scope;
- deprecated-name migration with provenance;
- unresolved/unsupported joint diagnostics;
- no heuristic nearest-name or nearest-joint remapping.

For each approved rename, record source revision range, old name, new stable joint identity, parent change, transform migration rule, and fixture evidence. If a source joint was split into multiple current joints or several old joints were replaced by a different topology, do not model it as a simple alias; require an explicit migration/retargeting rule.

## 8. Partial palettes and validation

A Mesh Part's source-local palette is independent of the complete shared skeleton profile.

Validation sequence:
1. Resolve source skeleton/profile revision.
2. Validate the shared skeleton against the selected named profile.
3. Resolve each source palette name/alias to `AvatarJointId`.
4. Build that part's `PaletteIndex -> AvatarJointId -> JointIndex` mapping.
5. Validate every vertex influence index against the part-local palette.
6. Validate weights, bind-shape matrix, inverse-bind matrices, optional alternate inverse-bind matrices and pelvis-offset metadata.
7. Fail on unresolved joints that affect deformation; do not silently substitute another joint.
8. Report optional extension capabilities missing from the selected profile.

A part palette may omit unused joints. It must not be used to shrink the avatar's shared skeleton or to redefine the profile's parent graph.

## 9. Required headless test plan

| Test ID | Fixture / operation | Required assertion |
|---|---|---|
| SLP-001 | Parse pinned 2013 Legacy source | Exactly 26 candidate base names; no collision volume enters the joint list |
| SLP-002 | Parse pinned current Viewer source | 133 bone nodes; 26 base and 107 extended source attributes |
| SLP-003 | Resolve Legacy aliases | Every approved alias resolves to exactly one stable candidate identity; no collisions |
| SLP-004 | Bento -> Legacy spine collapse | `mTorso` and `mChest` absolute bind matrices remain equivalent |
| SLP-005 | Full retained-base comparison | All 26 retained base-joint absolute bind matrices remain equivalent |
| SLP-006 | Legacy -> Bento expansion | Base bind matrices remain unchanged; extension joints use pinned reference transforms |
| SLP-007 | Transform semantics | Pivot/rotation/scale and matrix convention agree with Viewer-derived fixture |
| SLP-008 | Partial per-part palette | A mesh using only a subset deforms correctly without truncating shared skeleton |
| SLP-009 | Palette permutation | Reordering source-local palette plus remapped indices yields identical deformation |
| SLP-010 | Unknown source joint | Import/validation fails or emits an explicitly allowed unsupported-feature diagnostic; never nearest-joint remap |
| SLP-011 | Attachment sockets 41–55 | Each source ID resolves to the pinned Viewer joint and exact local socket transform |
| SLP-012 | Collision volumes | All 26 collision volumes remain outside the deform skeleton registry |
| SLP-013 | 2016/current rename fixture | Name and parent changes are explicit; no silent alias migration |
| SLP-014 | Determinism | Repeated conversion of the same source/profile/policy produces byte-stable normalized mapping output |
| SLP-015–020 | Rigged Mesh Part matrix path | Bind pose, bind shape, pivot-path isolation, per-part binding, alternate bind and matrix convention match pinned Viewer fixtures |

### Acceptance boundary

Passing synthetic headless tests is not proof of real SL DAE compatibility. Real importer acceptance still requires licensed/redistributable SL assets, expected deformation references and the separately approved Phase 1.5 importer work.

## 10. Decisions still required

1. Approve the exact 26-joint Legacy candidate set and requiredness policy.
2. Approve the source Viewer revision that defines the first supported Bento profile.
3. Reconcile the Project Bento guide's “106 new bones” statement with historical Viewer source; do not force a 106/107 count match without evidence.
4. Approve stable ID representation, reserved ranges, migration and no-reuse policy.
5. Verify complete Viewer transform semantics (pivot, rotation order, scale, parent transform and matrix convention), and separately verify the classic avatar-joint and rigged Mesh Part skinning paths against exact pinned file blobs.
6. Approve how unsupported or deprecated source joints are handled.
7. Approve the supported attachment-point subset and stable ID allocation.
8. Decide whether input support is creator-side DAE only or also simulator-produced SL Mesh Asset binary blocks. These are separate import boundaries.

## 11. Source references

- [Current pinned Viewer skeleton XML](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_skeleton.xml)
- [Historical 2013 Legacy candidate skeleton XML](https://github.com/secondlife/viewer/blob/83c62e7094df5ae355efc11b26ac6aa0b0c60da0/indra/newview/character/avatar_skeleton.xml)
- [2016 Bento candidate skeleton XML](https://github.com/secondlife/viewer/blob/789aa5e742c4f4d322576dda91d281a4487884a8/indra/newview/character/avatar_skeleton.xml)
- [Pinned Viewer attachment definitions](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_lad.xml)
- [Project Bento Skeleton Guide](https://wiki.secondlife.com/wiki/Project_Bento_Skeleton_Guide)
- [SL Mesh Asset Format](https://wiki.secondlife.com/wiki/Mesh/Mesh_Asset_Format)
- [SL rigged mesh upload guide](https://wiki.secondlife.com/wiki/Mesh/Uploading_and_wearing_a_rigged_mesh)

**No UVW stable IDs are allocated by this document. No C++ source, importer, build configuration, or runtime behavior is changed.**
