# SkinBinding Mathematical Acceptance Specification

**Status:** PROPOSED — NOT APPROVED  
**Scope:** Mathematical and numerical acceptance criteria for glTF/GLB skin binding, mesh-instance transforms, and CPU reference skinning  
**Related:** PR #29 (Mesh Instance and Node Morph State Design), PR #31 (GLB Morph Import and Accessor Hardening), PR #32 (Phase 1 Import Audit)

> This document specifies an acceptance oracle. It does not approve the proposed runtime data model, implement SkinBinding, change importer behavior, or claim any test has passed.

## 1. Purpose and acceptance boundary

The current runtime BindPose is derived from the internal deform SkeletonDefinition. A glTF Skin, however, supplies an ordered joint-node list and may supply one inverse-bind matrix per joint. A skinned Mesh is attached to a Node whose global transform participates in the mesh-local palette conversion, but glTF requires the skinned Mesh Node transform to be cancelled from the final deformation result. The implementation must distinguish mesh-local palette space from final world space.

The acceptance tests must prove that the imported asset preserves all information needed to reproduce the source glTF deformation. In particular, they must detect implementations that accidentally work only when the Mesh Node bind transform is identity.

The following are separate gates:

1. **Specification gate:** architecture and equations are reviewed and approved.
2. **Implementation gate:** asset representation, builder, validator, runtime palette, and tests are implemented.
3. **Synthetic numerical gate:** deterministic CPU reference tests pass.
4. **Real-asset gate:** representative GLB/VRM assets pass import, inspection, and deformation comparison.
5. **Production gate:** performance, renderer parity, and platform/build requirements pass.

Passing one gate does not imply passing a later gate.

## 2. Coordinate and matrix conventions

For the tests in this document:

- Right-handed coordinate system.
- +Y is Up; +Z is Forward.
- Linear distance unit is metres.
- Matrices use the repository's documented GLM convention: column vectors and parent/world composition as `G_child = G_parent * L_child`.
- A local transform is composed as `T * R * S`.
- All source-node transforms are evaluated through the complete ancestor chain.
- The source glTF node graph and the internal deform-joint hierarchy are not assumed to be identical.

Use explicit names for coordinate spaces in code and test fixtures: source-node local, source-node world, mesh-local, skeleton/deform space, and world space. A test must not compare matrices from different spaces without an explicit conversion.

## 3. Normative equations

Let:

- `G_m(t)` be the global transform of the Node to which the skinned Mesh is attached, evaluated at time `t`.
- `G_j(t)` be the global transform of source joint Node `j`, including every ancestor transform, including ordinary non-joint Nodes.
- `B_k` be the inverse-bind matrix associated with ordinal `k` in the selected glTF Skin.
- `P_k(t)` be the joint matrix mapping mesh-local positions into mesh-local skinned positions.

The mesh-local joint palette is:

```text
P_k(t) = inverse(G_m(t)) * G_jk(t) * B_k
```

For a vertex position `p` with joint ordinals `j_i` and normalized influence weights `w_i`, Linear Blend Skinning is:

```text
p_skinned_mesh = sum_i(w_i * P_ji(t) * vec4(p, 1))
p_skinned_world = G_m(t) * p_skinned_mesh
```

The implementation must preserve the selected Skin's source joint order. JOINTS attribute values are ordinals into that Skin's `joints[]` array; they are not internal JointIndex values and are not source Node indices.

**glTF conformance note:** Khronos glTF 2.0 §3.7.3.2 states that only joint transforms are applied to a skinned mesh and the transform of the skinned Mesh Node MUST be ignored. The mesh-local palette above is an implementation-space factorization; the final world-space result must cancel the Mesh Node transform exactly once. Do not interpret `p_skinned_world = G_m * p_skinned_mesh` as an extra transform applied on top of a palette that has not been premultiplied by `inverse(G_m)`.

### 3.1 Bind-pose identity invariant

At bind pose, the inverse-bind matrix must satisfy the source-space relationship:

```text
B_k = inverse(G_jk(bind)) * G_m(bind)
```

Therefore:

```text
P_k(bind) = inverse(G_m(bind))
             * G_jk(bind)
             * inverse(G_jk(bind))
             * G_m(bind)
           = Identity
```

The Identity-palette invariant applies to the Mesh Node bind space used when the Skin's inverse-bind matrices were authored. It does **not** necessarily hold for every other Node that reuses the same Skin with a different bind transform. For such an instance, its mesh-local palette may be non-Identity, while the final world-space deformation must still equal the result defined by the shared joint globals and shared inverse-bind matrices. It is not valid to replace `B_k` with `inverse(G_jk(bind))` unless the mesh bind transform is identity in the same coordinate space.

When glTF omits `inverseBindMatrices`, the format default is identity matrices. This default must be represented as such; it must not be confused with a missing importer implementation. When an accessor is present, its count must be at least the number of Skin joints, and the first joint-count matrices are associated by ordinal.

### 3.2 Shared Skin, distinct Mesh Node instances

If two Nodes reference the same source Mesh and the same source Skin, they may have different global Mesh Node transforms. The immutable source Skin binding can be shared, but the evaluated mesh-local palettes cannot be assumed identical:

```text
P_k^A(t) = inverse(G_mA(t)) * G_jk(t) * B_k
P_k^B(t) = inverse(G_mB(t)) * G_jk(t) * B_k
```

A runtime using **mesh-local palettes** must account for each instance's `G_m` when producing that local palette. A runtime using a **world-space palette** `W_k(t) = G_jk(t) * B_k` may share the palette across Mesh Instances that reference the same Skin and evaluated joint pose. The runtime contract must declare the palette space; per-instance palette storage is not intrinsically required by glTF if a world-space representation is used.

### 3.3 Non-joint intermediary Nodes

For a hierarchy such as:

```text
RootJoint -> HelperTransformNode -> ChildJoint
```

the child joint global transform must include the helper transform. The importer may preserve the source scene graph or mathematically collapse the complete chain into a validated equivalent transform, but it must not drop the helper transform or reparent the child joint without preserving the resulting global transform.

## 4. Data correspondence requirements

The implementation under test must make these correspondences explicit:

- Source Skin identity.
- Ordered source `Skin.joints[]` Node indices.
- Mapping from each source Skin joint ordinal to the internal deform-joint record.
- Source inverse-bind matrix per Skin joint ordinal, including the identity default when the accessor is absent.
- Source Mesh Node association for each Mesh Instance.
- Full source Node ancestry needed to evaluate Mesh Node and joint global transforms.
- Primitive vertex influence ordinals and weights, with every supported `JOINTS_n / WEIGHTS_n` set accounted for.

A single global skeleton BindPose is not a substitute for per-source-Skin inverse-bind data. CanonicalReferencePose is a retargeting/semantic reference and must not be used as Skin inverse-bind data.

## 5. Numerical oracle and tolerances

Synthetic tests must use a deterministic CPU reference implementation evaluated in double precision where practical. The production implementation may use float, but it must be compared against the reference result.

The initial proposed tolerances are:

| Quantity | Proposed tolerance | Notes |
|---|---:|---|
| Matrix element comparison | absolute error <= 1e-5 | Compare same-space matrices |
| Bind-pose palette vs Identity | max element error <= 1e-5 | Every joint, every Mesh Instance |
| Bind-pose vertex position | Euclidean error <= 1e-4 m | After world transform |
| CPU LBS vs runtime LBS position | <= 1e-4 m | Deterministic synthetic fixtures |
| Normalized influence sum | absolute error <= 1e-5 | For vertices with nonzero influences |
| Unit normal length after deformation | absolute error <= 1e-4 | After normalization |

These are proposed engineering acceptance values, not existing repository guarantees. Architecture review may tighten or revise them before implementation. Tests must report maximum and RMS error, not only pass/fail.

The CPU oracle must reject non-finite inputs and singular transforms instead of allowing NaN/Inf values to propagate. Comparisons must use scale-aware checks where a fixed absolute tolerance is not meaningful.

## 6. Required synthetic test matrix

### SB-01 — Non-identity Mesh Node bind transform

**Fixture:** A minimal one-joint Skin with a Mesh Node bind transform containing translation and rotation, and a nontrivial inverse-bind matrix consistent with that transform.

**Assertions:**
- The imported SkinBinding retains the inverse-bind matrix.
- The palette uses `inverse(G_meshNode) * G_joint * IBM`.
- The mesh-local palette for the reference Mesh Node is Identity at bind pose within 1e-5.
- The final world-space skinned vertex equals the reference bind-space result within 1e-4 m.

**Failure detected:** using only `inverse(G_joint_bind)` as the glTF IBM, or omitting the inverse Mesh Node transform.

### SB-02 — One Skin shared by two Mesh Nodes

**Fixture:** Two Mesh Nodes reference one source Mesh and one source Skin. Their local/world transforms differ. Both are evaluated at bind pose and at a non-bind pose.

**Assertions:**
- The immutable SkinBinding is shared without duplicating or reordering its joint data.
- Two Mesh Instance records exist.
- For a mesh-local palette implementation, each instance's palette is computed using its own `G_meshNode`; for a world-space palette implementation, the shared Skin/joint-pose palette may be shared.
- Do not require Identity palettes for both instances when their Mesh Node bind transforms differ.
- Verify that the final world-space deformation is invariant to the skinned Mesh Node's own transform, as required by glTF §3.7.3.2.
- If the two Mesh Nodes are given different transforms, compare each instance's final world result to the same shared `G_joint * IBM` reference, not to `G_meshNode * p` as though it were a static mesh.
- Updating/evaluating one instance must not overwrite per-instance mutable state such as morph weights.

**Failure detected:** reusing a mesh-local palette across instances with different Mesh Node transforms without applying the required coordinate conversion, or applying the Mesh Node transform twice. A shared world-space palette is valid.

### SB-03 — Source joint order differs from internal Skeleton order

**Fixture:** Source Skin joint order is deliberately permuted relative to internal SkeletonDefinition order. Vertex JOINTS values reference source Skin ordinals.

**Assertions:**
- Every source ordinal maps to the intended internal joint.
- Inverse-bind matrices remain paired with their source ordinal.
- Reordered internal storage produces the same deformed vertex positions as the source-order CPU oracle.
- No mapping is inferred from joint names.

**Failure detected:** treating JOINTS values as internal JointIndex values or reordering IBM independently of joints.

### SB-04 — Non-joint intermediary transform chain

**Fixture:** A joint descendant is separated from its parent joint by one or more ordinary transform Nodes. At least one intermediary has non-identity translation, rotation, and scale.

**Assertions:**
- The evaluated joint global matrix includes the complete ancestor chain.
- The bind-pose identity invariant holds.
- The animated pose matches the reference result.
- If the importer cannot preserve or equivalently collapse the chain, import fails with an actionable diagnostic and publishes no partial skeleton/asset.

**Failure detected:** dropping ordinary Nodes or promoting a child joint directly to the root.

### SB-05 — Non-uniform scale and normal transformation

**Fixture:** A skinned triangle is transformed by a non-uniform scale and rotation. The test includes a normal not aligned to a principal axis.

**Assertions:**
- Position deformation matches the CPU LBS oracle.
- The normal result is finite and normalized.
- The normal remains perpendicular to the deformed tangent plane within a declared angular tolerance.
- The implementation documents whether normals use inverse-transpose of the per-vertex blended deformation linear transform or another explicitly justified method; runtime and CPU oracle must use the same declared rule.

**Failure detected:** treating a non-uniformly scaled normal as an ordinary position/vector transform without the required normal correction.

### SB-06 — CPU reference LBS versus runtime result

**Fixture:** Multiple joints, multiple nonzero influences per vertex, rotation and translation, and at least one vertex influenced by more than one joint.

**Assertions:**
- Runtime positions match the independent CPU oracle within 1e-4 m.
- All supported influence sets are included in the calculation.
- Weight normalization/rejection behavior is explicit and deterministic.
- No positive-weight influence is silently discarded.
- Results are stable across repeated evaluations with identical inputs.

**Failure detected:** partial influence-set processing, ordinal mapping errors, or divergent palette math.

### SB-07 — Bind-pose vertex preservation

**Fixture:** Several vertices with different influence distributions, a non-identity Mesh Node, and a multi-joint hierarchy.

**Assertions:**
- The palette is Identity within 1e-5 for the reference Mesh Node bind space used to author the Skin inverse-bind matrices.
- Reused Mesh Nodes with different bind transforms are not required to have Identity mesh-local palettes.
- Every skinned vertex's final world-space position matches the result of `G_joint(bind) * IBM * p` within 1e-4 m.
- Report max/RMS position error and identify the worst vertex and joint.
- Test both explicit IBM and omitted-IBM identity-default cases.

**Failure detected:** a mathematically inconsistent bind pose that may not be visible in a one-joint or identity-transform fixture.

### SB-08 — Multiple influence sets and malformed data

**Fixture:** Valid data using all supported JOINTS/WEIGHTS sets, plus negative fixtures for mismatched counts, out-of-range ordinals, non-finite values, negative weights, zero total weight, and unsupported extra sets.

**Assertions:**
- Supported sets are combined according to the importer contract.
- Invalid data fails with stable diagnostic codes.
- No malformed influence is silently truncated or repaired without an explicit documented policy.
- The asset is not published partially.

**Failure detected:** silently ignoring JOINTS_1/WEIGHTS_1 or accepting invalid references.

## 7. Test fixture construction rules

- Use small hand-authored numeric fixtures with analytically calculable transforms.
- Include at least one fixture with non-commuting translation and rotation so multiplication order errors are observable.
- Use non-symmetric vertex positions and normals; symmetric fixtures can hide axis/order mistakes.
- Keep source Node indices, Skin joint ordinals, and internal JointIndex values deliberately different in at least one fixture.
- Store expected matrices/positions as independently derived constants or compute them in a separate reference path; do not call production palette code to generate its own expected values.
- Include negative tests for singular Mesh Node transforms and invalid matrix/accessor data.
- Ensure each fixture declares the source scene/root and selected Mesh Node explicitly.

## 8. Diagnostics and atomic publication

The importer/validator must distinguish at least:

- invalid or unresolved source Skin reference;
- invalid source joint Node index;
- duplicate source joint Node;
- invalid or insufficient inverse-bind accessor;
- unsupported additional influence set;
- invalid joint ordinal;
- non-finite or negative influence weight;
- zero total influence;
- singular Mesh Node global transform;
- unsupported intermediary hierarchy;
- source-to-internal joint mapping failure.

A failed import must not publish a partially valid AvatarAsset or a partially built deform skeleton. Diagnostics must identify the source Skin, source Node/Mesh/primitive where known, and the offending ordinal/accessor.

## 9. Real-asset acceptance

Synthetic tests are necessary but insufficient. Before enabling general glTF/VRM skin import:

1. Select at least one real GLB with a non-identity skinned Mesh Node transform.
2. Select at least one real asset with multiple Mesh Nodes sharing a Mesh or Skin, if available.
3. Select at least one asset with non-joint intermediary Nodes in a joint ancestry chain.
4. Include both explicit inverse-bind accessor and omitted-accessor identity-default coverage, whether through real assets or a format-conformant generated fixture.
5. Record source asset provenance and license.
6. Compare imported bind-pose and animated deformation against a trusted independent glTF implementation or a separately implemented reference evaluator.
7. Save inspection evidence and numerical error reports.

A synthetic test must not be described as a real-asset test. An importer parser test must not be described as a deformation/runtime test.

## 10. Implementation sequencing and blockers

This specification does not authorize implementation. If approved, the recommended order is:

1. Finalize the ownership model for SkeletonDefinition, BindPose, SkinBindingData, SceneNodeData and MeshInstanceData.
2. Implement immutable source-Skin binding data and source-ordinal mapping.
3. Implement source Node ancestry evaluation or a mathematically equivalent transform-chain representation.
4. Implement per-MeshInstance palette generation.
5. Implement the independent CPU oracle and SB-01 through SB-08.
6. Integrate importer support only after the asset model and runtime are able to preserve all required source relationships.
7. Remove fail-closed importer diagnostics only after the corresponding tests and real-asset gate pass.

PR #31's current conservative rejection of explicit inverse-bind accessors, Node skin associations, and unsupported intermediary hierarchy must remain until the corresponding representation and runtime behavior are implemented and verified.

## 11. Explicit non-claims

This document does not claim:

- that SkinBindingData or MeshInstanceData exists in the current runtime;
- that current BindPose supports arbitrary glTF inverse-bind matrices;
- that current PoseBuffer accounts for a Mesh Node global transform;
- that multi-Skin or shared-Skin Mesh Instances are supported;
- that SB-01 through SB-08 have been implemented or executed;
- that any real GLB/VRM asset has passed deformation validation;
- that PR #29's proposed architecture has been approved.

**Approval state:** PROPOSED — NOT APPROVED.


## 12. Khronos glTF conformance correction (2026-12-08)

This correction supersedes any earlier wording in this document that implied the skinned Mesh Node's own transform is applied as an ordinary static-mesh transform or that every instance reusing one Skin must have an Identity mesh-local palette at bind pose.

Khronos glTF 2.0 §3.7.3.2 states: **only joint transforms are applied to the skinned mesh; the transform of the skinned Mesh Node MUST be ignored.** Section §3.7.3.3 further states that per-joint inverse-bind matrices are applied before the base node transforms. The glTF 2.0 Quick Reference Guide expresses the mesh-local factorization as:

```text
P_k(t) = inverse(G_meshNode(t)) * G_joint_k(t) * IBM_k
p_world = G_meshNode(t) * sum_i(weight_i * P_ji(t) * p_mesh)
```

The Mesh Node transform cancels in the final result. Equivalently, a world-space palette can be represented as:

```text
W_k(t) = G_joint_k(t) * IBM_k
p_world = sum_i(weight_i * W_ji(t) * p_mesh)
```

These are alternative coordinate-space representations of the same glTF deformation. The runtime must not apply the Mesh Node transform twice or omit the cancellation when using a mesh-local palette.

The Skin's IBM is authored for its reference mesh bind space. If a second Mesh Node reuses that Skin with a different bind transform, its mesh-local palette is not generally Identity at bind pose. The final world-space deformation nevertheless follows the shared joint globals and IBM. Therefore:

- SB-01's Identity-palette assertion applies to the reference Mesh Node bind space only.
- SB-02 must compare final world-space output against the shared world-space palette, and must not demand Identity mesh-local palettes for every reused Node.
- SB-07's bind-pose preservation assertion must distinguish the reference binding space from other instances reusing the Skin.
- Per-MeshInstance palette storage is required only if the implementation chooses mesh-local palette coordinates. A world-space palette may be shared for the same Skin and joint pose.
- Per-MeshInstance mutable Morph weights remain independent regardless of palette representation.

The test oracle must implement both factorizations independently and assert that their final world-space positions agree within the declared tolerance.

Source: Khronos glTF 2.0 Specification §§3.7.3.1–3.7.3.3 and 3.7.4; Khronos glTF 2.0 Quick Reference Guide, “Computing the skinning matrix”.

**Status remains PROPOSED — NOT APPROVED.**
