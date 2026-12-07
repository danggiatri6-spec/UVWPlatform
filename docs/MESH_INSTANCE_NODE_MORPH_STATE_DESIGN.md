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
