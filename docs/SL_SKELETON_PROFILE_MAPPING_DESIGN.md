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

### 5.6 Pinned Viewer skinning paths and matrix operation order

This section is now checked against exact file blobs from the pinned official Viewer revision `477f45be8c7d9ed129074ebdc330647bd2e613f6`. The blob SHA values below are the Git object identities returned by GitHub for that revision.

#### A. Rigged Mesh Part path

The pinned Viewer path is:

1. `LLSkinningUtil::initSkinningMatrixPalette()` resolves each entry in the source-local `mJointNames` palette to an avatar joint number, reads that joint's `getWorldMatrix4a()`, and combines the corresponding `mInvBindMatrix[j]` with the joint world matrix using `matMulUnsafe(invBind, world, out)`.
2. `LLVOVolume::updateRiggedVolume()` obtains the palette and the separate `mBindShapeMatrix`.
3. For each vertex, `LLSkinningUtil::getPerVertexSkinMatrix()` decodes four packed influences, normalizes their weights, and forms the weighted sum of the selected palette matrices.
4. The vertex is transformed by `bind_shape_matrix.affineTransform(v, t)` first, then by `final_mat.affineTransform(t, dst)`.

Viewer operation sequence:

```
palette[j] = matMulUnsafe(inverseBind[j], jointWorld[j])
weighted = sum(normalizedWeight[k] * palette[influenceIndex[k]])
t = bindShapeMatrix.affineTransform(sourcePosition)
result = weighted.affineTransform(t)
```

The matrix convention is now confirmed from the pinned `LLMatrix4a` implementation: `affineTransform()` computes `v * M` (row-vector application), `rowMul()` defines the matrix product, and `matMulUnsafe(a,b,out)` computes `a * b`. Therefore, in the Viewer mathematical convention, a vertex follows `p_row * bindShape * (weighted sum of (inverseBind[j] * jointWorld[j]))`. If UVW stores converted matrices as conventional GLM column-vector transforms using the transpose of each Viewer matrix, the equivalent is `weighted sum of (jointWorldGLM[j] * inverseBindGLM[j]) * bindShapeGLM * p_column`. This is an algebraic convention translation, not yet a tested importer implementation; numeric fixtures must still confirm the DAE array decoding and matrix conversion at the importer boundary.

The Viewer also precomputes `mBindPoseMatrix[i]` as `matMul(mBindShapeMatrix, mInvBindMatrix[i])` in `LLMeshSkinInfo::fromLLSD()`. That cached bind-pose product is not the same thing as the runtime palette builder above, which uses `mInvBindMatrix` and joint world matrices. Keep the original bind-shape and inverse-bind inputs separately in UVW so the source representation and operation order remain recoverable.

#### B. Classic avatar-joint mesh path

This is a separate renderer path and does use skeleton skin offsets:

- `LLAvatarAppearance::setupBone()` assigns XML `pos`, `rot`, `scale` to the joint PRS and assigns XML `pivot` to `setSkinOffset()`. Pivot is not assigned as the joint's ordinary position.
- `LLSkinJoint::setupSkinJoint()` calls `totalSkinOffset()` for the deform joint and for `getBaseSkeletonAncestor(joint)`. `totalSkinOffset()` walks from the supplied joint through its ancestors, summing `getSkinOffset()` only where `getSupport() == SUPPORT_BASE`; the resulting vectors are negated and stored as `mRootToJointSkinOffset` and `mRootToParentJointSkinOffset`. This means an extended/Bento joint's own pivot is not automatically accumulated by this legacy path, while base-support pivots along its ancestor chain are.
- `LLAvatarJointMesh::setupJoint()` builds a render-data sequence from the skin-joint list. When the preceding render-data entry is the current joint's base-skeleton ancestor, it appends only the deform joint; otherwise it appends an ancestor entry with no skin-joint followed by the deform-joint entry. This sequence is significant: pivot upload is not a generic per-joint loop over the full skeleton.
- `LLViewerJointMesh::uploadJointMatrices()` first copies each render-data world matrix and its rotation basis. It then emits the stored parent/root and child/joint offsets in the same render-data traversal pattern, rotates each emitted offset by the corresponding render rotation, and translates the matching joint matrix. The shader path consumes these adjusted matrices for classic weighted system-avatar geometry. Preserve this as a distinct compatibility algorithm; do not reinterpret the pivot vectors as ordinary local translations or merge them into the skeleton PRS values.
- This legacy pivot algorithm is separate from the rigged Mesh Part path in subsection A. The latter uses each Mesh Part's source-palette-aligned inverse-bind matrices and the avatar joint world matrices; the classic `skinOffset` accumulation above must not be injected into that palette.

Thus, classic avatar-joint skinning and rigged Mesh Part skinning must remain distinct in UVW. Do not add the classic skeleton `skinOffset` to a rigged Mesh Part's inverse-bind palette unless a separate Viewer-compatible path explicitly requires it.

#### C. Pinned hierarchy PRS behavior

`LLXformMatrix::update()` computes a child's world position by optionally scaling the child's local position by the **parent's local scale** when `scaleChildOffset` is enabled, then rotating by the parent's world rotation and adding the parent's world position. World rotation is computed as `localRotation * parentWorldRotation`. `updateMatrix()` then builds the world matrix from the joint's own scale, computed world rotation and computed world position.

This is not equivalent to blindly multiplying ordinary local TRS matrices down the hierarchy when non-uniform scales and `scaleChildOffset` are involved. UVW's SL compatibility evaluator must model this PRS rule or prove an equivalent implementation with reference fixtures.

#### D. Exact source blob inventory

Pinned revision: `477f45be8c7d9ed129074ebdc330647bd2e613f6`.

| File | Blob SHA | Audited responsibility |
|---|---|---|
| `indra/newview/llskinningutil.cpp` | `fd1c071ce48d3f72a81714b242b287f45e05d4f0` | Source palette resolution, inverse-bind/world combination, four-influence weighted matrix |
| `indra/newview/llvovolume.cpp` | `cfdd820aa4ebb14b61ca9779393cc29fef1af41a` | Runtime rigged vertex operation order: bind shape, then weighted skin matrix |
| `indra/llprimitive/llmodel.cpp` | `a0353dfe587b342a4df7872cb0afadb5c2533f0f` | Mesh skin metadata parsing, bind-pose cache construction, alternate-bind and pelvis-offset persistence |
| `indra/llprimitive/lldaeloader.cpp` | `f2660c3ac1ab51ce6e272c46e547117c960ae331` | COLLADA bind-shape normalization and source joint-name mapping |
| `indra/llappearance/llavatarjointmesh.cpp` | `69a9023994624eac5263d80e8e198e216c278da2` | Classic skin-offset accumulation and base-skeleton ancestor handling |
| `indra/newview/llviewerjointmesh.cpp` | `a910d8ec2af5fccb139eb22c3d7ee8d592ae111a` | Classic mesh pivot upload and application to joint matrices |
| `indra/llappearance/llavatarappearance.cpp` | `c8fd2cba70c66b96b08f2375122182dbbbefab02` | Skeleton XML PRS and pivot assignment |
| `indra/llcharacter/lljoint.cpp` | `405e62a38b75996e6950af8956c40cd3c4fe106b` | World-matrix update path and skin-offset storage |
| `indra/llmath/xform.cpp` | `39bbb94c9f57cd3f1de53bd905fcced33874ffeb` | Parent-scale child-offset and world PRS propagation |
| `indra/llmath/llmatrix4a.h` | `2967949993b54a727f1239c1fef88774f29b9892` | Row-vector affine transform, row multiplication and exact `matMulUnsafe(a,b)` semantics |

#### E. UVW consequences and remaining proof

- Persist `joint_names` source palette order, per-entry inverse-bind matrices, bind-shape matrix, optional alternate inverse-bind matrices, pelvis offset and joint-position scale-lock metadata as distinct source fields.
- Do not merge or discard bind-shape and inverse-bind matrices during import, even if a derived cache is also produced.
- Keep skeleton XML pivot/skinOffset separate from each Mesh Part's bind data.
- Keep the classic avatar-joint renderer compatibility path separate from the modern rigged Mesh Part path.
- Implement the Viewer parent-scale child-offset PRS rule in the SL skeleton profile; generic matrix-chain collapse is insufficient without equivalence proof.
- The source files and matrix helper are now pinned and blob-hash recorded. **Not yet completed:** numerical parity fixture for matrix conversion through the COLLADA importer; real licensed DAE asset comparison; actual UVW importer/runtime implementation.

Required regression cases:
- **SLP-015 — Rigged mesh bind-pose identity:** reproduce the pinned Viewer result from reference joint worlds, inverse-bind matrices and bind-shape matrix.
- **SLP-016 — Bind-shape placement:** verify the source vertex is transformed by bind-shape before the weighted palette matrix.
- **SLP-017 — Pivot-path isolation:** changing only skeleton `skinOffset` / XML `pivot` must not add a second pivot translation to the rigged Mesh Part path; separately verify classic avatar-joint pivot handling.
- **SLP-018 — Per-part matrix independence:** two Mesh Parts sharing one skeleton but carrying different bind-shape/inverse-bind data deform independently.
- **SLP-019 — Alternate bind and joint overrides:** preserve and test alternate-bind / pelvis-offset / scale-lock metadata through the exact Viewer path; do not silently substitute alternate matrices into the ordinary palette builder.
- **SLP-020 — Matrix convention fixture:** compare palette matrices and transformed reference vertices against pinned Viewer outputs, including non-identity rotation, translation and non-uniform scale.
- **SLP-021 — Viewer hierarchy PRS:** verify parent-scale child-offset, world rotation composition and world matrix against pinned Viewer values, including non-uniform parent scale.
- **SLP-022 — Classic pivot renderer:** verify base-only skin-offset accumulation, negative joint/ancestor offsets and pivot rotation/application independently from rigged Mesh Part skinning.



### 5.7 Pinned Viewer joint-alias and DAE palette-name resolution

This section records the name-resolution path from the pinned Viewer source revision `477f45be8c7d9ed129074ebdc330647bd2e613f6`. It is separate from stable UVW identity allocation.

#### A. Viewer alias-map construction

- `LLAvatarBoneInfo::parseXml()` reads the optional `aliases` attribute from each `<bone>`.
- `LLAvatarAppearance::makeJointAliases()` inserts each canonical bone name as a self-alias, tokenizes its `aliases` string on spaces, and maps every token to that bone's canonical name.
- Traversal is recursive in skeleton source order. If an alias is already present, Viewer logs a warning and overwrites the earlier mapping with the later bone. This is a last-visited-source-entry rule, not a semantic alias-priority rule.
- `LLAvatarAppearance::getJointAliases()` additionally inserts attachment-point names with spaces replaced by underscores. Exact attachment names and collision-volume names are added by `LLModelPreview::getJointAliases()` when preparing the DAE importer's legal-name map.
- The pinned 133-bone XML contains 153 explicit alias tokens. A scan of the pinned XML found no duplicate owner among canonical bone names and explicit alias tokens. The pinned `avatar_lad.xml` contains 55 attachment points; many have spaces in their display names and therefore gain underscore aliases for DAE references.

#### B. DAE import and runtime resolution

1. `LLModelPreview::getJointAliases()` starts with the avatar skeleton alias map, then adds exact collision-volume and attachment-point names.
2. `LLDAELoader` receives that map as its legal joint-name map. For both COLLADA `Name_array` and `IDREF_array` JOINT sources, it replaces a source name with the mapped canonical name when a map entry exists; otherwise it preserves the source string. It appends the resulting names in the original source palette order and initializes the parallel runtime joint-number entries to `-1`.
3. At runtime, `LLVOAvatar::getJoint(name)` resolves an alias to its canonical name, falls back to the supplied name if no alias exists, finds the joint and caches the lookup.
4. `LLSkinningUtil::initJointNums()` resolves the source palette names to runtime joint numbers and caches those numbers. The runtime palette then indexes joints by those numbers; it does not replace the source palette order with global skeleton order.

This confirms that source names, aliases, per-part palette order and runtime joint numbers are four distinct pieces of information. UVW must preserve the original source name and palette order as provenance while resolving each entry to a stable `AvatarJointId` and then a derived runtime `JointIndex`.

#### C. UVW requirements

- Preserve the exact source joint token from the DAE alongside its resolved `AvatarJointId`; do not overwrite provenance with the canonical name.
- Build a versioned alias table from the pinned skeleton profile. Canonical names map to themselves; explicit aliases map to one canonical joint only after collision validation.
- Treat a duplicate alias as a profile validation error by default. Do not silently reproduce Viewer’s warning-and-overwrite behavior; if a future compatibility mode must emulate it, encode the source traversal order and label the behavior explicitly.
- Preserve attachment display name, underscore alias, numeric source attachment ID and resolved anchor as separate fields. An attachment alias is not a bone identity.
- Preserve COLLADA palette ordering exactly. Each `PaletteIndex` maps to one source token and one resolved `AvatarJointId`; runtime `JointIndex` is derived only after the target skeleton profile is selected.
- Unknown source joint names must produce an importer diagnostic and a rejected/unsupported binding. Do not silently redirect unknown names to `mPelvis`; the Viewer scrub fallback is legacy bad-data recovery, not a safe asset-import contract.
- Keep collision-volume names distinguishable from deform joints even though the Viewer DAE legal-name map includes them. The pinned Viewer accepts these names into its legal-name map; whether a collision-volume entry is used as a skin palette influence must be verified against runtime behavior before UVW claims parity.

Required regression cases:
- **SLP-023 — Canonical self-alias:** every canonical joint name resolves to itself.
- **SLP-024 — Explicit alias resolution:** every pinned alias token resolves to its owning canonical joint.
- **SLP-025 — Alias collision guard:** synthetic duplicate aliases are rejected deterministically; no map-order-dependent silent overwrite.
- **SLP-026 — Attachment display-name alias:** a spaced attachment name and its underscore form resolve to the same attachment socket, not a bone.
- **SLP-027 — DAE palette order:** a fixture with deliberately non-skeleton-order JOINT names retains the exact source palette order through canonical resolution.
- **SLP-028 — Runtime index derivation:** every resolved palette entry maps to the intended runtime joint, and a name/index round-trip returns the same joint.
- **SLP-029 — Unknown name rejection:** an unknown DAE joint does not become `mPelvis` or another fallback joint.
- **SLP-030 — Collision-volume distinction:** preserve collision-volume identity separately from deform-bone identity; test a source palette that names one and record the pinned Viewer behavior before deciding whether UVW accepts it as a deform influence.

#### D. Exact source blob inventory

Pinned revision: `477f45be8c7d9ed129074ebdc330647bd2e613f6`.

| File | Blob SHA | Audited responsibility |
|---|---|---|
| `indra/llappearance/llavatarappearance.cpp` | `c8fd2cba70c66b96b08f2375122182dbbbefab02` | Skeleton alias-map construction and attachment underscore aliases |
| `indra/newview/llvoavatar.cpp` | `7ff150ab6883e588c6903ee15b7398896128659a` | Runtime name/alias lookup and lookup caching |
| `indra/newview/llmodelpreview.cpp` | `8827f31b256bf0efea81105cd548f187caee88d5` | DAE importer legal-name map: aliases plus exact collision/attachment names |
| `indra/llprimitive/lldaeloader.cpp` | `f2660c3ac1ab51ce6e272c46e547117c960ae331` | COLLADA Name_array/IDREF_array canonicalization and source palette order |
| `indra/llprimitive/llmodelloader.cpp` | `bce5f6adce7ec05b5a45af9e8910698135b90f1b` | Legal-name validation and unknown-joint rejection during upload validation |
| `indra/newview/llskinningutil.cpp` | `fd1c071ce48d3f72a81714b242b287f45e05d4f0` | Runtime source-name to joint-number cache and palette lookup |
| `indra/newview/character/avatar_skeleton.xml` | `6cfc0b0be284682bd42dc83bcee42acc60c74cf5` | 133 canonical bone names and 153 explicit alias tokens |
| `indra/newview/character/avatar_lad.xml` | `90dc361a5cdde1a0df956d8da70f09d08d74d848` | 55 attachment point names, source IDs and parent-joint declarations |

This is source-code and XML-structure verification only. It does not claim a real DAE fixture was imported by UVW, and it does not authorize a real importer implementation.


### 5.8 Pinned Viewer DAE node-transform extraction and alternate-bind construction

This section records the behavior of the creator-side COLLADA importer at Viewer revision `477f45be8c7d9ed129074ebdc330647bd2e613f6`. It does not define a UVW importer implementation or claim that all valid COLLADA exporters are supported.

#### A. Two distinct scene traversal paths

The importer has two different paths for extracting joint transforms:

1. **A controller has one or more `<skeleton>` references.** For each referenced skeleton root, the importer iterates the Viewer legal-joint-name map and resolves a relative SID path `./<joint-name>`. For a found node it tries a SID-resolved `translate`, then `location`, then a child `translate`, and finally a SID-resolved `translate` fallback. The resulting `mJointList` entry is a translation-only matrix. This path does not accumulate the full COLLADA node hierarchy into a world transform in the shown extraction code.
2. **No `<skeleton>` reference exists.** The importer iterates top-level visual-scene nodes and recursively calls `processJointNode()` for their descendants. For each node recognized as a joint it extracts `translate`, `location`, child `translate`, or a SID `matrix`. A matrix node is copied as a full matrix; translation-only cases leave the other components at the matrix default. The map key is the raw COLLADA node name.

These paths are not interchangeable. In particular, the no-skeleton path stores raw node names, whereas the explicit-skeleton path stores the canonicalized value from the legal-name map. An alias-named scene node may therefore resolve differently depending on whether the controller supplies a `<skeleton>` reference. Do not assume the two paths produce the same transform data. A DAE compatibility test suite must cover both.

#### B. Normalization and bind-shape matrix

For each skinned model, Viewer obtains a normalized scale and translation from the model, constructs a normalization transform, and reads the COLLADA bind-shape matrix. It then composes the normalization transform with the bind-shape matrix using the Viewer matrix helper. This is a distinct operation from parsing each inverse-bind matrix.

The inverse-bind array is read from the COLLADA `INV_BIND_MATRIX` source in its own array order. Each 16-float matrix is copied into the Viewer matrix representation using the COLLADA column-major element indexing used by this importer. The importer does not reorder the inverse-bind array to global avatar skeleton order; it remains paired by source palette index with `joint_names`.

The current code path therefore exposes at least three independent data domains:
- the mesh/model normalization transform;
- the controller's bind-shape matrix;
- the source-palette-ordered inverse-bind matrices.

UVW must preserve these independently, record the source matrix convention and perform any convention conversion exactly once at the import boundary.

#### C. Alternate inverse-bind and joint-position overrides

After parsing joint names and inverse-bind matrices, Viewer extracts a joint-transform map from the scene and constructs an alternate-bind array in the exact order of `mSkinInfo.mJointNames`:

- For each source palette entry, it looks up the canonicalized joint name.
- If that name is legal and the inverse-bind matrix exists at the same palette index, it copies that inverse-bind matrix.
- It replaces the copied matrix's translation with the translation from the extracted DAE joint-transform map.
- It appends the resulting matrix to `mAlternateBindMatrix`.

The importer separately applies joint-position overrides to the preview avatar when the extracted joint position exceeds the Viewer threshold. If the skin option `lock_scale_if_joint_position` is enabled, it also adds a scale override using the joint's default scale. The source contains a FIXME: preview uses a generated fake mesh UUID because the final mesh UUID is not yet known, so preview conflict priority may differ from the eventual uploaded model.

Important limits of this behavior:
- The alternate matrix is not a fresh inverse of a complete evaluated DAE node world transform. It is the original inverse-bind matrix with its translation replaced.
- The explicit-skeleton extraction path shown above records only the selected translation component.
- The recursive no-skeleton path can retain a full SID matrix, but the alternate-bind construction still only takes `getTranslation()` from the map.
- The source code logs a warning if a non-empty alternate-bind list has a count different from the source joint palette count. UVW should make this a hard validation failure rather than silently accepting a partial alternate palette.
- The alternate-bind construction condition checks that the joint name exists in the legal-name map and that the inverse-bind entry exists, but it does not visibly check that the extracted joint-transform map contains that name before using map indexing. A missing scene-node transform can therefore cause a default map entry to be inserted. The exact default matrix value and downstream effect must be characterized with a fixture; UVW must explicitly reject missing extracted transforms rather than copy an implicit default.
- Do not infer that `mJointsFromNode` proves that every palette entry was found. It is a separate scene-node traversal list.

#### D. Importer requirements for UVW

- Preserve `meshNormalizationTransform`, `bindShapeMatrix`, `inverseBindMatrices[]`, `sourceJointNames[]`, `sceneJointNodeTransforms` and `alternateInverseBindMatrices[]` as distinct fields or clearly separated substructures.
- Keep `inverseBindMatrices[i]`, `sourceJointNames[i]`, `alternateInverseBindMatrices[i]` and `PaletteIndex(i)` aligned. Reject count mismatches; never sort one array independently.
- Preserve both the raw DAE node name and the alias-resolved joint identity. Scene-node lookup and controller JOINT-source lookup must use an explicitly documented resolution path; do not assume the strings are always identical. Normalize aliases consistently in both traversal paths, or explicitly reproduce and test the Viewer difference.
- Record whether the asset used explicit `<skeleton>` references or the no-skeleton visual-scene traversal. Emit a diagnostic if the two paths produce materially different data for the same fixture.
- Do not treat the extracted per-node translation as a world-space transform unless hierarchy accumulation has been independently established. Do not silently accumulate transforms in UVW and claim Viewer parity.
- Preserve the full original matrix when the recursive path encounters a matrix node, but keep the Viewer-derived alternate-bind translation operation separate.
- Validate that every palette entry has exactly one resolved joint identity and one inverse-bind matrix. If joint-position override data is present, require a complete, palette-aligned alternate-bind array or mark the override data unsupported.
- Keep source bind data immutable. Joint-position overrides belong to an explicit per-avatar/per-part override layer and must not mutate the shared `AvatarAsset`.
- Do not reproduce the preview importer's random fake mesh UUID as a persistent conflict key. Actual Viewer arbitration uses the eventual mesh UUID; UVW's arbitration contract must remain explicit and deterministic.

Required regression cases:
- **SLP-031 — Explicit skeleton reference path:** resolve a fixture containing `<skeleton>` references and verify the exact supported SID/translate/location lookup precedence.
- **SLP-032 — No-skeleton traversal path:** resolve a fixture without `<skeleton>` references and verify recursive scene-node traversal and name-keyed transform extraction.
- **SLP-033 — Transform-path distinction:** a fixture with equivalent semantic skeletons represented through both paths must produce documented results; do not assume equality without measured evidence.
- **SLP-034 — Matrix-node preservation:** the no-skeleton path preserves a SID matrix as a full matrix while the alternate-bind construction uses only its translation component.
- **SLP-035 — Bind-shape normalization:** verify the exact Viewer composition of model normalization and source bind-shape matrix with a non-identity scale and translation fixture.
- **SLP-036 — Palette-aligned inverse binds:** deliberately permute DAE joint palette order and verify each inverse-bind matrix remains paired with its source joint entry.
- **SLP-037 — Alternate-bind translation replacement:** verify the alternate entry copies the matching inverse-bind matrix and replaces only its translation with the extracted joint translation.
- **SLP-038 — Alternate-bind completeness:** a non-empty partial alternate palette is rejected with a precise diagnostic.
- **SLP-039 — Joint-position threshold and scale lock:** test below/above threshold and the optional default-scale override separately from skin deformation.
- **SLP-040 — Preview UUID nondeterminism guard:** preview-generated UUID is never persisted as asset identity or used as UVW's stable override arbitration key.
- **SLP-041 — Alias-named scene node:** use a scene node named by an explicit SL alias and verify resolution under both explicit-skeleton and no-skeleton traversal paths.
- **SLP-042 — Missing extracted transform:** include a legal palette joint with no matching scene node; detect the Viewer map-index default insertion behavior and ensure UVW rejects the missing transform with a stable diagnostic.
- **SLP-043 — Alternate-bind completeness is not presence proof:** verify that a full-length alternate-bind array cannot conceal a missing source scene transform.
- **SLP-044 — Classic skin-offset accumulation:** construct a small skeleton with base- and extended-support joints carrying non-zero pivots; verify that the classic `totalSkinOffset()` reference sums only base-support pivots along the supplied ancestor chain.
- **SLP-045 — Classic parent/child render-data sequence:** cover both `setupJoint()` branches (ancestor already last in render data versus ancestor insertion) and verify the exact pivot-entry sequence.
- **SLP-046 — Classic pivot matrix adjustment:** compare each emitted pivot vector, its corresponding render rotation, and the resulting adjusted joint matrix against the pinned Viewer implementation; test a non-identity rotation and non-zero pivot.
- **SLP-047 — Mesh Part pivot isolation:** use a rigged Mesh Part with non-identity inverse-bind and bind-shape matrices while skeleton XML pivots are non-zero; verify its runtime palette remains `inverseBind * jointWorld` in Viewer row-vector convention and receives no classic `totalSkinOffset()` compensation.
- **SLP-048 — Extended-joint pivot behavior:** include an extended joint with a non-zero `skinOffset` and a base ancestor with a non-zero `skinOffset`; verify the classic accumulation includes the base ancestor but does not include the extended joint's own offset.

#### E. Exact source blob inventory

Pinned revision: `477f45be8c7d9ed129074ebdc330647bd2e613f6`.

| File | Blob SHA | Audited responsibility |
|---|---|---|
| `indra/llprimitive/lldaeloader.cpp` | `f2660c3ac1ab51ce6e272c46e547117c960ae331` | Model normalization, bind-shape parsing, explicit-skeleton and no-skeleton node extraction, JOINT/INV_BIND_MATRIX parsing, joint-position and alternate-bind construction |
| `indra/llprimitive/llmodelloader.cpp` | `bce5f6adce7ec05b5a45af9e8910698135b90f1b` | Unknown-joint rejection during upload applicability checks |
| `indra/llprimitive/llmodel.cpp` | `a0353dfe587b342a4df7872cb0afadb5c2533f0f` | Serialized skin fields and source palette/inverse-bind count validation |
| `indra/newview/llskinningutil.cpp` | `fd1c071ce48d3f72a81714b242b287f45e05d4f0` | Runtime joint-index resolution and inverse-bind/world matrix palette construction |

This is a pinned source-code audit. No licensed real DAE fixture has been imported by UVW, no numerical Viewer-vs-UVW parity comparison has been run, and no UVW importer implementation is claimed.


### 5.9 Numerical row/column matrix-convention fixture (independent reference arithmetic)

A deterministic two-joint fixture was evaluated independently with double-precision matrix arithmetic. It is a mathematical reference fixture authored for UVW; it is **not** output captured from a running Second Life Viewer and does not establish Viewer-vs-UVW runtime parity.

All matrices below use the pinned Viewer row-vector convention: points are row vectors, translation occupies the final row, and a point is transformed as `p_row * M`.

Fixture inputs (values rounded to 6 decimal places for publication):

```
p_row = [0.7, -0.4, 1.2, 1.0]
weights = [0.35, 0.65]

bindShape_row =
[ 1.147566,  0.233897, 0, 0 ]
[-0.350846,  0.765044, 0, 0 ]
[ 0,         0,        1.1, 0 ]
[ 0.414439, -0.082840, 0.55, 1 ]

inverseBind0_row =
[ 0.828454, -0.429804, 0, 0 ]
[ 0.351658,  1.012555, 0, 0 ]
[ 0,         0,        1, 0 ]
[-0.296216,  0.273177,-0.2, 1 ]

inverseBind1_row =
[ 0.900026,  0.489286, 0, 0 ]
[-0.540790,  0.814309, 0, 0 ]
[ 0,         0,        1, 0 ]
[ 0.342242, -0.146435, 0.15, 1 ]

jointWorld0_row =
[ 0.817459,  0.602218, 0, 0 ]
[-0.736044,  0.668830, 0, 0 ]
[ 0,         0,        1, 0 ]
[ 0.449437,  0.936633,-0.25, 1 ]

jointWorld1_row =
[ 0.824751, -0.278210, 0, 0 ]
[ 0.205634,  1.115840, 0, 0 ]
[ 0,         0,        1, 0 ]
[-0.330344,  1.059598, 0.4, 1 ]
```

The Viewer-side expected calculation is:

```
palette0_row = inverseBind0_row * jointWorld0_row
palette1_row = inverseBind1_row * jointWorld1_row
weighted_row = 0.35 * palette0_row + 0.65 * palette1_row
result_row = p_row * bindShape_row * weighted_row
```

Expected transformed position (full-precision calculation, rounded for display):

```
result_row.xyz = [1.244544, 0.986361, 2.070000]
result_row.w   = 1.000000
```

For a column-vector GLM representation, transpose **each source matrix once**:

```
bindShape_col = transpose(bindShape_row)
inverseBindN_col = transpose(inverseBindN_row)
jointWorldN_col = transpose(jointWorldN_row)

weighted_col =
    0.35 * (jointWorld0_col * inverseBind0_col)
  + 0.65 * (jointWorld1_col * inverseBind1_col)

result_col = weighted_col * bindShape_col * p_col
```

Expected column-vector result is the same position:
`[1.244544, 0.986361, 2.070000, 1.000000]`, with maximum row/column equivalence error below `3e-16` in the full-precision reference calculation.

This fixture discriminates the palette multiplication order: reversing each column-side product to `inverseBind_col * jointWorld_col` produces approximately `[1.100036, 0.773641, 2.070000]`, differing from the expected result by Euclidean distance `0.257163`. It also uses non-identity bind shape, translations, rotations and non-uniform scales, so identity-only tests would not catch the order error.

**Evidence boundary:** this proves the stated row/column algebra is internally equivalent for this synthetic fixture. It does not prove COLLADA float-array decoding, Viewer matrix construction, hierarchy PRS, alternate-bind behavior or actual UVW code. The next runtime proof must feed the same source values through a pinned Viewer test harness and UVW's eventual importer/math implementation, then compare intermediate palettes and final vertices.

Required regression cases:
- **SLP-049 — Row/column algebra equivalence:** the exact fixture above produces the same transformed point in Viewer row-vector and UVW column-vector representations within a declared floating-point tolerance.
- **SLP-050 — Multiplication-order discriminator:** reversing inverse-bind/world order fails the fixture by the recorded non-trivial error; a test must not pass solely because matrices are identity or commute.
- **SLP-051 — Bind-shape placement:** the expected result is computed with bind shape applied before the weighted palette in row-vector convention, and with the exactly transposed equivalent order in column-vector convention.
- **SLP-052 — Intermediate palette comparison:** compare both per-joint palette matrices and the weighted matrix, not only the final vertex, so compensating errors cannot hide.

### 5.10 COLLADA matrix-array decoding boundary

The pinned `LLDAELoader::processDomModel()` reads COLLADA controller matrices separately from the serialized in-world skin block:

- For the COLLADA `bind_shape_matrix`, it assigns `mat.mMatrix[i][j] = dom_value[i + j*4]`.
- For each 16-float `INV_BIND_MATRIX` entry at source palette position `k`, it assigns `mat.mMatrix[i][j] = transform[k*16 + i + j*4]`.
- The inverse-bind matrices are appended in source array order. The adjacent `JOINT` source is also appended in its original order after name/alias canonicalization. The importer therefore relies on positional pairing; it does not sort the palette by global skeleton order.
- The model normalization transform is composed with the parsed bind-shape matrix through the Viewer matrix helper. It is not folded into the source inverse-bind array by the shown code.
- In contrast, `LLMeshSkinInfo::fromLLSD()` reads the serialized skin-block matrix entries as `skin[field][j*4+k]` into `mat.mMatrix[j][k]`; `asLLSD()` writes that same internal matrix layout back. Do not assume the COLLADA float-array indexing and the LLSD skin-block array layout are interchangeable byte-for-byte.

UVW importer boundary requirements:
1. Parse COLLADA's declared matrix array convention explicitly; map each element to a named row/column coordinate before converting to the internal math type.
2. Convert Viewer row-vector matrices to GLM column-vector matrices by one documented transpose at a single boundary. Do not add an independent transpose merely because the source array is column-major serialized; serialization indexing and mathematical vector convention are separate concerns.
3. Keep model normalization, bind-shape and every source-palette inverse-bind matrix as separately inspectable values. Record the composed normalized bind-shape as a derived value, not a replacement for source data.
4. Preserve the exact `JOINT[i]` ↔ `INV_BIND_MATRIX[i]` association. Validate equal counts and reject malformed or ambiguous controller arrays.
5. Add round-trip tests for the internal representation and separate import tests for COLLADA arrays and SL LLSD skin blocks. Passing one encoding's test must not imply the other encoding is supported.

This is a source-reading result for the pinned Viewer blob `f2660c3ac1ab51ce6e272c46e547117c960ae331` (`lldaeloader.cpp`) and `a0353dfe587b342a4df7872cb0afadb5c2533f0f` (`llmodel.cpp`). No production importer, binary Mesh Asset decoder, real DAE test or Viewer runtime parity is claimed.


### 5.11 Pinned COLLADA scene-path asymmetry and alternate-bind failure modes

The pinned Viewer source has materially different scene-transform extraction behavior depending on whether the controller supplies one or more `<skeleton>` references.

| Behavior | Explicit `<skeleton>` reference | No `<skeleton>` reference |
|---|---|---|
| Traversal | For each referenced skeleton root, iterate the Viewer legal-joint map and resolve `./<joint-name>` with `daeSIDResolver` | Start from visual-scene top-level nodes and recursively visit child nodes through `processJointNode()` |
| Node key | Store under the canonical/legal joint-map value | Store under raw `pNode->getName()` |
| Transform extraction | SID `translate`, SID `location`, child `translate`, then SID `transform` translation fallback | SID `translate`, SID `location`, child `translate`, then SID `matrix` full matrix |
| Hierarchy accumulation | The shown extraction stores the selected node translation; it does not accumulate ancestor transforms | The shown recursive traversal stores each recognized node's local extracted transform; it does not accumulate ancestor transforms |
| Matrix preservation | The explicit path shown stores translation-only data | A SID matrix can be retained as a full matrix in the node map |

A source comment calls the no-skeleton traversal a breadth-first search, but the implementation calls `processJointNode()` recursively on each child node. The implementation is recursive depth-first traversal, not a queue-based breadth-first traversal.

The two paths have an important interaction with alternate-bind construction. The alternate-bind loop iterates source palette `mJointNames`, checks that the name is present in the legal joint map and that an inverse-bind matrix exists at the same index, then obtains the extracted transform with `mJointList[lookingForJoint]`. In C++ map semantics, indexing a missing key inserts a default-constructed value. Therefore, a legal palette joint missing from the extracted scene map can still yield an alternate-bind entry built from a default transform rather than an explicit missing-transform failure. The later alternate-bind count warning only catches a non-empty partial vector; it does not prove that every source scene transform was found.

Further asymmetries:
- Explicit-skeleton lookup uses the legal-name map's canonicalized value as the key. No-skeleton traversal uses the raw COLLADA node name. Alias-named nodes can therefore fail to match the canonical source palette name in the alternate-bind lookup.
- The explicit path can visit multiple skeleton roots. The same resolved joint key may be assigned more than once; the last traversal assignment wins in the map. No semantic priority is recorded.
- The no-skeleton path can retain a full matrix in its scene map, but alternate-bind construction copies the matching inverse-bind matrix and replaces only its translation. It does not replace the whole matrix with the extracted scene matrix.
- The DAE matrix node path is not a complete hierarchical world-transform evaluation. A full local matrix being preserved must not be described as a world transform.

UVW requirements:
1. Record which scene-extraction path was used, each skeleton root, each raw node name, each resolved joint identity and every missing/duplicate resolution.
2. Normalize scene-node aliases under an explicit profile rule before matching palette entries, or reject ambiguous alias cases. Do not silently rely on path-specific Viewer key behavior.
3. Never use map-index insertion as a missing-transform fallback. Require an explicit successful lookup before building an alternate-bind entry.
4. Require alternate-bind completeness **and** per-entry source-transform presence. A vector length equal to palette length is not sufficient evidence.
5. Preserve local scene transforms and any independently evaluated hierarchy/world transforms in distinct fields. Do not claim Viewer parity for accumulated transforms unless measured against the actual Viewer.
6. For multiple skeleton roots resolving the same joint, define a deterministic UVW policy and label any divergence from Viewer last-write behavior.

Required regression cases:
- **SLP-053 — Explicit-skeleton extraction:** fixture covers all four documented lookup fallbacks and proves the selected result is translation-only.
- **SLP-054 — Recursive no-skeleton extraction:** fixture has nested joint nodes and verifies recursive visitation, raw-name keys and local-transform storage.
- **SLP-055 — Matrix-node distinction:** no-skeleton SID matrix is retained as a full local matrix, while alternate-bind construction uses only the extracted translation.
- **SLP-056 — Missing extracted scene node:** legal palette name with a valid inverse bind but no matching scene node is rejected; no default-constructed map entry may satisfy it.
- **SLP-057 — Alias-named scene node:** a raw alias node name is normalized or explicitly rejected; it must not silently miss the canonical palette entry.
- **SLP-058 — Multiple skeleton roots:** duplicate resolved joint entries are diagnosed and resolved by a documented deterministic policy.
- **SLP-059 — Alternate-bind completeness proof:** a full-length alternate array with one missing source transform is rejected.

### 5.12 Viewer hierarchy PRS and Legacy/Bento spine-collapse reference

The pinned Viewer `LLXformMatrix::update()` and `updateMatrix()` establish a specific joint hierarchy rule:

```
childWorldPosition = childLocalPosition
if parent.scaleChildOffset:
    childWorldPosition *= parentLocalScale
childWorldPosition *= parentWorldRotation
childWorldPosition += parentWorldPosition

childWorldRotation = childLocalRotation * parentWorldRotation
childWorldMatrix = matrix(childLocalScale, childWorldRotation, childWorldPosition)
```

The pinned `LLJoint` constructor enables `scaleChildOffset` by default. The child offset is scaled by the **parent's local scale**, not by an accumulated world-scale vector. The world matrix is then initialized from the child's own local scale, computed world rotation and computed world position. This is not equivalent in general to multiplying ordinary parent and child TRS matrices, particularly under non-uniform scale.

A small arithmetic reference fixture for the position rule:

- Parent local scale: `(2, 3, 4)`
- Parent world rotation: +90 degrees about +Z
- Parent world position: `(10, 20, 30)`
- Child local position: `(1, 2, 3)`
- Parent `scaleChildOffset`: true

The parent-scaled child offset is `(2, 6, 12)`; after the +90-degree Z rotation it is `(-6, 2, 12)`; after adding parent world position, child world position is `(4, 22, 42)`. With `scaleChildOffset=false`, the same fixture yields `(8, 21, 33)`. These are direct arithmetic consequences of the pinned source formula, not captured Viewer runtime outputs.

#### Legacy/Bento spine chain observation

The pinned 2013 Legacy source has the chain:

```
mPelvis
  └─ mTorso       local pos (0, 0, 0.084)
       └─ mChest  local pos (-0.015, 0, 0.205)
```

The pinned current Viewer source has:

```
mPelvis
  └─ mSpine1      local pos (0, 0, 0.084), extended
       └─ mSpine2 local pos (0, 0, -0.084), extended
            └─ mTorso local pos (0, 0, 0.084), base
                 └─ mSpine3 local pos (-0.015, 0, 0.205), extended
                      └─ mSpine4 local pos (0.015, 0, -0.205), extended
                           └─ mChest local pos (-0.015, 0, 0.205), base
```

At the pinned default bind/rest transforms, all listed rotations are identity and scales are unit. The inserted spine translation pairs cancel:
- Before `mTorso`: `(0,0,0.084) + (0,0,-0.084) + (0,0,0.084) = (0,0,0.084)`, matching the Legacy `mTorso` local offset from `mPelvis`.
- Between `mTorso` and `mChest`: `(-0.015,0,0.205) + (0.015,0,-0.205) + (-0.015,0,0.205) = (-0.015,0,0.205)`, matching the Legacy `mChest` local offset from `mTorso`.

This is a source-value bind/rest-position check. It is **not** proof that arbitrary animated Bento poses, non-identity intermediate rotations/scales, joint overrides or deformations can be collapsed into the Legacy profile without loss. The four intermediate joints are actual extended joints in the current Viewer skeleton. A mesh that weights them cannot be made Legacy-compatible by simply deleting their palette entries.

UVW profile-conversion requirements:
1. Evaluate hierarchy using the pinned Viewer PRS rule, not a generic matrix-chain assumption.
2. For a bind/rest-profile projection, derive the retained base-joint local transform from the complete source ancestor chain and compare its absolute bind transform against the pinned Legacy profile.
3. Keep bind/rest compatibility separate from animation/pose compatibility. If a source mesh uses or animates an omitted extension joint, report that unsupported feature unless a separately designed and tested retargeting rule exists.
4. Do not infer that a pair of extension translations cancel under arbitrary rotations or scales. The cancellation shown above is valid for the pinned default transforms only.
5. Test both `scaleChildOffset=true` and false, non-uniform parent scales, non-identity parent/child rotations and nested chains.

Required regression cases:
- **SLP-060 — Parent-scale child offset:** reproduce `(4,22,42)` and the false-flag control `(8,21,33)` from the arithmetic fixture.
- **SLP-061 — Non-uniform scale and rotation:** compare the Viewer PRS implementation against a fixture where parent local scale and parent world rotation are both non-identity.
- **SLP-062 — World matrix construction:** verify that the child's world matrix uses its own local scale with computed world rotation and world position; reject an implementation that blindly multiplies parent world scale into child scale.
- **SLP-063 — Legacy torso bind collapse:** current Bento `mSpine1 -> mSpine2 -> mTorso` yields the Legacy `mTorso` bind offset under the pinned rest transforms.
- **SLP-064 — Legacy chest bind collapse:** current Bento `mSpine3 -> mSpine4 -> mChest` yields the Legacy `mChest` bind offset under the pinned rest transforms.
- **SLP-065 — Omitted extension influence:** a Mesh Part that weights `mSpine1`, `mSpine2`, `mSpine3` or `mSpine4` is not silently accepted as Legacy-only.
- **SLP-066 — Animated extension incompatibility:** non-identity animated extension transforms are reported as unsupported unless a separately validated retargeting path is selected.


### 5.13 Audit of current UVW AvatarAsset / SkinningData implementation against the SL part model

This section records a source-level gap audit of the current `main` branch. It does not modify or redefine the existing C++ types.

Pinned UVW source files and blob identities reviewed:
- `source/avatar_asset/include/uvw/asset/SkinningData.hpp` — `b12b73238ccc1bda2ab0136dcd09ca2143f3c46d`
- `source/avatar_asset/src/SkinningData.cpp` — `3ce9147624d0e4cb4fed276c34c8550c6982eb49`
- `source/avatar_asset/include/uvw/asset/MeshData.hpp` — `1b427239c0afb886b1c6c60a5b870f78dd1fd2ac`
- `source/avatar_asset/include/uvw/asset/AvatarAsset.hpp` — `5710a849663b08929f086c01a81532e945c34df7`
- `source/avatar_asset/src/AvatarAssetValidator.cpp` — `906deed92a9f7441acdcd98e330c88caaa58dc92`
- `source/avatar_core/include/uvw/avatar/SkeletonDefinition.hpp` — `3ddd6b0c2233eb5fb76976e80600f3020b2a9db4`
- `source/avatar_core/include/uvw/avatar/BindPose.hpp` — `c652b6e9ddd13aca7936a93991e143de41ec65ad`
- `source/avatar_core/src/CanonicalBoneRegistry.cpp` — `b5f04adae277e00f816338f70cb568a97ba59779`
- `source/avatar_core/schema/avatar_asset.schema.json` — `53db0a6f504de7a78daaa53e47b5f01ccd268693`
- `source/avatar_import/include/uvw/import/AvatarAssetBuilder.hpp` — `e3216d233f259a0194c5d3e34464ba0260125ff0`
- `source/avatar_import/src/AvatarAssetBuilder.cpp` — `4d003cb758d24b09e29b3627629efde131d14fac`

#### Observed current behavior

1. **SkinningData has per-mesh association, but no source-local joint palette.**
   - It stores `meshIndex`, CSR `vertexInfluenceOffsets` and `SkinInfluence{JointIndex, weight}`.
   - `JointIndex` is interpreted against the one AvatarAsset-level `deformSkeleton`.
   - There is no per-SkinningData `joint_names`/source-joint list, `PaletteIndex -> AvatarJointId` table, source alias provenance, or palette-local inverse-bind matrix array.
   - Therefore the current influence index is a global deform-skeleton index, not the SL source-local palette index used by a Mesh Part.

2. **BindPose is asset-global and derived from the shared SkeletonDefinition.**
   - `AvatarAsset` owns one `deformSkeleton` and one `BindPose`.
   - `BindPose::buildFromSkeleton()` derives model and inverse-bind matrices from the shared skeleton's local bind transforms.
   - This cannot preserve two SL Mesh Parts that share the same avatar skeleton but carry different source inverse-bind arrays, bind-shape matrices, alternate inverse-bind arrays or pelvis offsets.
   - Replacing source matrices with this derived global BindPose would lose source data and can change deformation semantics.

3. **CanonicalRig is currently a mandatory validation dependency for skinned external assets.**
   - `AvatarAssetValidator::validate()` skips skeleton/BindPose/CanonicalRig validation only for an external static asset with an empty skeleton and no skinning.
   - Any skinned asset enters the shared-skeleton validation block and calls `CanonicalRigBinding::validate()`.
   - `CanonicalRigBinding::validate()` requires every table entry marked `Core && required`; the current canonical registry is therefore not merely optional metadata in this validation path.
   - The JSON schema also lists `canonicalRig` as a required root field.
   - This conflicts with the SL target boundary if a valid SL Legacy/Bento skeleton profile is intended to be a first-class deformation skeleton without being forced to satisfy UVW's unrelated generic Canonical Rig required-bone set. The issue is a validation/schema coupling, not evidence that SL joints cannot be mapped to semantic capabilities.

4. **Current generic influence representation is intentionally richer than SL's encoded mesh block.**
   - UVW CSR stores a variable number of influences per vertex and global `JointIndex`; this is a useful internal representation and should not be reduced to four influences globally.
   - SL Mesh Asset encoded data has its own local-palette and per-vertex encoding constraints. Those constraints belong in an SL-target compatibility validator/encoder, not as a global limit on the generic asset type.
   - The current validator checks influence weights and global JointIndex range, but it cannot validate a source-local palette index range because no such palette exists in this type.

5. **MeshData is geometry-only.**
   - It owns vertex attributes, indices, submesh/material ranges and bounds.
   - The SL part identity, independent SkinBinding, source palette, attachment binding and part-level bind metadata are not represented in MeshData itself. They should remain separate linked records rather than overloading geometry payload.

6. **AvatarAssetBuilder currently builds one shared skeleton and its derived BindPose.**
   - It adds joints and canonical bindings, then builds the global BindPose from the SkeletonDefinition.
   - It has no API for a source-native SL skeleton profile, part-local palettes or preserved source bind-matrix payloads.
   - This is a builder gap; it is not a reason to add a special SL runtime branch.

#### Required architectural direction (proposal; not approved for implementation)

Keep the existing types as useful lower-level primitives, but add a source-preserving layer around them:

- **AvatarSkeletonProfile**: identifies the selected SL Legacy/Bento source profile, stable AvatarJointId registry, parent graph, local bind transforms, aliases and profile provenance. Runtime JointIndex remains a derived dense index.
- **MeshPartAsset**: stable part identity and references to geometry/material slots, plus optional AttachmentBinding and per-part visibility/alpha metadata. Existing MeshData remains the geometry payload.
- **SkinBinding**: one record per rigged Mesh Part. It owns source-local palette entries in exact source order, each resolved to AvatarJointId; original source joint name/alias; source inverse-bind matrix; optional alternate inverse-bind matrix; and an explicit matrix-convention/source-provenance marker. It also owns or references the part's influence data, whose indices are PaletteIndex values rather than global JointIndex.
- **BindShapeData**: preserve the source bind-shape matrix and any separately identified model-normalization transform. A composed normalized bind-shape may be cached as derived data, never substituted for the original source matrices.
- **SL-specific metadata**: preserve pelvis offset and lock-scale-if-joint-position behavior as explicitly versioned skin-binding semantics. Do not silently fold these into the global SkeletonDefinition or discard them.
- **Derived runtime binding**: build `PaletteIndex -> AvatarJointId -> JointIndex` at asset validation/runtime preparation. This table is derived and rebuildable; it is not serialized as the stable identity.
- **CanonicalRigBinding**: keep it as an optional semantic/retargeting layer, not the source of SL deformation-joint identity. Validation must be policy/profile-aware so an SL skeleton is validated against its SL profile rather than forced to contain every unrelated Canonical Core bone.
- **Validation layers**: generic UVW CSR validation; SL source-palette/bind-data validation; optional SL encoded-format constraints (four influences and local joint-index range); profile completeness; and renderer/runtime capability checks must remain distinct.

Do not implement these proposals by adding fields directly to the current types without a separate design review. In particular, do not reinterpret existing `SkinInfluence::jointIndex` as PaletteIndex in place: that would silently change the current API contract and invalidate its existing validator assumptions.

#### New regression and design-review requirements

- **SLP-067 — Part-local palette identity:** two Mesh Parts with different source joint orders resolve to the same shared AvatarSkeleton pose while retaining independent PaletteIndex mappings.
- **SLP-068 — Per-part inverse-bind independence:** two parts referencing the same AvatarJointId may retain different source inverse-bind matrices without overwriting each other.
- **SLP-069 — Bind-shape independence:** each part retains its own bind-shape matrix and normalized derived matrix.
- **SLP-070 — Alternate-bind independence:** optional alternate-bind entries remain aligned to their own part palette and are not mixed with the base inverse-bind list.
- **SLP-071 — Source-palette permutation:** permuting a source palette while remapping vertex PaletteIndex values preserves deformation.
- **SLP-072 — SL skeleton without generic Canonical Core:** an SL profile-valid skinned AvatarAsset is not rejected solely because unrelated Canonical Core semantic bindings are absent; the selected validation policy remains explicit.
- **SLP-073 — Generic influence vs SL encoded limits:** generic CSR may retain more than four influences, while SL-target encoding validation rejects or explicitly reduces unsupported per-vertex influence counts according to a separately approved policy.
- **SLP-074 — Pelvis offset preservation:** source pelvis offset survives import/serialization/round-trip without being conflated with skeleton root translation.
- **SLP-075 — Builder source preservation:** the builder can construct a shared skeleton and multiple distinct part-local SkinBindings without replacing source bind data with only the global derived BindPose.

**Evidence boundary:** this is a source-level type/validator audit of the pinned UVW `main` snapshot. No C++ code, schema, runtime, importer or tests were modified. The proposed types and requirements are architecture proposals only.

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
5. Complete numeric parity fixtures for the now blob-pinned Viewer skinning paths, including matrix storage/multiplication convention, classic pivot rendering and parent-scale PRS.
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


## 12. Pinned Viewer Shape / visual-parameter runtime semantics (SH-03)

This section records source behavior at Second Life Viewer revision `477f45be8c7d9ed129074ebdc330647bd2e613f6`. It is a source audit and test specification, not a claim that UVW currently implements these behaviors or has passed runtime parity.

### 12.1 Mesh Morph and Collision Volume share one application gate

Pinned `indra/llappearance/llpolymorph.cpp` (`5ee664916410f6e41fab5411a717bae22b2ec55b`) shows that `LLPolyMorphTarget::apply()` returns immediately when morph data is absent or one or more morph masks are pending. Once admitted, it computes a differential weight:

- If the parameter sex mask matches the avatar sex: `delta_weight = current_weight - last_weight`.
- Otherwise: `delta_weight = default_weight - last_weight`.

The same non-zero delta is then used for the vertex morph and each associated `mVolumeMorph`. Vertex position, normal/binormal and UV contributions are multiplied by the per-vertex mask weight; the Collision Volume scale and position contributions are multiplied by `delta_weight` directly and are not multiplied by the vertex mask.

Consequences for UVW:
- A source visual parameter/effect record must be able to associate mesh morph data and zero or more Collision Volume effects with the same source parameter.
- Mask readiness is an application gate for this Viewer path; a pending mask means neither the vertex morph nor its volume effects are applied in that call.
- Do not infer that volume effects are independent of the morph's mask-loading lifecycle.
- Preserve the source sex/default semantics at the source adapter boundary. Do not silently substitute UVW's generic normalized default for an absent SL source default.

### 12.2 Skeleton Distortion uses differential scale and position updates

Pinned `indra/llappearance/llpolyskeletaldistortion.cpp` (`7d62bb3a04071feff1cf82f5b3f8449f3ded935d`) establishes:

- `setInfo()` resolves each named bone and stores its scale deformation.
- For each directly attached child, it creates an inherited scale entry only when that child is an `LLAvatarJoint` whose `inheritScale()` returns true. The inherited deformation is the child's current scale component-wise multiplied by the parent's scale deformation.
- Position deformation is stored separately and only when the source declares one.
- `apply()` computes scale delta as `(effective_weight - last_weight) * scale_deformation`.
- Position delta is `effective_weight * position_deformation - last_weight * position_deformation`.
- The effective weight uses the source parameter's sex mask; a sex mismatch uses the source default.
- The parameter updates its last-weight state after applying the changes.

The pinned `indra/llappearance/llavatarjoint.h` (`71fe4b61b6c7d93b5686b4ddce41dc44065a4c80`) shows the explicit `inheritScale() == true` override on `LLAvatarJointCollisionVolume`; the base implementation returns false. Therefore this is not a general recursive descendant-scale propagation rule. The implementation iterates immediate children only.

Consequences for UVW:
- Model scale and position effects separately.
- Model inheritance as an explicit per-joint/per-child policy; do not assume all descendants inherit.
- Recompute from immutable base pose and evaluated parameter state in UVW rather than relying on accumulated mutable deltas as the authoritative state. This is a proposed UVW architecture choice, not Viewer parity.
- Preserve sex-mask fallback and distinguish a missing source default from an explicitly authored default.

### 12.3 Attachment position overrides intercept Skeleton Distortion writes

Pinned `indra/llcharacter/lljoint.cpp` (`405e62a38b75996e6950af8956c40cd3c4fe106b`) shows `LLJoint::setPosition(requested_pos, true)` querying the active attachment position override and substituting that value before updating the joint transform. The override map selects the maximum mesh UUID key using `std::max_element`; removing the current winner allows the next maximum key to become active. The Viewer stores the pre-override position when the first override is added and restores it when overrides are cleared through its update path.

The pinned Skeleton Distortion implementation explicitly calls `setPosition(newPosition, true)`. Thus a Shape-driven joint position write is subject to attachment position override resolution.

Consequences for UVW:
- Keep the evaluated Shape pose and attachment override candidates as separate state inputs.
- Resolve the final joint position in a distinct deterministic stage.
- If exact Viewer parity is required, UUID-key ordering and restore behavior need fixture coverage. A different UVW priority policy must be labelled as a deliberate compatibility deviation, not Viewer-equivalent behavior.

### 12.4 Driver curve and Cross-Wearable behavior

Pinned `indra/llappearance/lldriverparam.cpp` (`2e933f935714d86a220c2d140cfa54a74367d893`) implements a piecewise driven-weight curve using `min1`, `max1`, `max2`, and `min2`:
1. At/below `min1`, select the driven minimum, except the degenerate lower-end case that selects the driven maximum.
2. Between `min1` and `max1`, linearly interpolate minimum to maximum.
3. Between `max1` and `max2`, hold maximum.
4. Between `max2` and `min2`, linearly interpolate maximum to minimum.
5. Above `min2`, select the driven maximum when `max2` is at/above the driver maximum; otherwise select the driven minimum.

For Cross-Wearable driven parameters, the Viewer routes the update through Avatar Appearance only when the driver has a wearable, the appearance is valid, the driven parameter is Cross-Wearable, and that driver wearable is currently topmost. Otherwise it writes the driven parameter directly.

Consequences for UVW:
- Preserve all four curve control points and the degenerate/end-boundary branches.
- Do not reduce a driver edge to a multiplier or assume every Cross-Wearable edge broadcasts identically.
- Wearable stack state is an input to evaluation and must be explicit in deterministic test fixtures.

### 12.5 SH-04 headless numerical and behavioral fixtures

The following are required fixture definitions. They are not reported as implemented or passing.

| ID | Fixture | Required assertions |
|---|---|---|
| SLP-076 | Driver curve branch coverage | Exercise below/at/above all four control points, all five branches, equal `min1/max1`, and the upper-end `max2 >= driverMax` special case. |
| SLP-077 | Morph + volume shared delta | For a known current/last/default weight, assert vertex delta and each volume scale/position delta use the same effective delta. |
| SLP-078 | Pending morph mask | With mask pending, assert the Viewer-compatible application path applies neither vertex nor volume changes; after mask readiness, assert both apply. |
| SLP-079 | Sex-mask fallback | Test matching and non-matching avatar sex for both Morph and Skeleton Distortion; non-matching uses the source default. |
| SLP-080 | Collision Volume inheritance | Assert only immediate children with explicit `inheritScale` policy receive inherited scale; ordinary child joints and deeper descendants do not inherit implicitly. |
| SLP-081 | Attachment position override | Assert Shape position writes pass through override resolution; winner is max UUID key; removing winner selects next; clearing all restores pre-override position. |
| SLP-082 | Deterministic recomputation | Re-evaluate the same immutable base pose and parameter/wearable/override state repeatedly and in different update batching; output must be identical and drift-free. |
| SLP-083 | Multi-parameter accumulation | Multiple source parameters affecting the same joint or volume produce deterministic results under a documented source evaluation order; order sensitivity must be explicit and tested. |
| SLP-084 | Cross-Wearable routing | Exercise topmost and non-topmost driver wearables, invalid appearance, missing wearable, and non-Cross-Wearable targets. |

### Acceptance boundary

These fixtures should first be implemented as pure/headless evaluator tests against pinned expected values and explicit source semantics. They do not require a real DAE importer and must not be used to bypass the project's existing Phase 1 acceptance gate. Viewer parity still requires a separately controlled reference run and redistributable/appropriately licensed fixtures. No claim of SL Viewer runtime parity follows from the source audit alone.

### Pinned source references

- [`llpolymorph.cpp`](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/llappearance/llpolymorph.cpp) — blob `5ee664916410f6e41fab5411a717bae22b2ec55b`
- [`llpolyskeletaldistortion.cpp`](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/llappearance/llpolyskeletaldistortion.cpp) — blob `7d62bb3a04071feff1cf82f5b3f8449f3ded935d`
- [`llavatarjoint.h`](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/llappearance/llavatarjoint.h) — blob `71fe4b61b6c7d93b5686b4ddce41dc44065a4c80`
- [`lljoint.cpp`](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/llcharacter/lljoint.cpp) — blob `405e62a38b75996e6950af8956c40cd3c4fe106b`
- [`lldriverparam.cpp`](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/llappearance/lldriverparam.cpp) — blob `2e933f935714d86a220c2d140cfa54a74367d893`

**Scope:** documentation-only audit update. No UVW C++ source, schema, importer, build configuration, or runtime behavior is changed. No build, CTest, CI, real DAE import, or compatibility tier pass is claimed.
