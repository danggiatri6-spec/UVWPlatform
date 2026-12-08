# SkinBinding Runtime Data Model Proposal

**Status: PROPOSED — NOT APPROVED**

**Scope:** architecture/data-model proposal only. This document does not authorize Runtime M1 implementation, importer behavior changes, or removal of fail-closed diagnostics.

## 1. Problem statement

The current asset/runtime model cannot faithfully represent the general glTF skinning relationship:

- AvatarAsset has one deformSkeleton, one bindPose, and vectors of MeshData and SkinningData.
- SkinningData identifies a meshIndex and stores per-vertex influences as internal JointIndex values. It does not identify a source Skin binding or preserve source joint ordinals.
- PoseBuffer owns one model-matrix array and one skin-matrix array indexed by deform-skeleton JointIndex.
- SkeletonDefinition represents only deform joints and their joint-to-joint parent relationships.
- The importer currently rejects Node skin associations, explicit inverse bind matrices, and non-joint intermediary transforms instead of silently dropping them.

These constraints mean the current model cannot express multiple source Skin definitions, per-Skin inverse bind matrices, Mesh Node to Skin associations, or the full transform chain through ordinary non-joint scene nodes.

## 2. Design goals

1. Preserve the full source scene-node transform hierarchy required to evaluate joint global transforms.
2. Preserve each Skin's ordered joint list and its own inverse-bind matrices.
3. Represent Mesh Node instances separately from shared mesh geometry.
4. Keep mutable morph weights and other per-instance appearance state out of immutable shared asset data.
5. Normalize all imported formats into one internal model; no glTF/VRM-specific runtime branch.
6. Keep SkeletonDefinition as the deform-joint projection used by semantic rigging and retargeting, not as a lossy replacement for the complete scene graph.
7. Fail closed when a required transform, joint mapping, accessor, or binding cannot be represented.
8. Retain current importer rejection diagnostics until the complete model, runtime evaluation, and conformance tests are implemented and accepted.

## 3. Proposed immutable asset data

Names below are conceptual; exact C++ types and ABI are not approved.

### 3.1 SceneGraphDefinition

A compact, parent-before-child hierarchy of all nodes needed by imported scene instances, not only deform joints.

Conceptual fields:

- SceneNodeIndex: dense internal node index.
- parentNodeIndex: invalid for roots; otherwise strictly less than this node index.
- localBindMatrix: exact 4x4 local bind transform in the platform's column-vector convention.
- optional node name and source provenance for diagnostics.
- optional links to a deform JointIndex when this scene node is a deform joint.
- explicit scene definitions/root-node membership for each supported scene; the selected/default scene must not be inferred by treating every node as a root.
- source node indices retained only as provenance/diagnostic identifiers, not as runtime array indices.

The scene graph must retain ordinary non-joint intermediary nodes. Do not promote a child joint to the nearest joint ancestor and discard the intervening transforms.

A matrix representation is intentional: a product of valid local TRS transforms can produce a global matrix that is not representable as a single TRS without shear. Do not force a lossy decomposition when collapsing intermediary nodes.

If animation support is added, per-instance node-local pose overrides must preserve the same hierarchy and evaluate globals in parent-before-child order. The exact animation-channel representation is a separate decision.

### 3.2 SkinBindingData

One immutable record per source Skin definition:

- SkinBindingIndex: dense internal binding index.
- ordered jointNodeIndices: scene-node indices in the source Skin joint order.
- ordered jointToDeformJoint: mapping from each Skin ordinal to internal deform JointIndex.
- ordered inverseBindMatrices: one matrix per Skin joint ordinal.
- optional skeleton-root provenance and source diagnostics.

The ordered arrays must have identical lengths after import normalization. The source inverse-bind-matrix accessor must contain at least the number of Skin joints; the importer consumes the entries corresponding to the ordered joint list and validates all required entries. Extra accessor entries must not shift or reorder the Skin joint mapping. The Skin ordinal is not interchangeable with JointIndex.

If a source joint cannot be mapped to exactly one deform joint, reject the binding with a diagnostic. Do not skip it, reorder it without preserving a mapping, or publish a partial binding.

An omitted source inverse-bind-matrix array uses the format-defined identity default. An explicitly supplied array must be validated for accessor type, component type, count, finite values, and the runtime's approved matrix validity policy. Do not conflate omission with a malformed explicit array.

### 3.3 MeshInstanceData

One record per instantiated mesh-bearing scene node:

- meshIndex: shared immutable geometry reference.
- sceneNodeIndex: node carrying the mesh instance.
- optional skinBindingIndex: selected binding, absent only for an unskinned mesh.
- source primitive/submesh association where needed to preserve per-primitive attributes and materials.
- immutable default morph weights and morph-target ordering associated with this instance.

The same MeshData may be referenced by multiple MeshInstanceData records. A SkinBinding may be shared by multiple instances. Do not duplicate geometry merely because a mesh is instanced more than once.

### 3.4 SkinningData and vertex influence representation

The current SkinInfluence::jointIndex field is already an internal JointIndex. That is insufficient when the source JOINTS values are ordinals into the selected Skin's ordered joint list.

The proposal is to distinguish a SkinJointOrdinal from JointIndex at the asset boundary. Store the vertex's influence ordinal without pretending it is already a skeleton index. The selected MeshInstanceData::skinBindingIndex resolves that ordinal through SkinBindingData::jointToDeformJoint.

If the same geometry is instanced with different Skin bindings, the same vertex ordinal data can be interpreted against each selected binding without corrupting or duplicating shared geometry.

This is a proposed data-model change, not a statement that current SkinningData already behaves this way.

## 4. Runtime evaluation contract

The complete scene-node hierarchy must be evaluated for each AvatarInstance whenever node transforms can change.

Let G_n(t) be the current global transform of scene node n. Let J_s[k] be the scene-node index for ordinal k in SkinBinding s. Let M_s[k] be the inverse-bind matrix stored at the same ordinal.

The world-space skin palette for binding s is:

W_s[k](t) = G_{J_s[k]}(t) * M_s[k]

For a vertex with Skin ordinal influences k and weights w, the deformed position in avatar/model world space is:

p'(t) = sum_k w_k * W_s[k](t) * p

The engine's avatar/entity world transform is applied outside this avatar-local deformation result.

An equivalent mesh-local factorization may be used:

P_{s,m}[k](t) = inverse(G_m(t)) * G_{J_s[k]}(t) * M_s[k]

followed by the Mesh Node transform exactly once. For a glTF skinned Mesh Node, the final result is invariant to that node transform because the local factor and outer transform cancel. Do not apply the Mesh Node transform twice.

The shared world-space palette W_s is valid for multiple Mesh Instances using the same SkinBinding and same pose. A mesh-local palette may instead be computed per instance. The architecture must not mandate one representation as universally required.

Different SkinBindings over the same deform skeleton may have different inverse-bind matrices and therefore require distinct palettes. A single PoseBuffer::_skinMatrices array indexed only by JointIndex is not, by itself, a complete representation for arbitrary multiple SkinBindings.

## 5. Transform hierarchy and deform skeleton are distinct

SkeletonDefinition remains a joint-only semantic/deformation structure. It is not the complete source scene graph.

The scene graph provides the exact global transform of every relevant joint node, including transforms contributed by non-joint ancestors. A mapping connects scene nodes to deform joints.

Do not collapse ordinary intermediary nodes into a single Transform unless the combined matrix is proven representable without loss and the full animation semantics are preserved. Non-uniform scale combined with rotation can create shear in the accumulated matrix even when each local node transform is valid TRS.

The runtime may derive joint model matrices from scene-node globals, but the source of truth for imported hierarchy evaluation remains the full scene graph.

## 6. Instance state separation

Immutable shared AvatarAsset data:

- scene graph topology and local bind matrices;
- SkinBinding joint order, mappings, and inverse-bind matrices;
- shared geometry and vertex influence ordinals;
- MeshInstance references and default values.

Mutable AvatarInstance data:

- per-node local pose overrides and evaluated scene-node globals;
- per-instance morph weights for each Mesh Instance;
- per-instance appearance and attachment state;
- cached palette data, keyed by SkinBinding and pose generation.

A shared asset must never be mutated when one world instance changes its pose or morph values.

## 7. Validation requirements

AvatarAssetValidator should eventually validate:

1. Scene node parent indices are parent-before-child, in range, acyclic, and roots are well-defined; scene membership and selected-scene roots are explicit.
2. Every MeshInstance references an existing mesh and scene node.
3. A skinned MeshInstance references an existing SkinBinding.
4. Every SkinBinding has non-empty, equal-length joint-node, deform-joint mapping, and IBM arrays.
5. Joint scene-node references and deform-joint mappings are in range and one-to-one where required.
6. Each mapped deform joint corresponds to the intended scene node; duplicate or ambiguous mappings fail.
7. All IBM elements are finite and each matrix meets the selected invertibility/validity policy.
8. Every vertex SkinJointOrdinal is in range for every SkinBinding that can consume that geometry.
9. Every vertex influence list is well-formed, non-negative, and normalized according to the documented policy.
10. A MeshInstance with no SkinBinding cannot consume skin influences.
11. Mesh Node and joint transforms are evaluated in a single documented coordinate space.
12. Missing optional nodes are diagnosed; missing required joint bindings fail without publishing partial assets.

Diagnostics must identify the mesh instance, SkinBinding, source ordinal, and relevant node where possible.

## 8. Required acceptance tests

- SB-01 Reference bind: non-identity reference Mesh Node; reference-space palette is identity within the approved tolerance.
- SB-02 Shared Skin: two Mesh Nodes share one Mesh and Skin but have different transforms; final world-space deformed positions match the shared world-palette result.
- SB-03 Joint order: Skin joint order differs from internal deform-joint order; vertex ordinals resolve to the correct joints.
- SB-04 Intermediate node: a non-joint helper transform between deform joints contributes to current joint global transforms.
- SB-05 Multiple bindings: two SkinBindings share one deform skeleton but have different IBM arrays; palettes remain distinct and correct.
- SB-06 Instance isolation: two AvatarInstances sharing one AvatarAsset can change pose and morph weights independently.
- SB-07 Morph instance state: two MeshInstances sharing geometry can use different morph weights without mutating shared defaults.
- SB-08 Matrix precision: non-uniform scale and rotation are preserved through the hierarchy without lossy TRS collapse.
- SB-09 Invalid mapping: out-of-range, duplicate, missing, or ambiguous joint mappings fail closed.
- SB-10 Import parity: equivalent VRM, glTF, and supported native source fixtures produce equivalent internal scene graph, SkinBinding, and deformation results.

Every numerical test must use an independent CPU oracle. Production matrix helpers alone cannot define the expected result.

## 9. Migration strategy proposal

1. Approve or reject this data model before code changes.
2. Add immutable asset types and validator tests without changing importer acceptance.
3. Add per-instance scene-node pose storage and global evaluation.
4. Add SkinBinding palette evaluation and multi-binding tests.
5. Adapt the GLB importer to build the complete model and diagnostics.
6. Only then reconsider the existing fail-closed Skin diagnostics.
7. Run the same conformance suite for glTF, VRM, and other supported import adapters.

No stage may silently fall back to skins[0], identity IBM for an explicitly malformed accessor, skipped joint nodes, or a partial skeleton.

## 10. Explicit non-goals

- This proposal does not select a Canonical Body or Canonical Rig.
- It does not authorize changes to existing BoneIDs.
- It does not define a new animation system or retargeting policy.
- It does not prescribe GPU palette packing or influence-count compression.
- It does not approve a runtime API or ABI.
- It does not claim current PR #31 can import the fixture from PR #37.

## 11. Current implementation facts and evidence

The proposal is based on the current main source definitions:

- source/avatar_asset/include/uvw/asset/AvatarAsset.hpp
- source/avatar_asset/include/uvw/asset/SkinningData.hpp
- source/avatar_asset/include/uvw/asset/MeshData.hpp
- source/avatar_asset/src/AvatarAssetValidator.cpp
- source/avatar_core/include/uvw/avatar/SkeletonDefinition.hpp
- source/avatar_core/include/uvw/avatar/BindPose.hpp
- source/avatar_core/include/uvw/avatar/PoseBuffer.hpp
- source/avatar_core/src/PoseBuffer.cpp
- source/avatar_import/include/uvw/import/AvatarAssetBuilder.hpp
- source/avatar_import/src/AvatarAssetBuilder.cpp

This document records an architecture proposal only. It must not be treated as an approved implementation contract until explicitly reviewed and accepted.
