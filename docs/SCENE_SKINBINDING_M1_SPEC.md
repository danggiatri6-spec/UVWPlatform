# Scene Graph, Mesh Instance and SkinBinding M1 Specification

**Status: PROPOSED — NOT APPROVED**  
**Depends on:** PR #29 — Mesh Instance and Node Morph State Design (M0)  
**Scope:** immutable AvatarAsset representation and validation contract only  
**Non-goals:** production importer implementation, runtime pose evaluation, animation, renderer palette implementation, and removal of any fail-closed importer diagnostic

## 1. Purpose and architectural boundary

This document defines the minimum asset model needed to represent normalized scene nodes, primitive geometry instances, and source-Skin binding without losing source relationships absent from the current AvatarAsset.

It is a design proposal layered on PR #29. It does not authorize implementation until the M0 decisions in PR #29 are approved.

The model preserves the project's single-Avatar-System rule:

- External formats are decoded only at importer boundaries.
- Runtime consumes normalized internal data and never branches on VRM, glTF, SL/Bento, or Overte format identity.
- AvatarAsset remains immutable and shareable.
- AvatarInstance owns mutable per-world-instance state.
- AvatarFrameState is a read-only evaluated snapshot; this M1 proposal does not implement that runtime layer.
- SkeletonDefinition remains the deform-joint topology. It must not become a second copy of the complete source scene graph.
- BindPose, CanonicalReferencePose, and per-source-Skin inverse-bind data remain separate concepts.

The uploaded platform development document establishes the three-layer lifecycle model and requires the same internal Avatar representation for all imported formats (Chapter 18 §18.1 and §18.3, printed pages 27–29). It defines Phase 1 as Core, Skeleton, Import Infrastructure and avatar-inspector, with real format adapters deferred to Phase 1.5 (Chapter 19 §19.1 and §19.4, printed pages 62 and 66).

## 2. Current implementation gap

Current integration-branch source inspection confirms:

- AvatarAsset contains one deformSkeleton, one bindPose, primitive meshes, and a vector of SkinningData.
- SkeletonDefinition contains ordered deform joints and a name lookup; it has no ordinary scene nodes.
- MeshData contains primitive geometry but no source Node instance identity.
- SkinningData contains meshIndex, CSR offsets, and influences expressed directly as internal JointIndex.
- AvatarAssetValidator validates geometry, CSR layout and joint ranges, but cannot validate source Skin identity, source joint order, inverse-bind matrices, or Node-to-MeshInstance relationships.
- AvatarAssetBuilder derives one skeleton-space BindPose from SkeletonDefinition; it does not import source Skin inverse-bind matrices.

The PR #31 importer has conservative guards for unsupported cases. In particular, GLB-SKIN-11 rejects a Node with a skin property. These guards must remain until the relationships specified here are represented and covered by production-importer tests.

## 3. Index and identity rules

### 3.1 Separate source indices from internal dense indices

Never use one integer type for both source-format indices and internal array positions.

Proposed strong index types:

| Type | Meaning | Scope |
|---|---|---|
| SourceNodeIndex | Node index in imported source document | Import provenance only |
| SourceMeshIndex | Mesh index in source document | Import provenance only |
| SourceSkinIndex | Skin index in source document | Import provenance only |
| SourceSceneIndex | Scene index in source document | Import provenance only |
| SourcePrimitiveIndex | Primitive ordinal within source Mesh | Import provenance only |
| NodeRecordIndex | Dense index into AvatarAsset::sceneNodes | One AvatarAsset |
| SceneIndex | Dense index into AvatarAsset::scenes | One AvatarAsset |
| SkinBindingIndex | Dense index into AvatarAsset::skinBindings | One AvatarAsset |
| MeshInstanceIndex | Dense index into AvatarAsset::meshInstances | One AvatarAsset |
| MeshIndex | Dense index into AvatarAsset::meshes | One AvatarAsset |
| SkinJointIndex | Ordinal in one SkinBindingData::jointIndices array | One SkinBinding |

Each type must be a distinct C++ wrapper, not an alias to uint32_t. Each wrapper has an explicit invalid sentinel and checked construction/conversion. No bit-packing of two 32-bit indices into one integer is permitted.

Dense indices are stable only within one immutable AvatarAsset version. They are not global IDs and must not be persisted as cross-version identity. The pair (AvatarInstance identity, MeshInstanceIndex) identifies a mesh instance inside a live Avatar instance.

Source indices are retained as provenance and diagnostics fields. Runtime algorithms use internal dense indices and normalized semantic identifiers, not source indices or source-format strings.

### 3.2 Required index invariants

- Every internal dense index is in range before dereference.
- Every source index is unique in its own source object domain.
- A SourcePrimitiveIndex is meaningful only together with its SourceMeshIndex.
- A SkinJointIndex is meaningful only together with the exact SkinBindingIndex selected by a MeshInstanceData.
- A JointIndex is meaningful only within the one deformSkeleton owned by the AvatarAsset.
- No implicit cast between any of these index domains is allowed.

## 4. Immutable asset records

The following is a normative shape proposal. Names may be adjusted during implementation review, but ownership and semantics must not change without a recorded architecture decision.

### 4.1 SceneNodeData

SceneNodeData represents one normalized transform node in the source scene graph, whether or not that node is a deform joint.

Required fields:

- SourceNodeIndex sourceNodeIndex — provenance identity.
- std::string name — diagnostic/editor label only; never runtime identity.
- NodeRecordIndex parentNodeRecordIndex — invalid for a root.
- std::vector<NodeRecordIndex> childNodeRecordIndices — normalized child adjacency.
- Transform localTransform — validated local TRS, composed as T * R * S.
- NodeTransformSource transformSource — TRS or Matrix, retained for diagnostics.
- Optional extension/provenance data, never consulted by the core evaluator.

A source matrix must be decoded as a column-major glTF matrix, converted to the supported Transform, and recomposed for a tolerance check. Reject matrix/TRS coexistence, perspective, shear, non-finite values, non-decomposable transforms, invalid rotations, and singular/near-zero scale according to the agreed numeric threshold. Do not silently replace an unsupported matrix with identity.

The scene graph preserves ordinary intermediary nodes. It must not drop a helper node or promote its child joint to a root merely because the helper is not itself a deform joint.

### 4.2 SceneDefinition

SceneDefinition contains:

- SourceSceneIndex sourceSceneIndex.
- std::string name for diagnostics.
- std::vector<NodeRecordIndex> rootNodeRecordIndices.

AvatarAsset stores all imported scene definitions and an optional defaultSceneIndex. If the source document has no default scene, the importer must follow a documented deterministic selection policy; it must not silently choose an arbitrary root. Nodes not reachable from a selected scene must not be mistaken for active instances.

A source Node may be reachable from more than one Scene. The node record is shared; scene membership is represented by Scene root lists and graph reachability, not by duplicating the node record.

### 4.3 SkinBindingData

There is one immutable SkinBindingData per source Skin object.

Required fields:

- SourceSkinIndex sourceSkinIndex — provenance only.
- std::vector<NodeRecordIndex> jointNodeRecordIndices — source Skin joint Nodes in exact source order.
- std::vector<JointIndex> jointIndices — one internal deform-skeleton JointIndex for each source joint ordinal, same order and same length.
- std::vector<glm::mat4> inverseBindMatrices — one matrix per source joint ordinal, same order and same length.
- Optional NodeRecordIndex skeletonRootNodeRecordIndex — populated when the source Skin provides a skeleton root.
- Optional source accessor/provenance metadata for diagnostics.

The following arrays are parallel by contract: jointNodeRecordIndices[k], jointIndices[k], and inverseBindMatrices[k] all describe the same source Skin joint ordinal k.

If the source omits inverse-bind matrices, materialize one identity matrix per joint as required by glTF. If an accessor is present, decode the first jointCount matrices in source order after validating the accessor contract. A short accessor is invalid. Any handling of additional accessor entries must follow the glTF rule and be explicitly tested; they must never shift joint order.

The internal BindPose is not a substitute for these matrices. BindPose remains the skeleton-space reference pose; SkinBindingData stores the source Skin's resolved binding matrices. CanonicalReferencePose remains a separate retargeting/semantic reference.

### 4.4 SkinningData and SkinJointIndex

The existing SkinInfluence::jointIndex field directly stores a deform-skeleton JointIndex. That representation is insufficient for shared primitive geometry when the same source Mesh is instantiated by Nodes selecting different Skin objects.

Proposed change:

- Replace the influence's direct JointIndex with SkinJointIndex.
- Keep the existing CSR layout and per-vertex variable influence count.
- The influence ordinal indexes the selected MeshInstance's SkinBindingData::jointIndices.
- At palette construction time, resolve the SkinBinding's ordered jointIndices into deform-skeleton pose matrices once per binding/pose, not once per vertex.
- Do not store raw glTF JOINTS_n accessor values in Runtime; the importer normalizes them into the format-independent SkinJointIndex domain.

This permits one immutable primitive geometry and one CSR influence array to be reused by multiple Mesh Instances. Each Mesh Instance selects its own SkinBinding, and the same SkinJointIndex is interpreted against that selected binding. The validator must ensure every positive-weight influence ordinal is in range for every SkinBinding that references that geometry.

If implementation review determines that the existing JointIndex representation must be retained, the alternative is per-MeshInstance resolved SkinningData. The two strategies must not be mixed implicitly. The default proposal is SkinJointIndex plus one binding lookup per palette entry because it avoids duplicating large CSR arrays.

### 4.5 MeshInstanceData

One MeshInstanceData represents one source Node's use of one primitive geometry.

Required fields:

- SourceMeshIndex sourceMeshIndex — provenance.
- SourcePrimitiveIndex sourcePrimitiveIndex — provenance.
- NodeRecordIndex nodeRecordIndex — source scene Node that instantiates it.
- MeshIndex meshIndex — shared normalized primitive geometry.
- Optional SkinBindingIndex skinBindingIndex — absent for an unskinned instance.
- Optional immutable default morph weights resolved by the precedence contract in PR #29.

A source Mesh with N primitives creates N normalized MeshData records. Every source Node that references that Mesh creates N MeshInstanceData records, one per primitive. Geometry may be shared; instances are not collapsed.

The Mesh Instance obtains its node transform through nodeRecordIndex and the SceneNode graph. Do not duplicate the Node local transform into MeshInstanceData.

Validation rules:

- A skinned Mesh Instance must reference a valid Mesh and valid SkinBinding.
- A Node with a Skin but no Mesh is invalid for this model.
- A Mesh Instance without SkinBinding must not consume skin influences.
- A Mesh Instance with SkinBinding must have compatible skin influence data.
- Every MeshInstance source pair (sourceNodeIndex, sourceMeshIndex, sourcePrimitiveIndex) is unique.
- A single Mesh primitive may be referenced by multiple Mesh Instances.
- A single SkinBinding may be referenced by multiple Mesh Instances.

### 4.6 AvatarAsset additions

Proposed additions:

- std::vector<SceneNodeData> sceneNodes
- std::vector<SceneDefinition> scenes
- SceneIndex defaultSceneIndex (invalid if no selected/default Scene is defined)
- std::vector<SkinBindingData> skinBindings
- std::vector<MeshInstanceData> meshInstances

Existing meshes, materials, deformSkeleton, bindPose, and skinning remain asset-owned immutable data. Implementation review must define whether SkinBindingData replaces any existing skinning fields or is introduced alongside them during a migration period. There must be one authoritative representation after migration; duplicate parallel binding truth is prohibited.

## 5. Transform and skinning mathematical contract

All matrix equations use the project's column-vector convention. For a source node n, its global transform is evaluated parent-first:

G_n = G_parent(n) * L_n

For a Mesh Instance q with selected SkinBinding s, the mesh-local palette is:

P_q[k] = inverse(G_meshNode[q]) * G_joint[s][k] * IBM_s[k]

The deformed mesh-local position is:

p_mesh' = sum_i(weight_i * P_q[skinJointIndex_i] * p_mesh)

The final world-space position is:

p_world = G_meshNode[q] * p_mesh'

The equivalent world-space palette is:

W_s[k] = G_joint[s][k] * IBM_s[k]

and:

p_world = sum_i(weight_i * W_s[skinJointIndex_i] * p_mesh)

The glTF skinned Mesh Node transform cancels from final deformation. Therefore:

- The runtime must declare whether it exposes mesh-local or world-space palette matrices.
- A mesh-local palette is instance-specific because it factors in that Mesh Node's inverse global transform.
- A world-space palette may be shared by Mesh Instances that share the same SkinBinding and evaluated joint pose.
- Never apply the Mesh Node transform twice.
- Do not require every Mesh Instance reusing a Skin to have an identity mesh-local palette.
- Bind-pose identity is asserted only in the reference Mesh bind space used to author that Skin's IBM.
- Two Mesh Instances reusing one Skin are compared by final world-space output, not by demanding identical local palettes.

This contract follows the glTF skinning model captured in PR #29 §§12.8–12.12 and the Khronos conformance correction recorded there. The implementation must preserve the source joint ordinal mapping when constructing either palette representation.

### 5.1 Non-joint intermediary nodes

The source SceneNode graph is authoritative for imported node transforms. A deform-joint JointDefinition may still have a nearest deform-joint parent, but its normalized local bind transform must include the complete transform chain through any ordinary intermediary nodes.

For a chain jointParent -> helperA -> helperB -> jointChild, the collapsed local transform for jointChild is the ordered composition of all local transforms from the nearest deform-joint parent through jointChild. The source SceneNode records remain available for provenance and validation.

M1 only guarantees static bind transforms. Animation channels targeting ordinary intermediary nodes are a later animation-import/runtime scope. Until that scope exists, the importer must not claim animated helper-node support; it must either preserve the source node animation for a future supported path or fail/diagnose according to the explicit import capability policy.

### 5.2 Normal and tangent handling

Position correctness does not establish normal/tangent correctness. M1 stores source geometry and skin bindings but does not choose a renderer-specific normal deformation implementation. The runtime/render contract must separately define inverse-transpose handling, tangent re-orthogonalization, handedness, and singular blended transforms. Do not use the position palette directly on normals without an explicit approved policy.

## 6. Morph defaults and per-instance state boundary

PR #29's Node Morph State contract remains applicable:

1. Node-level weights override Mesh-level weights.
2. Mesh-level weights override zero defaults.
3. The resolved default vector length must match the primitive's Morph Target count.
4. Weights must be finite.
5. Do not clamp finite weights to [0,1] unless a separate format/runtime contract explicitly requires it.
6. Default weights belong to immutable MeshInstanceData; mutable overrides belong to the corresponding runtime Mesh Instance state under AvatarInstance.
7. Two Mesh Instances sharing one Mesh may have different default or runtime Morph weights.

This M1 proposal does not add animation or expression runtime behavior.

## 7. Validator contract

AvatarAssetValidator must validate the complete relationship graph, not just each vector in isolation.

### 7.1 Scene graph validation

- Source Node indices are unique.
- Dense NodeRecord indices are valid and stable for the asset version.
- Every parent and child index is in range.
- Parent/child relationships are reciprocal.
- A node has at most one parent.
- No self-parenting, cycles, or unreachable invalid references.
- Scene roots are in range, unique within a scene, and have no parent.
- Every Scene root reaches a valid acyclic subtree.
- Default Scene index is either invalid by explicit policy or in range.
- Local transforms are finite, rotation-valid, and have non-singular supported scale.
- Matrix-source transforms have passed decomposition/recomposition validation.

### 7.2 Skeleton mapping validation

- Existing SkeletonValidator checks remain mandatory.
- Every SkinBinding jointNodeRecordIndex is in range and refers to a node in the imported scene graph.
- Every SkinBinding jointIndex is in range of deformSkeleton.
- A source joint Node cannot map ambiguously to two internal deform joints.
- Every deform joint's normalized local bind transform matches the source node chain under the agreed matrix tolerance.
- If skin.skeleton is present, its NodeRecord reference is valid and its root/common-ancestor relationship is validated according to the approved glTF interpretation.
- Source joint order is preserved exactly; no sorting by name, hierarchy, or internal JointIndex is allowed.

### 7.3 SkinBinding validation

- Source Skin indices are unique.
- jointNodeRecordIndices, jointIndices, and inverseBindMatrices lengths are equal and non-zero.
- Joint Node records within one SkinBinding are unique.
- Every inverse-bind matrix element is finite.
- Every inverse-bind matrix is valid for the supported affine transform contract.
- If the source omitted IBM, the stored vector contains identity matrices with exact joint-count length.
- If an IBM accessor was present, its source component type, shape, count and decoded values satisfy importer constraints.
- No SkinBinding is silently substituted with AvatarAsset::bindPose.
- No SkinBinding is implicitly selected by vector position; every skinned Mesh Instance has an explicit reference.

### 7.4 MeshInstance and influence validation

- Every MeshInstance nodeRecordIndex and meshIndex is in range.
- Its source Node provenance agrees with the referenced SceneNodeData.
- Its source Mesh/Primitive provenance is unique and valid.
- Optional SkinBinding references are in range.
- Skinning CSR offsets have size vertexCount + 1, begin at zero, are monotonic, and end at influence count.
- Every influence weight is finite and non-negative.
- Every positive-weight SkinJointIndex is in range of the selected SkinBinding.
- Per-vertex weight sum follows the approved tolerance; no silent normalization or influence dropping.
- Every MeshInstance sharing a geometry with skin influences has a valid selected SkinBinding.
- Unskinned instances cannot accidentally consume a SkinBinding or skin influences.
- Multiple Mesh Instances may share MeshData and SkinBindingData without sharing mutable runtime state.

### 7.5 Diagnostics

All import failures must produce stable diagnostic codes with source object indices and a useful reason. At minimum reserve codes for:

- invalid/duplicate source node;
- invalid parent/child graph and cycle;
- invalid Scene root/default Scene;
- matrix/TRS conflict;
- matrix decomposition/recomposition failure;
- invalid source Skin reference;
- invalid/duplicate Skin joint Node;
- invalid skin.skeleton root;
- inverse-bind accessor shape/count/component failure;
- non-finite or invalid IBM;
- missing MeshInstance SkinBinding;
- invalid MeshInstance source references;
- JOINTS ordinal out of selected SkinBinding range;
- influence-set mismatch or invalid weights;
- unsupported animated ordinary intermediary node.

A diagnostic must not say supported merely because the importer rejected unsupported data safely.

## 8. Required test matrix

Tests are synthetic and deterministic first. The same fixtures must later be passed through the production importer and then compared with the independent CPU oracle from PR #40.

| ID | Test | Required assertion |
|---|---|---|
| M1-01 | Source/dense index separation | SourceNodeIndex is never used as NodeRecordIndex; invalid cross-domain conversions fail |
| M1-02 | Node parent-before-child | Parent record precedes child where required by storage policy |
| M1-03 | Child/parent reciprocity | Both adjacency directions agree |
| M1-04 | Cycle and duplicate parent | Asset validation rejects cycles and multi-parent graph |
| M1-05 | Multiple Scenes | Shared node records can be reachable from more than one Scene without duplication |
| M1-06 | Default Scene | Valid default selected; invalid default rejected; absent default follows explicit policy |
| M1-07 | TRS transform | T*R*S and parent-first global composition match reference |
| M1-08 | Matrix transform | Valid matrix decomposes/recomposes within tolerance |
| M1-09 | Matrix rejection | Matrix+TRS, shear, perspective, singular, non-finite matrices rejected |
| M1-10 | Helper intermediary | Non-joint node transform contributes to child deform-joint global transform |
| M1-11 | Source Skin order | Source order [B,A] maps to internal JointIndex [1,0] without sorting |
| M1-12 | Missing IBM | Omitted accessor creates exactly one identity matrix per joint |
| M1-13 | Explicit IBM | FLOAT MAT4 accessor values and source order preserved |
| M1-14 | IBM count | Short accessor rejected; extra-entry handling matches explicit glTF policy |
| M1-15 | Multiple Skins | Multiple source Skins remain distinct immutable SkinBindingData records |
| M1-16 | Node Skin selection | Node references the correct SkinBinding, never implicit skins[0] |
| M1-17 | Shared Mesh, two Nodes | One MeshData can be referenced by two MeshInstances with distinct transforms |
| M1-18 | Shared Skin, two Nodes | One SkinBinding shared; final world positions satisfy transform cancellation |
| M1-19 | Same Mesh, different Skins | SkinJointIndex is resolved against each MeshInstance's selected SkinBinding |
| M1-20 | Primitive expansion | Each source Mesh primitive gets one geometry record and each Node use gets one MeshInstance |
| M1-21 | Influence ordinal range | Positive-weight ordinal outside selected SkinBinding is rejected |
| M1-22 | Multiple influence sets | All supported sets are preserved; unsupported sets fail explicitly |
| M1-23 | Invalid weights | Negative, non-finite, mismatched or invalid-sum weights rejected |
| M1-24 | Per-instance Morph defaults | Node > Mesh > zero; two instances can have different defaults |
| M1-25 | Asset immutability | Multiple AvatarInstances share const AvatarAsset; runtime edits do not mutate asset data |
| M1-26 | BindPose separation | Changing CanonicalReferencePose does not mutate BindPose or SkinBindingData |
| M1-27 | Palette equivalence | Mesh-local palette plus Mesh Node transform equals world-space palette output |
| M1-28 | Normal/tangent policy boundary | Position tests do not falsely certify normal/tangent support |
| M1-29 | Diagnostics | Every negative case emits stable code and source index context |
| M1-30 | Format neutrality | Mock VRM, glTF and SL import adapters produce the same normalized records; no format branch in Runtime |

The CPU oracle must independently reconstruct source-node globals and source Skin ordinal mapping. It must not use production BindPose, PoseBuffer, or production palette helpers as the sole expected-value implementation.

## 9. Implementation sequence after approval

Do not remove importer fail-closed guards before each corresponding stage passes.

1. M1-A: Internal index wrappers and immutable records. Add strong index types and scene/skin/instance records. Keep current importer behavior unchanged. Add builder insertion methods and deterministic index assignment.
2. M1-B: Asset graph validator. Validate scene nodes, scenes, SkinBinding arrays, MeshInstances and influence references. Add synthetic validator tests.
3. M1-C: Importer scene graph normalization. Decode all source nodes, TRS/matrix transforms, scenes and root membership. Preserve source provenance.
4. M1-D: SkinBinding normalization. Resolve each source Skin and exact joint order. Decode explicit IBM or synthesize identity when omitted. Build source ordinal to internal JointIndex mapping.
5. M1-E: MeshInstance construction. Resolve each source Node's Mesh and Skin selection. Expand primitives without losing shared Mesh references. Validate skin influence ordinals in the selected binding domain.
6. M1-F: Production fixture acceptance. Feed PR #40's deterministic fixture through the real importer. Compare imported normalized records and final world-space deformation against the independent CPU oracle. Add real glTF/GLB/VRM assets, including a real repeated-Mesh/two-Node case, before declaring production support.

Each stage must be built and tested before the next stage. Current PR #31 fail-closed diagnostics remain until M1-F passes.

## 10. Open architecture decisions — must be resolved before implementation

1. M0 approval: PR #29's SceneNode/MeshInstance/Morph ownership and index rules remain proposed, not approved.
2. Skinning influence representation: approve SkinJointIndex in shared geometry weights, or explicitly choose per-MeshInstance resolved SkinningData. Do not ship a hybrid.
3. Scene policy: approve all-scenes preservation and deterministic no-default-scene policy.
4. Matrix tolerance: freeze decomposition/recomposition and singular-scale thresholds.
5. Skin root validation: freeze exact validation policy for optional skin.skeleton.
6. Coordinate sign conflict: the uploaded development document's Chapter 19 coordinate table describes +X as right, while the current repository MathTypes.hpp describes +X as Avatar Left and -X as Right. This proposal intentionally does not silently reconcile the conflict. Architecture must decide which convention is authoritative before M1 transform fixtures are frozen.
7. Normal/tangent deformation: choose and test the runtime policy separately.

## 11. Explicit non-claims

This document does not claim:

- M0 or M1 architecture approval;
- any production SkinBinding implementation;
- support for skinned glTF/GLB/VRM in PR #31;
- removal of GLB-SKIN-09 through GLB-SKIN-14;
- local C++ build or CTest success;
- CI success;
- real-asset acceptance;
- Architecture Gate completion.

**Status: PROPOSED — NOT APPROVED.**
