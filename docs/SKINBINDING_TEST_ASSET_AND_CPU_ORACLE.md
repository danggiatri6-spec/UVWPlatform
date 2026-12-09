# SkinBinding Test Asset and CPU Oracle Specification

**Status:** PROPOSED — NOT APPROVED  
**Scope:** Deterministic synthetic glTF/GLB fixtures and an independent CPU reference evaluator  
**Related:** PR #29, PR #31, PR #32, PR #34

> This is a documentation-only test-design proposal. It does not implement a GLB generator, CPU oracle, SkinBinding runtime, or importer support. It does not claim that any fixture has been generated or executed.

## 1. Objective

Create a small, deterministic test asset that exercises the glTF skinning rules which are not represented by the current UAS runtime:

- non-identity skinned Mesh Node transform;
- complete joint ancestry containing ordinary non-joint transform Nodes;
- inverse-bind matrices paired with source Skin joint order;
- two Mesh Nodes reusing one Mesh and one Skin;
- multiple vertex influences;
- non-uniform scale and normal handling;
- malformed Skin/accessor/influence data.

The asset must be small enough that every transform and vertex result can be independently checked. The test oracle must not call production `BindPose`, `PoseBuffer`, or future production palette functions to calculate expected values.

## 2. glTF conformance rules that govern the fixtures

Khronos glTF 2.0 defines the following relevant requirements:

1. `skin.joints[]` defines source joint order, and the inverse-bind accessor elements use that same order.
2. `inverseBindMatrices`, when present, is FLOAT MAT4 with count greater than or equal to the joint count. When omitted, each inverse-bind matrix defaults to Identity.
3. The hierarchy used for joint transforms is the glTF Node hierarchy. Each Skin's joints have a common parent (direct or indirect); that common root may itself be a non-joint Node.
4. **Only joint transforms are applied to a skinned Mesh; the transform of the skinned Mesh Node MUST be ignored.**
5. JOINTS values are ordinals into the selected Skin's `joints[]`; WEIGHTS are the corresponding influences. Multiple JOINTS_n / WEIGHTS_n sets may be present, and their counts must match.

Source references:
- Khronos glTF 2.0 Specification, §3.7.3.1–3.7.3.3: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html
- Khronos glTF 2.0 Specification, §3.7.4: same source
- Khronos glTF 2.0 Quick Reference Guide, “Computing the skinning matrix”: https://www.khronos.org/assets/uploads/developers/presentations/gltf20-reference-guide.pdf

## 3. Coordinate spaces and equations

Use the repository convention: column vectors, column-major matrices, right-handed coordinates, +Y Up, +Z Forward, metres, and local transforms composed as T * R * S.

Let:
- `G_m(t)`: global transform of the skinned Mesh Node;
- `G_jk(t)`: global transform of source joint Node k, including every ancestor Node;
- `B_k`: inverse-bind matrix for source Skin joint ordinal k;
- `p`: source mesh-local position.

The mesh-local palette factorization is:

```text
P_k(t) = inverse(G_m(t)) * G_jk(t) * B_k
```

The final world-space position is:

```text
p_world = G_m(t) * sum_i(weight_i * P_ji(t) * p)
```

The Mesh Node transform cancels:

```text
W_k(t) = G_m(t) * P_k(t) = G_jk(t) * B_k
p_world = sum_i(weight_i * W_ji(t) * p)
```

The equivalent world-space palette `W_k` can be shared across Mesh Instances referencing the same Skin and the same evaluated joint pose. A mesh-local palette `P_k` depends on the Mesh Node global transform and therefore differs by instance when those transforms differ. Both representations must produce the same final world-space result.

**Do not assert that every Mesh Node reusing one Skin has an Identity mesh-local palette at bind pose.** The Identity assertion applies to the reference Mesh Node bind space used to author the Skin's inverse-bind matrices. Another Node reusing that Skin with a different transform may have a non-Identity local palette; after the required Mesh Node transform cancellation, its final world-space result follows the same `G_joint * IBM` deformation.

## 4. Canonical synthetic fixture: SB-FIXTURE-01

### 4.1 Scene graph

Use one selected scene with a single scene root. The node indices below are deliberately chosen to differ from internal skeleton order.

| Source Node index | Name | Parent | Local transform | Role |
|---:|---|---:|---|---|
| 0 | SceneRoot | — | Identity | Scene root |
| 1 | JointRoot | 0 | T(1, 0, 0) | Joint |
| 2 | HelperTransform | 1 | T(0, 1, 0) · Rz(30°) · S(1, 2, 1) | Ordinary non-joint ancestor |
| 3 | JointTip | 2 | T(0, 0, 1) | Joint |
| 4 | MeshNodeReference | 0 | T(2, 0, 0) · Ry(90°) · S(2, 1, 0.5) | Reference skinned Mesh Node |
| 5 | MeshNodeReuse | 0 | T(-3, 0, 1) · Rz(20°) · S(1, 1.5, 1) | Second Node reusing same Mesh and Skin |

The scene root's children are `[1, 4, 5]`; Node 1 has child 2; Node 2 has child 3. Nodes 4 and 5 each reference Mesh 0 and Skin 0.

The Skin common root is Node 1. The non-joint Node 2 must remain in the transform chain between joints 1 and 3.

### 4.2 Skin and joint ordering

The source Skin is:

```json
{
  "joints": [3, 1],
  "skeleton": 1,
  "inverseBindMatrices": 0
}
```

The internal deform skeleton used by the test oracle is deliberately stored as `[JointRoot(Node 1), JointTip(Node 3)]`. The required source-ordinal to internal-index mapping is:

| Source Skin ordinal | Source Node index | Internal JointIndex |
|---:|---:|---:|
| 0 | 3 | 1 |
| 1 | 1 | 0 |

The IBM accessor must preserve source Skin order: element 0 belongs to Node 3, element 1 belongs to Node 1. The fixture generator computes the reference IBM matrices in double precision from the selected reference Mesh Node bind transform:

```text
B_k = inverse(G_jk(bind)) * G_mReference(bind)
```

It then serializes the resulting matrices as FLOAT MAT4 in glTF column-major order. The oracle reads the serialized IBM values back from the generated GLB; it must not reuse a separately retained pre-serialization matrix array as the expected runtime result.

### 4.3 Mesh geometry and influences

Mesh 0 contains one TRIANGLES primitive with three non-collinear vertices. Use asymmetric coordinates so axis swaps and transform-order errors are observable:

| Vertex | POSITION | NORMAL | JOINTS_0 | WEIGHTS_0 |
|---:|---|---|---|---|
| 0 | (0.25, 0.10, 0.35) | normalize(1, 2, 3) | (0, 1, 0, 0) | (0.75, 0.25, 0, 0) |
| 1 | (1.10, 0.20, -0.15) | normalize(-1, 1, 2) | (1, 0, 0, 0) | (0.20, 0.80, 0, 0) |
| 2 | (0.40, 1.30, 0.55) | normalize(2, -1, 1) | (0, 1, 0, 0) | (0.35, 0.65, 0, 0) |

All JOINTS values are source Skin ordinals. The fourth component is unused and must be zero. The generated GLB must encode these accessors with legal glTF component types and aligned bufferViews.

For the multiple-influence-set variant, add JOINTS_1 and WEIGHTS_1 with at least one positive influence in the second set. Keep the sum across all sets equal to 1 within the declared float tolerance. The base fixture can remain a single-set fixture so that failures are easier to isolate.

### 4.4 Expected invariants

At the reference bind pose:

- For MeshNodeReference (Node 4), each mesh-local palette matrix is Identity within the proposed matrix tolerance.
- The final world-space result for each vertex equals `G_mReference(bind) * p`.
- The ordinary HelperTransform Node contributes to `G_JointTip`; removing it must make the test fail.
- Reordering the source Skin joint list without reordering IBM data must make the test fail.

For MeshNodeReuse (Node 5):

- It references the same Mesh 0 and Skin 0.
- Its mesh-local palette is calculated with its own `inverse(G_mReuse)` if the mesh-local representation is under test.
- It is **not** required to have an Identity mesh-local palette at bind pose.
- Its final world-space output must equal the shared world-space result `sum(weight_i * G_ji(bind) * B_ji * p)`; it must not be transformed to `G_mReuse * p` as if this were an ordinary unskinned mesh.
- Changing Node 5's own transform must not change the final world-space skinned vertex result. Changing a joint or helper ancestor transform must change the result as expected.

This is the key regression test for the glTF skinned Mesh Node transform-cancellation rule.

## 5. Required fixture variants

| Fixture ID | Variation | Required assertion |
|---|---|---|
| SB-FIXTURE-01A | Reference Mesh Node has non-identity translation/rotation/scale | Reference mesh-local palette is Identity at bind; world result equals reference bind geometry |
| SB-FIXTURE-01B | Second Node reuses same Mesh and Skin with different transform | Final world-space skinned result is unchanged by the second Mesh Node transform |
| SB-FIXTURE-01C | HelperTransform removed or ignored | Expected joint global matrix changes; test detects lost transform |
| SB-FIXTURE-01D | Source Skin joint order reversed but IBM order not changed | Import/validation or CPU result detects ordinal mismatch |
| SB-FIXTURE-01E | IBM accessor omitted | Identity IBM default is applied per joint; test uses a separate fixture whose expected geometry is authored for that default |
| SB-FIXTURE-01F | IBM accessor count greater than joint count | First joint-count entries are paired by source ordinal; extra entries do not shift mapping |
| SB-FIXTURE-01G | Two JOINTS/WEIGHTS sets | All supported influences contribute; no positive influence is silently discarded |
| SB-FIXTURE-01H | Non-uniform scale in joint ancestry | Position and normal behavior is finite and matches the declared CPU normal policy |
| SB-FIXTURE-01I | Singular Mesh Node global transform in mesh-local palette mode | Fail closed; world-space palette mode may avoid inverting this transform if it does not need it |

## 6. Independent CPU oracle

### 6.1 Independence requirements

The reference evaluator must be implemented in a test-only namespace/module and must not call:

- `BindPose::buildFromSkeleton`;
- `PoseBuffer::evaluateFK`;
- `PoseBuffer::computeSkinMatrices`;
- production `Transform::compose` or `Transform::toMatrix` as the only source of expected matrices;
- production importer palette or joint-mapping helpers.

Use an independent double-precision matrix/vector implementation or a separately coded, test-only GLM double path. It is acceptable to parse the generated GLB using the production parser only when the test is specifically checking importer output; the oracle must then independently evaluate the parsed scene transforms and skinning equations.

### 6.2 Oracle algorithm

1. Read the selected scene and build a source Node parent map. Reject duplicate parents, cycles, and nodes outside the selected scene when referenced by the Skin.
2. Evaluate each source Node global transform in double precision, parent-first:
   `G_node = G_parent * L_node`.
3. Resolve the selected source Skin's ordered `joints[]` list. Keep source ordinal, source Node index, and internal JointIndex as separate values.
4. Read each IBM MAT4 accessor element in column-major order. If the accessor is absent, create one Identity matrix per Skin joint.
5. Resolve each vertex's JOINTS_n ordinal through the selected Skin's source ordinal table; do not reinterpret it as an internal JointIndex.
6. Build both palette forms:
   - mesh-local: `P_k = inverse(G_meshNode) * G_joint_k * IBM_k`;
   - world-space: `W_k = G_joint_k * IBM_k`.
7. For each vertex, accumulate every supported influence:
   `p_meshSkinned = sum(weight_i * P_joint_i * vec4(p, 1))`.
8. For mesh-local output, transform once by `G_meshNode`. For world-space output, use the weighted `W` palette directly.
9. Compare the two final world-space positions. They must agree within the declared tolerance.
10. Report the worst vertex, source Skin ordinal, source Node, Mesh Node, matrix error, maximum position error and RMS position error.

Pseudocode:

```text
for each meshNodeInstance:
    Gm = evaluateGlobal(meshNodeInstance.sourceNode)
    for each skinOrdinal k:
        sourceNode = skin.joints[k]
        Gj = evaluateGlobal(sourceNode)
        W[k] = Gj * IBM[k]
        P[k] = inverse(Gm) * W[k]       # only for mesh-local path

    for each vertex v:
        pWorldA = Gm * sum_i(weight[v][i] * P[jointOrdinal[v][i]] * p[v])
        pWorldB = sum_i(weight[v][i] * W[jointOrdinal[v][i]] * p[v])
        assertNear(pWorldA, pWorldB)
```

The reference oracle must use the same serialized IBM values the importer reads. Expected results must not be generated by calling production palette code.

### 6.3 Normal and tangent oracle

The glTF core skinning sections specify joint and position deformation but do not fully prescribe one universal smooth-normal/tangent implementation for every renderer. Therefore the project must distinguish format conformance from its chosen shading policy.

For geometric validation, deform all three triangle vertices using the CPU position oracle, then compute the geometric face normal from the cross product of the deformed edges. This is the primary correctness reference for the fixture.

For an initial smooth-shading policy, define the full world-space blended linear transform for each vertex:

```text
A_world = mat3(sum_i(weight_i * W_ji))
n_world = normalize(transpose(inverse(A_world)) * n_mesh)
```

Reject or diagnose near-singular matrices rather than producing NaN/Inf. Transform tangents using the corresponding linear transform, orthogonalize them against the final normal, normalize, and update handedness according to the determinant sign. This is a UVW renderer policy proposal, not a glTF normative rule.

## 7. Negative fixtures

Create separate malformed GLBs for:

- duplicate Skin joint Node;
- out-of-range Skin joint Node index;
- IBM accessor with wrong component type or non-MAT4 type;
- IBM accessor count smaller than the Skin joint count;
- invalid or non-finite IBM values;
- singular mesh-node global transform when mesh-local palette inversion is requested;
- invalid JOINTS ordinal;
- negative or non-finite WEIGHTS;
- mismatched JOINTS_n and WEIGHTS_n set counts;
- duplicate non-zero influence for the same joint on one vertex;
- zero total influence;
- non-joint ancestor transform omitted by an intentionally faulty importer.

Every malformed asset must fail with a stable, actionable diagnostic and must not publish a partial AvatarAsset.

## 8. Build and repository integration plan

The current `source/avatar_core/CMakeLists.txt` defines a Catch2 test executable from `tests/AvatarCoreTests.cpp` and `tests/CanonicalRegistryTests.cpp`. The test executable links `uvw::avatar_core` and Catch2. This establishes a unit-test integration point, but the current AvatarCoreTests do not establish the full glTF scene/Skin importer contract.

When implementation is authorized:

1. Add test-only oracle source files under the avatar/import test target, not to the production runtime library.
2. Add deterministic fixture JSON and binary generation, or checked-in small GLB fixtures with a documented regeneration command.
3. Ensure generated GLBs are byte-for-byte deterministic or compare canonical decoded fixture data rather than timestamps/metadata.
4. Keep source Node indices, Skin ordinals, and internal JointIndex values deliberately different.
5. Run the test executable in Debug and Release.
6. Run the GLB importer regression tests on the same fixtures.
7. Preserve the explicit fail-closed importer behavior until all corresponding tests pass.

Do not add a test that calls production `BindPose` to compute the expected IBM and then tests production `PoseBuffer` against that result; that would be a circular oracle.

## 9. Acceptance evidence

The test report must include:

- exact fixture source and generated GLB hash;
- compiler, build configuration and test command;
- source Node hierarchy and selected scene;
- Skin joint ordinal-to-source Node-to-internal JointIndex mapping;
- serialized IBM values and accessor metadata;
- maximum matrix error, maximum position error and RMS position error;
- reference Mesh Node vs reused Mesh Node results;
- explicit outcome for every malformed fixture;
- normal policy and geometric-normal comparison;
- confirmation that the CPU oracle does not call production palette code.

No synthetic fixture run may be described as a real production asset test. A GLB parser test is not a deformation/runtime test.

## 10. Non-claims and approval

This document does not claim that:

- any fixture GLB has been generated;
- the CPU oracle exists or has been executed;
- current `BindPose` or `PoseBuffer` supports glTF SkinBinding;
- current GLB importer supports explicit IBM or Node-selected Skin;
- real VRM/GLB assets have passed skin deformation validation;
- PR #29 or PR #34 has been approved.

**Status: PROPOSED — NOT APPROVED.**
