# Mesh Instance and Node Morph State Design

**Status:** PROPOSED — NOT APPROVED  
**Scope:** glTF/GLB and VRM import representation, shared AvatarAsset data, per-AvatarInstance mutable state  
**Related:** PR #28 (primitive Morph Target import)

## 1. Executive decision

The importer must not flatten glTF Node state into shared Mesh or Morph Target resources.

Adopt three distinct layers:

1. **MeshData** — immutable, shareable primitive geometry.
2. **SceneNodeData / MeshInstanceData** — immutable source-scene hierarchy and each node-to-primitive attachment, stored in AvatarAsset.
3. **RuntimeMeshInstanceState** — mutable Morph weights for each instantiated mesh attachment, owned by AvatarInstance.

A glTF Mesh may contain multiple primitives. Each Node references a Mesh, not an individual primitive. Therefore the import representation creates one MeshInstanceData per (source Node, source Mesh primitive) pair, while all such instances refer to the same imported MeshData primitive resources.

This design preserves sharing and allows two Nodes to reference one Mesh while using different Morph weights.

## 2. Current repository facts (main branch)

The following are direct observations from the current source:

- AvatarAsset stores `meshes`, `skinning`, and `morphTargets`; it has no general imported scene-node hierarchy or mesh-instance collection.
- MeshData is a CPU geometry container. MorphTargetData is bound to one MeshData through `meshIndex` and vertex-order deltas.
- RuntimeMorphState stores one entry per MorphTargetData and indexes it by `morphId`; it has no mesh-instance dimension.
- AvatarInstance owns one RuntimeMorphState, shared AvatarAsset is const.
- GlbVrmImporter iterates `meshes[]` and `primitives[]`, producing one MeshData per primitive. The current importer does not preserve the general glTF Node-to-Mesh attachment graph or ordinary non-joint node transforms.
- The current skeleton extraction reads `skins[0]`; the imported mesh skinning association is not derived from each Node's `skin` property.
- Consequently, storing Node `weights` in MorphTargetData would incorrectly make instance-specific values shared by every Node using that Mesh.

These facts mean that adding only a vector of Node weights to the existing RuntimeMorphState is insufficient: the runtime must first know which mesh instance those weights belong to.

## 3. Target asset model

### 3.1 SceneNodeData

Add a renderer-independent node record to AvatarAsset:

- `sourceNodeIndex: uint32` — original glTF node index; stable within the source asset and never inferred from node name.
- `name: string` — optional display/debug name; names are not identity.
- `parentNodeIndex: optional<uint32>` — source node parent, validated for range, uniqueness and acyclic hierarchy.
- `localTransform: mat4` — exact local transform in the project's documented column-major convention.

Use a matrix as the lossless import representation because glTF permits either TRS or a matrix. Do not silently decompose a matrix into TRS if it contains shear or otherwise cannot be reconstructed within the declared tolerance. Runtime may cache a validated TRS decomposition where possible, but the imported source value remains reproducible.

Node transforms are local to their parent. World transforms are evaluated through the hierarchy; do not bake them into MeshData positions.

### 3.2 MeshInstanceData

Add a separate attachment record:

- `instanceId: uint32` — deterministic asset-local ID, assigned from source Node index and primitive ordinal; never use display name as key.
- `nodeIndex: uint32` — index into SceneNodeData.
- `meshIndex: uint32` — index into AvatarAsset::meshes (one record per imported primitive resource).
- `sourceMeshIndex: uint32` — original glTF `meshes[]` index for diagnostics and traceability.
- `primitiveIndex: uint32` — primitive ordinal within the source Mesh.
- `skinIndex: optional<uint32>` — source skin association, only when the matching skin is represented by the imported asset model.
- `morphTargetIds: vector<string>` — ordered MorphTargetData IDs for this primitive. This preserves the primitive's target order.
- `defaultMorphWeights: vector<float>` — immutable initial weights for this node/primitive attachment.

One source Node referencing a Mesh with N primitives produces N MeshInstanceData records. Two Nodes referencing that same Mesh produce two sets of instance records pointing to the same MeshData indices.

### 3.3 Morph target resources remain shared

MorphTargetData continues to contain only geometry deltas and format-independent metadata:

- no Node index;
- no Node override;
- no per-instance mutable weight;
- no duplicate geometry deltas for each Node reference.

The ordered `morphTargetIds` on MeshInstanceData must correspond one-to-one with that primitive's target order. Import validation must reject mismatched target counts rather than guessing.

## 4. Morph default precedence

For each source Node referencing a source Mesh:

1. Node `weights`, when present, override Mesh `weights`.
2. Otherwise use Mesh `weights`, when present.
3. Otherwise initialize every target weight to 0.

The selected array must have exactly the same number of elements as the target list for every primitive of that Mesh. Every element must be a finite number representable by the runtime float type. Do not clamp to [0, 1]; glTF Morph weights are not normalized slider values.

When multiple primitives belong to one Mesh, the selected weight vector is applied by target ordinal to each primitive's corresponding Morph Target. A missing or extra target on a primitive is a hard import diagnostic.

## 5. Runtime state

Add `RuntimeMeshInstanceState`, owned by AvatarInstance and keyed by `MeshInstanceData::instanceId`.

Each state entry contains:

- immutable reference/ID to the MeshInstanceData record;
- current Morph weights in the same order as `morphTargetIds`;
- reset values copied from `defaultMorphWeights`.

Required API shape (names illustrative until implementation review):

- initialize from a validated AvatarAsset;
- set/get weight by (meshInstanceId, morphId), not morphId alone;
- reset one instance or all instances to asset defaults;
- enumerate read-only weights for frame snapshot construction.

The runtime evaluator must receive the target mesh instance's weight set. It must not apply one node's weights to another node that happens to share the same MeshData.

AvatarFrameState construction must copy or freeze the evaluated per-instance values. Renderer/Physics/Network consumers must not mutate AvatarInstance or shared AvatarAsset.

## 6. Import pipeline

1. Parse and validate all glTF Nodes, parent-child edges, local transforms and scene roots.
2. Preserve all nodes needed by the imported asset, including ordinary transform nodes and joint nodes.
3. Import each source Mesh primitive once into shared MeshData.
4. Import each primitive's Morph Targets once, retaining primitive-local vertex order and target order.
5. For every Node with a `mesh` reference, create one MeshInstanceData per primitive in that source Mesh.
6. Resolve default Morph weights using Node > Mesh > zero precedence.
7. Associate the Node's `skin` only if the referenced skin and its joint/skeleton mapping are represented correctly. Never silently apply `skins[0]` to every skinned primitive.
8. Validate references, hierarchy, target counts, finite transforms and finite weights before publishing AvatarAsset.

Unsupported features must produce explicit diagnostics. Do not silently discard Node transforms, instance weights, skin selection, or Morph target semantics.

## 7. Validation rules

AvatarAssetValidator must verify:

- unique source node indices and instance IDs;
- valid parent references, no self-parenting and no cycles;
- valid MeshInstanceData node and mesh references;
- valid source mesh / primitive provenance;
- each Morph Target ID exists, belongs to the referenced meshIndex, and is unique within the instance target list;
- `morphTargetIds.size() == defaultMorphWeights.size()`;
- finite default weights, without imposing [0, 1];
- target order and target count consistency for every source Mesh's primitives;
- optional skin references are valid and correspond to the node's declared skin.

Import must fail with actionable diagnostics for malformed relationships. It must not publish a partially valid scene graph.

## 8. Required tests

### Asset model and validation
- one node, one mesh, one primitive;
- one node, one mesh, multiple primitives;
- two nodes referencing the same mesh;
- parent-child hierarchy and non-identity local transforms;
- matrix transform round-trip, including a matrix that cannot be losslessly represented as TRS;
- invalid parent, cycle, duplicate source node ID and duplicate instance ID;
- instance target ID belongs to another mesh;
- target/default weight count mismatch.

### Morph semantics
- Node weights override Mesh weights;
- Mesh weights are used when Node weights are absent;
- zero defaults when both are absent;
- negative and greater-than-one finite weights survive import and runtime initialization;
- two nodes sharing one Mesh receive independent weights;
- changing one instance weight does not affect the other instance or AvatarAsset;
- multiple primitives receive the corresponding target ordinal;
- malformed Node weights produce an explicit error.

### Skin association
- Node selects the correct skin;
- two mesh nodes may select different skins when supported;
- unsupported/missing skin associations fail explicitly rather than silently using skins[0].

### Regression
- existing primitive POSITION/NORMAL/TANGENT Morph import tests continue to pass;
- existing AvatarAsset immutability and AvatarInstance isolation tests continue to pass;
- VRM and generic glTF still use the same internal asset/runtime model.

## 9. Migration plan

**M0 — specification and review**
- Approve this data model and identity/transform rules.
- Decide whether SceneNodeData is an AvatarAsset concern or a shared scene-asset module concern.
- Decide how AvatarFrameState exposes per-instance Morph values.

**M1 — asset representation**
- Add SceneNodeData and MeshInstanceData.
- Add builder APIs and validator rules.
- Add focused asset-model tests; do not change importer behavior yet.

**M2 — runtime instance state**
- Add RuntimeMeshInstanceState to AvatarInstance.
- Add per-instance Morph evaluator entry points.
- Preserve legacy APIs only as explicit compatibility wrappers; do not silently guess an instance when multiple instances exist.

**M3 — glTF importer**
- Preserve node graph and local transforms.
- Build shared primitive resources and per-node primitive instances.
- Implement Node > Mesh > zero Morph default precedence.
- Remove the temporary rejection of Node weights only after M1-M3 are integrated and covered by tests.

**M4 — multi-skin and production assets**
- Correctly associate Node skin references and multiple skins.
- Test real VRM and generic GLB assets with repeated Mesh references, multiple primitives and different Node Morph weights.

## 10. Non-goals and constraints

- This proposal does not approve a new Canonical Body or change the canonical rig decision.
- It does not add format-specific runtime branches. glTF/VRM remain import-boundary formats.
- It does not move Morph geometry deltas into runtime instances.
- It does not assume node names are unique.
- It does not claim real VRM/GLB asset acceptance.
- It does not claim implementation, build or test completion.

## 11. Acceptance gate

Do not remove the explicit Node-weight rejection in the importer until:

- the asset model represents all relevant Node-to-primitive instances;
- per-instance Morph state is isolated in AvatarInstance;
- validation and regression tests above are implemented;
- at least one real asset contains two Nodes referencing the same Mesh with different Morph weights and is imported and inspected successfully.

## 12. M0 review addendum (2026-12-08)

This addendum records conformance and integration findings before M1 implementation. The proposal remains **PROPOSED — NOT APPROVED**.

### 12.1 Align with the Phase 1 source contract

The project development document §19.2.1 defines AvatarAsset with skeleton, meshes, skin bindings, morphs, expressions, animations and materials, while AvatarInstance owns mutable pose and morph weights. The current repository's AvatarAsset currently contains meshes, materials, skinning, morphTargets, expressions and appearance; it does not yet contain scene-node or mesh-instance records.

M1 must be additive and must preserve the existing AvatarAsset / AvatarInstance ownership boundary. Do not move geometry deltas or per-instance mutable values into shared resources. Do not create animation, scene, or renderer placeholder modules merely to reserve names.

### 12.2 Separate source indices from internal record indices

The initial draft uses sourceNodeIndex and nodeIndex without fully distinguishing their domains. M1 must use explicit names and types:

- sourceNodeIndex: original index in glTF nodes[], retained for diagnostics and traceability.
- nodeRecordIndex: dense index into the internal SceneNodeData array.
- parentNodeRecordIndex: optional dense internal parent reference; never store a source index in a field documented as an internal array index.
- Preserve source scene membership and selected-scene/root information separately; do not infer active scene membership from node names or array order.

Validation must prove that every internal parent reference is in range, each source node is represented at most once per imported scene graph, every child has at most one parent, and the graph is acyclic. If multiple glTF scenes are supported, define whether the asset stores all scenes or only the selected default scene before implementing the builder.

### 12.3 Use collision-free mesh-instance identity

The draft's uint32 instanceId is described as derived from source node index and primitive ordinal, but no collision-free encoding or range limit is defined.

Prefer a strongly typed asset-local ID assigned deterministically during a validated traversal, while retaining (sourceNodeIndex, primitiveIndex) as the stable source key. If a packed integer is chosen, its bit allocation and maximum supported values must be explicit and tested. Display names are never identity. The ID is asset-local and must not be confused with AvatarInstanceId.

### 12.4 Correct the matrix-transform test against glTF conformance

The initial draft proposes a test matrix that cannot be losslessly represented as TRS. That is not a valid glTF Node matrix: the glTF 2.0 specification requires node.matrix to be decomposable to TRS and explicitly disallows shear/perspective transforms.

M1 should retain a validated local transform representation consistent with the project convention T * R * S, +Y Up, +Z Forward, meters and GLM column-major matrices. It may preserve the original 16 matrix values for diagnostics/round-trip provenance, but it must reject a non-TRS matrix as invalid input rather than treating it as a supported glTF case.

Replace the invalid-matrix test with:
- valid matrix-to-TRS decomposition and recomposition within a declared tolerance;
- rejection of a matrix containing shear or perspective;
- rejection of a Node that supplies matrix together with any TRS property;
- finite-value, quaternion-normalization and zero-scale policy tests.

Reference: Khronos glTF 2.0 §3.5.3, https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html

### 12.5 Skin association and joint hierarchy must be explicit

A MeshInstanceData must resolve the skin declared by its source Node, not merely record an optional source index. The asset model must preserve the selected SkinBinding and the mapping from source skin-joint ordinals to internal JointIndex values.

The skeleton builder must account for non-joint transform nodes between joint nodes. For a joint whose nearest joint ancestor is separated by ordinary transform nodes, the resulting local joint transform must include the complete intervening transform chain in the correct parent space. It must not silently discard those transforms.

M1/M2 may model these relationships without implementing the importer. M3 must either:
- correctly import the node-selected skin, its joint list, skeleton root and inverse-bind matrices; or
- reject unsupported skin configurations with explicit diagnostics.

Never silently use skins[0], skip invalid joint nodes, or publish a partial skeleton after an unresolved parent chain. Validate skin references, joint-node existence, duplicate joints, common-root/scene constraints, inverse-bind accessor count and matrix finiteness.

### 12.6 Node Morph weights are mesh-instance state

The glTF Node weights array applies to the instantiated Morph targets of the Node's referenced Mesh. Validate its count against the source Mesh target count, then apply the ordered values to each primitive's corresponding target ordinal. Validate that the primitives of a Mesh have compatible target counts and order before publishing any instance records.

Precedence remains:
1. Node weights, if present;
2. otherwise Mesh weights, if present;
3. otherwise zero for each target.

All values must be finite and representable as float; do not clamp valid finite glTF values to [0, 1]. The existing per-primitive MorphTargetData::defaultWeight can remain a shared Mesh-level default only when it is identical for all instances. Node overrides must live only in MeshInstanceData::defaultMorphWeights and then in per-AvatarInstance runtime state.

### 12.7 Revised M1 acceptance boundary

M1 is limited to additive data types, builder APIs, validator rules and tests. It must not modify GlbVrmImporter or remove GLB-MORPH-09.

M1 is reviewable only when the following are specified and tested:
- source node index versus dense internal record index;
- scene/root membership policy;
- collision-free asset-local MeshInstance identity;
- parent-before-child hierarchy and cycle/duplicate-parent rejection;
- valid TRS and valid glTF matrix handling;
- MeshInstance-to-MeshData and MeshInstance-to-SkinBinding references;
- primitive target ordering and Node/Mesh/zero default precedence;
- immutable AvatarAsset defaults versus isolated AvatarInstance mutable state.

M2 remains blocked until the M1 model is approved. M3 remains blocked until M1 and M2 pass their tests. The importer must continue rejecting Node weights until M1-M3 are implemented and the real-asset acceptance gate in §11 is met.


### 12.8 SkinBinding mathematical contract (review proposal; not approved)

This section defines the transform-space contract that a future SkinBinding implementation must satisfy. It does not implement skinning or approve M1/M2.

#### 12.8.1 Spaces and notation

Use column vectors and the repository convention: right-handed coordinates, +Y up, +Z forward, meters, column-major GLM storage, and parent-before-child evaluation. Matrix multiplication is written right-to-left on column vectors.

- `L_n`: local transform of scene node `n`.
- `G_n(t)`: global transform of node `n) at time/pose `t`.
- `m`: the scene node that instantiates the skinned mesh.
- `j_k`: the scene node referenced by `skin.joints[k]`.
- `B_k`: inverse bind matrix for skin-joint ordinal `k`.
- `p_mesh`: a bind-space vertex position expressed in the skinned Mesh's local coordinate system.

For a root node, `G_n = L_n`. For a child node `n) with parent `p`, `G_n(t) = G_p(t) * L_n(t)`. Every non-joint intermediary node participates in this product; a deform skeleton may collapse intermediary nodes only by multiplying their complete local-transform chain in order.

#### 12.8.2 Per-joint palette matrix

For a mesh instance bound to a Skin, the joint matrix in Mesh-local coordinates is:

```text
P_k(t) = inverse(G_m(t)) * G_jk(t) * B_k
```

The per-vertex LBS matrix is:

```text
S_v(t) = sum over k ( weight[v,k] * P_k(t) )
p_mesh_deformed(t) = S_v(t) * vec4(p_mesh, 1)
p_world(t) = G_m(t) * p_mesh_deformed(t)
```

This ordering is mandatory: the inverse global transform of the skinned Mesh node converts the joint transform into the Mesh-local space expected by the vertex data; the inverse bind matrix is applied before the base Mesh-node transform. Do not substitute `G_j * B_k * inverse(G_m)` or apply the Mesh-node transform twice.

At bind pose, a valid binding must satisfy, within a declared numeric tolerance:

```text
B_k = inverse(G_jk_bind) * G_m_bind
P_k(bind) = identity
p_world(bind) = G_m_bind * p_mesh
```

This bind-pose identity is a critical invariant, not an optional visual heuristic. A mismatch indicates inconsistent source mesh space, joint global bind transforms, inverse-bind ordering, or coordinate conversion.

#### 12.8.3 SkinBinding data ownership

A future immutable `SkinBindingData` should represent one resolved binding, not per-vertex influences:

- asset-local SkinBinding identity;
- source skin index for provenance;
- resolved Mesh-instance association (or an explicit reusable binding definition plus per-instance reference);
- ordered source joint-node indices;
- ordered source-joint-ordinal to internal deform `JointIndex` mapping;
- resolved skeleton/common-root reference and complete hierarchy transform provenance;
- one inverse-bind matrix per mapped joint ordinal;
- validated matrix convention and bind-pose validation result.

Existing `SkinningData` remains the per-Mesh vertex influence resource: Mesh index, CSR offsets, and `SkinInfluence` entries. Its `SkinInfluence::jointIndex` must be an internal deform-skeleton index, never a Canonical BoneID and never a raw glTF skin-joint ordinal. The importer must resolve `JOINTS_n` values through the selected Node's Skin joint-order mapping before writing this resource.

Do not place inverse-bind matrices in a global SkeletonDefinition: the same deform skeleton can be referenced by different skins/bindings with different mesh bind spaces.

#### 12.8.4 glTF validation requirements

For each referenced Skin:

- `joints` is non-empty, contains valid Node indices, and has no duplicates.
- All joints belong to one valid common node hierarchy root; if `skin.skeleton` exists, it must identify the closest common root or a direct/indirect parent of it, and the required root must belong to the same Scene as the skinned Node.
- `inverseBindMatrices`, when present, references an accessor with FLOAT components and MAT4 type; accessor count is **at least** the number of joints, and the first N matrices correspond in exact `skin.joints` order.
- Every used matrix is finite and has the required affine fourth row `[0, 0, 0, 1]`; reject invalid values rather than silently replacing them.
- When `inverseBindMatrices` is absent, construct one identity matrix per joint, as specified by glTF. Do not treat absence as an error or as an empty binding.
- Each skinned Mesh Node resolves its own `skin` reference. Never infer the binding from `skins[0]`.
- Each `JOINTS_n` / `WEIGHTS_n` set is VEC4; JOINTS components are unsigned byte/short, WEIGHTS are FLOAT or normalized unsigned byte/short; the number of JOINTS and WEIGHTS sets match; all joint ordinals are within the selected Skin's joint list.
- Preserve all influence sets or explicitly reject excess sets. Do not silently discard `JOINTS_1` and later sets.
- Weights are non-negative. A vertex must not contain more than one non-zero influence for the same joint. FLOAT weight sums should be close to 1 within a documented tolerance; normalized integer source sums must meet the glTF encoded-sum rule. Any normalization policy must be explicit and tested, not an undocumented correction.

#### 12.8.5 Transform and runtime requirements

- The mesh-node global transform and joint-node global transforms must be evaluated from the same scene graph and same pose snapshot.
- Non-joint ancestors between a joint and its nearest joint ancestor must contribute to the collapsed deform-joint local transform.
- If a Skin is reused by multiple mesh Nodes, each mesh instance computes its own mesh-node inverse transform in the palette; a shared SkeletonDefinition does not imply a shared final joint palette.
- Singular or non-invertible mesh-node global transforms must fail validation/runtime binding explicitly; never emit NaN/Inf palette matrices.
- Renderer-facing palette data is derived per AvatarFrameState and is immutable to consumers. AvatarAsset owns static binding data; AvatarInstance owns pose and any per-instance binding selection/state.

#### 12.8.6 Required numerical tests

1. Identity bind pose: every `P_k(bind)` is identity within tolerance.
2. Mesh Node has non-identity translation/rotation/scale: verify the inverse mesh global is applied exactly once.
3. Joint under one or more non-joint intermediary nodes: verify global transform equivalence to the full node chain.
4. Two Mesh Nodes share one Skin and Skeleton but have different global transforms: verify their palettes differ only as mathematically required by each mesh-node inverse.
5. Explicit inverse-bind matrices and omitted inverse-bind matrices (identity default).
6. Inverse-bind accessor count greater than joint count: first N used in skin-joint order; extra values are not mis-indexed.
7. Reject non-FLOAT/MAT4 accessor, non-finite matrix, invalid affine row, invalid joint node, duplicate joint node and invalid common-root/scene relationship.
8. Multi-set influences (JOINTS_0/WEIGHTS_0 plus JOINTS_1/WEIGHTS_1), duplicate non-zero joint influence, out-of-range joint ordinal, negative weights and invalid weight sums.
9. CPU reference LBS result compared against the runtime palette path with a declared positional error tolerance.

#### 12.8.7 Normative references

The formulas and input constraints above follow Khronos glTF 2.0 §3.7.3 (Skins, Joint Hierarchy and Skinned Mesh Attributes) and the Skin object definition (§5.28). In particular, glTF defines the joint matrix as `inverse(globalTransform(meshNode)) * globalJointTransform(joint) * inverseBindMatrix`; omitted inverse-bind matrices default to identity; and the inverse-bind accessor count must be greater than or equal to the number of joints.

Reference: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html

### 12.9 Repository gap confirmed against current source

The current repository's `SkinningData` contains only `meshIndex`, resource identity, CSR vertex-influence offsets and `SkinInfluence` entries. It does not contain per-Skin inverse-bind matrices, source skin-joint ordering, Skin identity, mesh-node binding or common-root provenance. `AvatarAsset` has a separate `BindPose` and deform `SkeletonDefinition`, but that does not by itself represent the glTF Skin-to-mesh binding relationship described above.

Therefore:
- do not overload `SkinningData` with source Skin semantics;
- do not assume the existing `BindPose` is equivalent to glTF `inverseBindMatrices` without a verified mapping and bind-pose identity test;
- keep the current importer rejection for explicit inverse-bind matrices and Node skin selection until the data model and tests are approved and implemented;
- do not claim skinning correctness based only on successful parsing of JOINTS/WEIGHTS accessors.


### 12.10 Existing BindPose boundary: skeleton inverse bind is not a glTF Skin binding

A source-level review of `BindPose`, `SkeletonDefinition`, `PoseBuffer`, `SkinningData` and `AvatarAssetValidator` confirms the following current behavior:

- `SkeletonDefinition` stores an ordered deform-joint hierarchy: each `JointDefinition` has a name, a parent `JointIndex`, and a local TRS bind transform. It does not retain source glTF Node indices, ordinary scene nodes, scene membership, Mesh Node association or source Skin identity.
- `BindPose::buildFromSkeleton` computes each joint model-bind matrix by multiplying only the represented deform-joint parent chain, then stores `inverse(modelBindMatrix)` as its inverse-bind matrix.
- `PoseBuffer::computeSkinMatrices` computes `currentJointModelMatrix * BindPose.inverseBindMatrix`. It has no mesh-node global transform input and cannot compute a distinct palette for two Mesh Nodes that share a skeleton but have different global transforms.
- `AvatarAsset` contains one `BindPose` for its one `deformSkeleton`, plus a vector of mesh-indexed `SkinningData`. The validator checks BindPose validity/joint-count equality and validates vertex influences against the skeleton joint count; it does not validate any Skin-to-Mesh-Node binding or inverse-bind relationship.
- `CanonicalReferencePose` is a separate semantic/retargeting reference pose. It must remain distinct from both the deform skeleton's bind pose and each glTF Skin's inverse-bind data.

Consequently, the current `BindPose` matrix is `inverse(G_joint_bind)` in the deform-skeleton coordinate space. A glTF Skin's matrix is `inverse(G_joint_bind) * G_mesh_bind` (using the source mesh-node bind transform). These are equivalent only under the special case `G_mesh_bind = identity`. Treating them as universally interchangeable is incorrect.

#### 12.10.1 Required ownership boundary

Keep three levels distinct:

1. `SkeletonDefinition`: normalized deform-joint topology and local bind transforms. It must not become a second copy of the complete glTF scene graph.
2. `BindPose`: the internal skeleton reference pose and its derived skeleton-space matrices. Preserve this as the common deform-skeleton reference; do not overload it with per-Mesh or per-source-Skin data.
3. `SkinBindingData`: immutable source-Skin binding data: source Skin identity, ordered source joint-node provenance, source-joint-ordinal to internal JointIndex mapping, and one resolved inverse-bind matrix per joint ordinal. If the source accessor is omitted, the binding contains identity matrices per glTF rules.

A `MeshInstanceData` references a `SkinBindingData` and carries its own source Mesh/primitive and source Node association. The palette coordinate space must be explicit. With a mesh-local palette, each Mesh Instance factors in its own `inverse(G_meshNode)`; with a world-space palette `G_joint * IBM`, the same Skin/joint-pose palette may be shared across instances. In either representation, glTF requires the skinned Mesh Node's own transform to cancel from the final deformation result. If one Skin is reused by multiple Nodes, they share immutable SkinBindingData; palette duplication is an implementation choice determined by the selected coordinate space, not a universal requirement.

#### 12.10.2 Non-joint intermediary transforms

The current `SkeletonDefinition` can represent only direct deform-joint parent relationships. It cannot by itself preserve ordinary glTF transform nodes between joints. An importer must either retain the source scene-node graph and evaluate it, or collapse every intermediary local transform into the correct normalized deform-joint local transform while preserving exact matrix equivalence and provenance. Dropping the transforms or silently promoting the child joint to a root is invalid.

The current GLB importer source on `main` builds parent links only when a joint's immediate parent is also in `skin.joints`; otherwise it assigns the joint as a root. The PR #31 branch adds fail-closed guards for the known unsupported non-joint-parent case, so the intended behavior there is rejection rather than pretending this is implemented.

#### 12.10.3 Runtime matrix contract

For each Mesh Instance (q) referencing SkinBinding (s), evaluate:

```text
Palette[q][k] = inverse(G_meshNode[q]) * G_joint[k] * SkinBinding[s].inverseBindMatrices[k]
```

The existing `PoseBuffer::computeSkinMatrices(BindPose)` is a skeleton-space convenience path and must not be treated as this full mesh-instance palette API. A future API should receive or resolve both the immutable SkinBinding and the evaluated Mesh Node global transform, and produce immutable per-Mesh-Instance palette data in the frame snapshot.

For positions use the palette in Mesh-local space and apply the Mesh Node global transform exactly once. For normals/tangents, define the correct inverse-transpose/orthonormalization policy for the final deformation path, particularly under non-uniform scale; do not apply the position matrix blindly to normals.

#### 12.10.4 Required acceptance tests

- Existing BindPose inverse/model identity tests continue to pass for the skeleton-space contract.
- A non-identity Mesh Node bind transform produces a source glTF inverse-bind matrix different from `inverse(G_joint_bind)`, and the full palette still yields identity at bind pose.
- Two Mesh Nodes sharing one Skin and one Skeleton verify the glTF Mesh Node transform-cancellation rule. A mesh-local implementation produces per-instance palettes; a world-space implementation may share the joint palette. The final world-space result must match the shared `G_joint * IBM` reference.
- The source Skin joint order is mapped correctly even when it differs from internal SkeletonDefinition order.
- Non-joint intermediary transforms are preserved by the full source-node chain or the asset is rejected.
- Asset validation rejects missing/mismatched SkinBinding references, wrong IBM count/order, non-finite/singular transforms and invalid joint mapping.
- CanonicalReferencePose changes do not mutate BindPose or SkinBindingData.

This is a design boundary only. No source code or runtime behavior was changed by this addendum.


### 12.11 SkinBinding mathematical acceptance test specification (review proposal; not approved)

This section turns the transform contract in §12.8–§12.10 into a deterministic numerical test plan. It is a test specification only: it does not add implementation, change importer acceptance, or authorize M1.

#### 12.11.1 Reference arithmetic and tolerances

The independent CPU oracle and production path must use the same declared convention: column vectors, column-major matrix storage, right-handed coordinates, +Y up, +Z forward, meters, and local composition T * R * S. Hierarchy globals are evaluated parent-first as G_child = G_parent * L_child.

Use these acceptance thresholds for the initial FLOAT32 implementation:

| Quantity | Acceptance threshold | Purpose |
|---|---:|---|
| Matrix identity / recomposition | maximum absolute element error ≤ 1e-5 | Detect order, decomposition and bind-matrix errors |
| Bind-pose vertex position | Euclidean world-space error ≤ 0.0005 m | Meet the project's 0.5 mm joint/geometry accuracy gate |
| Runtime palette vs independent CPU oracle | Euclidean vertex-position error ≤ 1e-5 m on deterministic fixtures | Detect divergent palette/evaluation paths |
| Normal direction | angular difference ≤ 0.1° | Detect incorrect normal-space handling |
| Normal length after normalization | absolute length error ≤ 1e-5 | Detect normalization errors |

All compared outputs must also be finite. Tests must report maximum error and the failing vertex/joint/instance, not only pass/fail. These are project acceptance tolerances, not tolerances stated by the glTF specification. If a target platform cannot meet them, any change requires a recorded precision analysis and explicit review; tests must not be weakened silently.

#### 12.11.2 Deterministic transform fixtures

Use small, hand-computable fixtures rather than relying only on imported production assets:

**Fixture A — non-identity Mesh Node bind transform**

- Mesh Node bind global: G_m_bind = T(2, 0, 0) * Rz(90°) * S(2, 1, 0.5).
- Joint bind global: G_j_bind = T(2, 1, 0) * Rz(30°).
- Define the source inverse bind matrix from the contract: B = inverse(G_j_bind) * G_m_bind.
- At bind pose compute P = inverse(G_m_bind) * G_j_bind * B; assert matrix identity within 1e-5.
- Test at least three non-collinear mesh-local vertices and assert world-space output equals G_m_bind * p_mesh within 0.0005 m.
- Add a negative control that deliberately omits inverse(G_m_bind) or applies G_m_bind twice; the fixture must demonstrate that these incorrect paths fail.

**Fixture B — one Skin reused by two Mesh Nodes**

- Both Mesh Nodes reference the same immutable SkinBinding and SkeletonDefinition and share the same bind-space global transform when the inverse-bind matrices are authored.
- At a later pose, apply different Mesh Node global transforms to the two instances while keeping the evaluated joint globals common.
- Compute P_a[k] and P_b[k] independently using each instance's own inverse(G_meshNode).
- Assert the palettes differ where the two Mesh Node transforms require them to differ; assert each instance's deformed world-space result matches its own CPU oracle.
- Assert changing one instance's transform or pose state does not mutate the shared SkinBinding, SkeletonDefinition, or the other instance's state.
- Do not construct a contradictory fixture that expects one shared inverse-bind set to produce identity bind palettes for two different Mesh Node bind spaces. The shared-Skin test must distinguish common bind space from later per-instance transforms.

**Fixture C — source Skin joint order differs from internal skeleton order**

- Internal deform skeleton order: [joint_A, joint_B].
- Source skin.joints order: [joint_B, joint_A].
- Required source-ordinal mapping: [1, 0].
- Use asymmetric joint transforms and asymmetric per-vertex weights so swapping the mapping changes the result observably.
- Assert JOINTS_0 ordinals resolve through the source-Skin mapping before internal JointIndex values are stored; compare final positions with the oracle.

**Fixture D — non-joint intermediary node chain**

- Construct root -> ordinary_parent -> ordinary_intermediary -> joint, with a non-identity translation, rotation and non-uniform scale on at least one ordinary node.
- Evaluate the full scene-node global transform and compare it with the normalized deform-joint representation.
- If the implementation collapses intermediary nodes, assert the collapsed local transform reproduces the full chain's joint global matrix within 1e-5.
- If provenance or transform equivalence cannot be preserved, asset construction must fail with a diagnostic; promoting the joint to a root is not an acceptable passing result.

#### 12.11.3 Influence and LBS oracle fixture

Build a CPU reference evaluator independent of the runtime palette implementation:

1. Resolve each source joint ordinal through the selected SkinBinding mapping.
2. Build each mesh-instance palette as inverse(G_meshNode) * G_joint * IBM.
3. For each vertex, accumulate all supported influence sets in the declared order: S_v = sum(weight * P_joint).
4. Compute mesh-local deformed position p' = S_v * vec4(p, 1) and world position G_meshNode * p'.
5. Compare the runtime output against this independently computed result.

The fixture must include at least two influence sets (JOINTS_0/WEIGHTS_0 and JOINTS_1/WEIGHTS_1), at least one vertex influenced by joints from both sets, non-uniform weights, and more than one vertex. Include negative tests for out-of-range joint ordinals, mismatched JOINTS/WEIGHTS set counts, negative/non-finite weights, duplicate non-zero influence for the same joint, and invalid weight sums. Unsupported additional influence sets must be rejected explicitly rather than silently discarded.

#### 12.11.4 Non-uniform-scale normal and tangent fixture

Position correctness does not prove normal correctness. Add a fixture with non-uniform scale and a non-axis-aligned surface normal so that applying the position matrix directly to the normal produces a measurably different answer.

For the LBS affine matrix accumulated for a vertex, let A = mat3(S_v). The reference normal is:

n' = normalize(transpose(inverse(A)) * n).

The reference tangent is transformed by A, projected onto the plane orthogonal to n', and normalized:

t' = normalize(A * t - n' * dot(n', A * t)).

For a non-singular A, update tangent handedness as w' = w * sign(det(A)); include both orientation-preserving and orientation-reversing fixtures. Define near-singularity using singular values: reject or explicitly diagnose when sigma_min <= 1e-6 * max(1, sigma_max), rather than attempting an unstable inverse or emitting NaN/Inf. Compare normal direction within 0.1°, and verify the final tangent is orthogonal to the final normal within 1e-5.

This oracle defines the initial LBS normal/tangent contract only. DQS, normal-map tangent-space conventions and renderer-specific approximations require separate tests and must not be inferred from this fixture.

#### 12.11.5 BindPose and CanonicalReferencePose isolation

- Preserve the existing skeleton-space BindPose tests independently from source glTF SkinBinding tests.
- Verify CanonicalReferencePose edits do not alter BindPose, SkinBinding inverse-bind matrices, source joint-order mapping, or any AvatarAsset geometry.
- Verify two Mesh Instances can share immutable SkinBinding data while their runtime palettes remain distinct.
- Verify AvatarFrameState exposes immutable per-instance palette data and no consumer can mutate AvatarAsset or AvatarInstance through the snapshot.

#### 12.11.6 Required test report

The acceptance report must include:

- fixture identifier and exact transform/weight inputs;
- matrix convention and numeric precision used;
- maximum matrix, vertex-position and normal-angle errors;
- source Skin ordinal to internal JointIndex mapping;
- mesh-instance identity for each reported palette;
- explicit pass/fail result for each negative case;
- compiler, build configuration and test command;
- confirmation that no test depends on a real asset unless the asset and its license/source are identified.

Passing these synthetic tests is necessary but not sufficient for production acceptance. The later importer gate still requires real glTF/GLB/VRM assets, including a real repeated-Mesh/two-Node case, and complete diagnostics. No such implementation, build, test execution or real-asset acceptance is claimed by this specification.

**Status: PROPOSED — NOT APPROVED.** M1 remains blocked pending explicit architecture approval.


### 12.12 Khronos glTF skinned Mesh Node transform conformance correction (2026-12-08)

This section supersedes earlier wording in §§12.10–12.11 that could be read as requiring every Mesh Instance reusing a Skin to have an Identity mesh-local palette at bind pose, or as requiring per-MeshInstance palette storage in every implementation.

Khronos glTF 2.0 §3.7.3.2 normatively states that only joint transforms are applied to a skinned mesh and that the transform of the skinned Mesh Node MUST be ignored. The glTF 2.0 Quick Reference Guide gives the mesh-local factorization:

```text
P_k(t) = inverse(G_meshNode(t)) * G_joint_k(t) * IBM_k
p_world = G_meshNode(t) * sum_i(weight_i * P_ji(t) * p_mesh)
```

The Mesh Node transform cancels from the final world-space deformation. The equivalent world-space palette is:

```text
W_k(t) = G_joint_k(t) * IBM_k
p_world = sum_i(weight_i * W_ji(t) * p_mesh)
```

Therefore:

1. SkinBindingData remains immutable and source-Skin-specific.
2. The runtime must declare whether its palette is mesh-local or world-space.
3. Per-MeshInstance palette computation is needed only for the mesh-local representation. A world-space palette can be shared by instances that reference the same Skin and evaluated joint pose.
4. Do not require Identity mesh-local palettes for every Node that reuses the same Skin with a different bind transform. The IBM set is authored for its source bind space; other instances can have non-Identity local palettes while producing the same final world-space result after Mesh Node transform cancellation.
5. The independent CPU oracle must implement both representations and assert their final world-space positions agree.
6. Morph weights and other mutable per-instance appearance state remain per Mesh Instance; this correction does not change that requirement.

The previous fixture requirement that two different Mesh Node bind transforms both yield Identity palettes is invalid and is withdrawn. The shared-Skin fixture must instead test transform cancellation and final world-space equivalence.

Source: Khronos glTF 2.0 Specification §§3.7.3.1–3.7.3.3 and 3.7.4; Khronos glTF 2.0 Quick Reference Guide, “Computing the skinning matrix”.

**Status remains PROPOSED — NOT APPROVED.**
