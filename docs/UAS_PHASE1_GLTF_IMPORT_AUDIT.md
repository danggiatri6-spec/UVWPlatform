# UAS Phase 1 / GLB Importer Audit

**Status:** AUDIT COMPLETE — IMPLEMENTATION GATES OPEN  
**Audit date:** 2026-12-08  
**Baseline:** Project technical development document, Chapters 18–19 and current repository main; PR #31 integration branch and PR #29 design proposal inspected.  
**Scope:** Architecture compliance, GLB/VRM importer correctness, data loss risks, tests, and release readiness. This document records findings; it does not approve the importer or canonical rig.

## 1. Executive result

The current implementation is useful prototype work, but it is **not ready to merge as production GLB/VRM support** and does not establish completion of Phase 1 or Phase 1.5.

The highest risks are:
1. Skin selection is still hard-wired to `skins[0]`; mesh-node `skin` references are not represented.
2. Non-joint intermediary node transforms are lost when building the skeleton. General node hierarchy and mesh-instance transforms are not stored in `AvatarAsset`.
3. The current importer still cannot represent repeated Node-to-Mesh instances or independent Node Morph weights.
4. Additional influence sets are now rejected explicitly, but are not yet imported.
5. Invalid skin influences and normalized-attribute test expectation defects have been corrected in the PR #31 integration branch, but the fixes have not been built or tested.

## 2. Source-document requirements

The project technical document defines the following gates:

- Chapter 18, paragraphs 640–647: one Universal Avatar System; external formats convert at the import boundary to one internal asset/runtime model.
- Paragraphs 694–729: distinct `AvatarAsset`, `AvatarInstance`, and immutable `AvatarFrameState` layers.
- Paragraphs 758–760: Architecture Gate requires real VRM, classic SL Bento, and ordinary glTF assets in one headless test path, including animation, IK, expression, Morph, clothing and network serialization; joint position error below 0.0005 m; no Qt/QObject/OpenGL dynamic dependency.
- Paragraphs 761–768: staged implementation, including specification freeze before subsystem rollout.
- Paragraphs 1412–1417: build the independent C++20 Core first, create unified importer infrastructure, and validate with `avatar-inspector`; then integrate real external formats progressively.
- Paragraphs 1420–1445: Phase 1 is limited to Core, Skeleton, Import Infrastructure and `avatar-inspector`; VRM/glTF/SL adapters are Phase 1.5.
- Paragraphs 1491–1518: all importers use the unified importer/builder/diagnostics path; failed parsing must not silently discard data.
- Paragraphs 1520–1538: `avatar-inspector` behavior and eight Phase 1 tests.
- Paragraphs 1545–1568: ten delivery artifacts and formal Phase 1 review must precede Phase 1.5.

**Audit interpretation:** Real GLB importer development is Phase 1.5 work under this document. Its existence is not evidence that Phase 1 has passed. Do not mark Phase 1 or Phase 1.5 complete without their respective evidence packages.

## 3. Findings

### F-01 — Skin selection is not associated with the source mesh node
**Severity: Critical**

The importer reads the first entry of `skins[]` and builds one `skinJointNodes` list. It does not resolve each mesh-bearing Node's `skin` reference. The resulting `SkinningData` is created per imported primitive against that one list.

**Impact:** An asset with multiple skins, or a mesh node whose skin is not index 0, can be bound to the wrong skeleton. The imported asset model cannot currently preserve the source association.

**Required action:** Implement the M1/M2 asset/runtime representation and M3 importer mapping from PR #29, or reject unsupported skin associations explicitly. Never silently apply `skins[0]` to every skinned primitive.

### F-02 — Non-joint intermediary transforms are dropped
**Severity: Critical**

During skeleton extraction, the importer only uses a parent transform when the parent node is itself listed in `skin.joints`. If a joint is parented through a non-joint node, that intermediary node's transform is omitted from the joint's local bind transform.

**Impact:** Bind pose and skin deformation can be incorrect even when all skin joint indices are valid.

**Required action:** Preserve the full node hierarchy and compute joint local transforms relative to the nearest included joint while composing every intervening node transform; validate against absolute bind matrices. This belongs with scene-node import, not a name-based patch.

### F-03 — General Node / Mesh instance graph is not represented
**Severity: Critical**

`AvatarAsset` currently stores primitive `MeshData`, skinning and Morph targets, but no general scene-node hierarchy or mesh-instance records. The importer iterates `meshes[]` and primitives directly. Ordinary Node transforms and repeated Node references to one Mesh are not preserved.

**Impact:** Node transforms and instance-specific state can be lost. A shared Mesh referenced by multiple Nodes cannot have independent Node Morph weights.

**Required action:** Review and approve PR #29 M0, then implement SceneNodeData / MeshInstanceData (M1), per-instance runtime state (M2), and importer mapping (M3). Keep the Node-weight rejection until the acceptance gate is met.

### F-04 — Additional skin influence sets are not imported
**Severity: High — silent-drop risk corrected; full support pending**

The importer consumes only `JOINTS_0` and `WEIGHTS_0`. It now rejects additional numbered sets such as `JOINTS_1 / WEIGHTS_1` with an explicit diagnostic instead of silently ignoring them.

**Impact:** Assets with more than four influences per vertex are not yet supported, but the limitation is now visible to callers.

**Required action:** A later importer milestone may merge all paired numbered sets in order, with strict matching/count/type validation. Until then, retain explicit rejection.

### F-05 — Invalid skin influences previously fell back to joint 0
**Severity: High — corrected in PR #31 branch, verification pending**

The previous code skipped an out-of-range positive-weight joint index and used a synthetic joint-0 influence when no valid influence remained. That could turn malformed input into plausible but incorrect skinning.

The integration branch now rejects non-finite/negative weights, positive-weight joint indices outside the selected skin, unresolved joint mappings, and vertices with no valid positive influence. A regression case was added for an invalid weighted joint index.

**Status:** Source and test edits are present on PR #31; no build or test execution has verified them.

### F-06 — Normalized integer test expectations were inconsistent
**Severity: High — corrected in PR #31 branch, verification pending**

The fixture uses UINT8 normalized UV values and UINT16 normalized skin weights. Two assertions had been transposed: the UV assertion expected a UINT16 ratio, while the first skin weight assertion expected a UINT8 ratio.

The assertions now match the fixture:
- UV x: 128 / 255
- Skin weight 0: 32768 / 65535
- Skin weight 1: 32767 / 65535

**Status:** Test source corrected; no test execution has verified the result.

### F-07 — BufferView buffer reference was not mandatory
**Severity: High — corrected in PR #31 branch, verification pending**

The resolver now requires an explicit `bufferView.buffer` value and accepts only embedded GLB buffer index 0. A regression case mutates the required property away and expects import failure.

**Impact:** The previous behavior could accept malformed glTF by inferring buffer 0.

**Status:** Source and test edits are present; no build or test execution has verified them.

### F-08 — Import coverage is synthetic and materially narrower than the acceptance gate
**Severity: Critical for release readiness**

The PR #31 tests construct small synthetic GLB fixtures. They do not demonstrate:
- real VRM 0.x/1.0 asset acceptance;
- real generic glTF asset acceptance;
- classic SL Bento import;
- repeated Node references to one Mesh with different Morph weights;
- multiple skins or non-joint intermediary nodes;
- animation, IK, expressions, clothing, replication and the 0.0005 m gate.

**Required action:** Keep the PR Draft. After data-model and importer fixes, run a real-asset headless fixture suite and publish diagnostics and numerical comparisons.

### F-09 — Validator did not fully validate all imported Morph vector channels
**Severity: Medium — correction submitted in PR #33, verification pending**

The main-branch validator checked finite POSITION deltas, but checked only the count (not finite values) for Morph normal/tangent deltas. It also checked tangent vertex count but not tangent finiteness on base MeshData.

PR #33 adds finite checks for base MeshData tangents and optional Morph normal/tangent deltas, plus negative tests for NaN and infinity.

**Status:** Source and test edits are present in Draft PR #33. No build or test execution has verified them.

### F-10 — Phase 1 completion evidence is not established by current PRs
**Severity: Critical for phase governance**

The current audit found no current-head GitHub Actions runs for PR #31. The integration PR is still Draft. No evidence was provided in this audit for the complete ten-item Phase 1 delivery package in paragraph 1556 or formal acceptance in paragraph 1568.

**Required action:** Do not label Phase 1 accepted or Phase 1.5 production-ready. Collect the build, test, inspector, dependency scan, compiler warning, and build-path evidence required by the source document.


### F-11 — Unsupported base vertex attributes were silently ignored
**Severity: High — silent-drop risk corrected; feature support pending**

The importer previously consumed only POSITION, NORMAL, TEXCOORD_0, JOINTS_0 and WEIGHTS_0 while MeshData also has tangent, secondary UV and vertex-color storage. The current PR #31 branch now rejects any other base vertex attribute semantic with an explicit diagnostic rather than silently dropping TANGENT, TEXCOORD_1, COLOR_0 or unknown attributes.

**Impact:** Those attributes are not yet imported; assets relying on tangent-space normal mapping, secondary UV sets or vertex colors will fail import until support is implemented.

**Required action:** Implement the required attribute decoders and tests in a dedicated change. Keep explicit rejection until then.

### F-12 — Primitive mode was not checked
**Severity: High — rejection added; regression test pending**

The MeshData validator and importer currently represent triangle index lists. The importer previously ignored the glTF primitive `mode` and treated all primitives as triangles. The PR #31 branch now accepts only mode 4 (TRIANGLES) and returns a diagnostic for other or malformed modes.

**Impact:** Lines, points, strips and fans are not supported; silently treating them as triangles would produce incorrect geometry.

**Required action:** Add a regression test for non-triangle mode rejection before considering this guard complete.

### F-13 — JSON integer fields previously truncated fractional values
**Severity: Medium — corrected in PR #31 branch, verification pending**

The JSON helper's `asInt()` previously cast arbitrary numeric values to `int64_t`, truncating fractional values and risking out-of-range conversion. It now rejects non-finite, fractional and out-of-range values by returning the caller's fallback.

**Impact:** Malformed indices and references could previously be interpreted as a different integer.

**Status:** Source change is present; add focused malformed-index tests and execute the suite.


### F-14 — Canonical rig count and facial-joint scope remain unresolved
**Severity: Critical for UAS specification freeze**

The uploaded project document specifies 65 core joints (paragraph 1149) and 32+ facial skeletal joints (paragraph 1150). The current generated registry on main contains 64 definitions: 22 Core and 42 Extended. Its facial auxiliary set currently contains LeftEye, RightEye, Jaw and Tongue (four entries); ARKit 52 is a separate expression-channel set, not a substitute for facial skeletal joints.

PR #20 records the 65-core versus current-registry conflict as a proposed decision record, but it remains Draft / not approved.

**Impact:** The Canonical Rig and facial-joint contract are not frozen against the uploaded project document. This can affect importer mapping, asset validation, retargeting and future avatar compatibility.

**Required action:** Obtain an explicit architecture-owner decision: either revise the source requirement and approve the 22 Core + Extended design, or provide the complete 65-core joint ID/name/parent specification and reconcile it with stable existing BoneIDs. Do not renumber existing IDs or claim the 65-core gate is met by counting Extended joints.


### F-15 — Material texture resources are not imported
**Severity: Critical for avatar appearance**

The current importer reads material names and a subset of PBR scalar/vector factors, but the source contains no handling for glTF `images`, `textures`, samplers or material texture references such as baseColor, normal, metallic-roughness, occlusion and emissive textures.

**Impact:** A successful import can produce geometry and material factors while losing the actual skin/albedo and other texture resources. This is not sufficient for evaluating a realistic avatar skin or the project's texture/streaming requirements.

**Required action:** Implement image/texture resource extraction, URI and embedded-image handling, sampler mapping, material texture references, resource provenance and validation. Until then, make the limitation explicit and do not describe the result as a complete textured-avatar import.

### F-16 — Animation clips and VRM extension semantics are not parsed
**Severity: Critical for VRM / animation acceptance**

The current importer contains no animation-channel or animation-sampler parsing. VRM detection only checks whether the root JSON has a `VRM` or `VRMC_vrm` extension object; the extension's humanoid mapping and other VRM semantics are not decoded. Canonical bone mapping is currently name-based.

**Impact:** A file can be labelled as VRM by source provenance without importing its VRM humanoid mapping, expression configuration, or animation clips. This does not satisfy the project's stated GLB/VRM animation compatibility or the real VRM acceptance gate.

**Required action:** Implement the relevant VRM 0.x / VRM 1.0 extension adapters and glTF animation channel/sampler conversion at the import boundary, or return clear unsupported-feature diagnostics. Test with real VRM files, not only a synthetic file containing a marker extension.

## 4. PR #29 design review

PR #29 is directionally sound and correctly separates:
- immutable primitive geometry (`MeshData`);
- immutable scene hierarchy and node-to-primitive attachment (`SceneNodeData / MeshInstanceData`);
- per-AvatarInstance mutable instance weights (`RuntimeMeshInstanceState`).

Its Node > Mesh > zero precedence, primitive-local Morph resources, and explicit real-asset acceptance gate are appropriate.

However, PR #29 remains **PROPOSED — NOT APPROVED**. M0 decisions still need formal review:
1. Whether SceneNodeData belongs in AvatarAsset or a shared scene-asset module.
2. Stable asset-local instance ID rules and node/primitive provenance.
3. How AvatarFrameState exposes immutable per-instance Morph values.
4. How skin binding is represented per MeshInstance and how multiple skins map to internal skeletons.

Do not begin M1 source implementation until these decisions are approved. If the architecture owner does not want to wait for approval, any implementation branch must remain Draft and explicitly marked dependent on the proposal.

## 5. PR #31 disposition

PR #31 remains a Draft integration candidate. It must not be merged as production importer support until:
- F-01 through F-03 and F-15 through F-16 remain unresolved; F-04, F-07 and F-11 are explicitly rejected, while F-12 still needs a regression test;
- F-05 and F-06 fixes are built and tested;
- F-09 validator gaps are closed;
- the GLB parser tests run in CI;
- the PR description lists exact supported and unsupported glTF features;
- no false claim is made about real-asset or Architecture Gate completion.

The predecessor PRs #28 and #30 should not be merged independently while #31 is the integration candidate.

## 6. Recommended development sequence

1. **Audit fixes (current):** keep PR #31 Draft; fix incorrect tests and stop silent skin influence fallback. These edits are already present on the integration branch but unverified.
2. **Specification freeze:** resolve F-14 and PR #20 before claiming Canonical Rig compliance.
3. **M0 architecture approval:** review PR #29 and decide the four items in section 4.
4. **M1 asset model:** implement SceneNodeData / MeshInstanceData, validation and isolated asset-model tests.
5. **M2 runtime state:** add per-instance Morph state and immutable frame snapshot representation.
6. **M3 importer:** preserve node hierarchy, matrix/TRS transforms, Node > Mesh > zero weights, and explicit skin association.
7. **Importer hardening:** reject or support additional influence sets, validate buffer references and all typed data, complete Morph vector validation.
8. **Validator hardening:** review PR #33 and execute its non-finite vector tests.
9. **Real asset acceptance:** test real generic glTF and VRM assets; keep SL Bento as a separate required adapter/gate.
10. **Only then** proceed to MakeHuman target conversion or Canonical Body selection.

## 7. Verification boundary

This audit used source-document paragraphs and GitHub source/test read-back. It did **not** run a local C++ build, CTest, Python tests, or real-asset importer suite. Source edits on PR #31 are not test results. No Phase 1 or Architecture Gate pass is claimed.


## 8. Follow-up audit delta (2026-12-08)

This section records findings and changes made after the initial audit. It does not supersede the verification boundary in §7.

### 8.1 Additional findings

| ID | Finding | Severity | Action |
|---|---|---|---|
| F-17 | MiniJsonParser previously did not decode JSON Unicode escapes, accepted unknown escapes, and silently retained the first duplicate object key | High | Fixed on PR #31; added Unicode/surrogate-pair and duplicate-key regression test |
| F-18 | AvatarAssetValidator checked vertex-color count but not the finiteness of its four components | Medium | Fixed on PR #33; added NaN vertex-color regression test |
| F-19 | PR #29 initially proposed a non-TRS/shear matrix as a valid glTF Node test case | Medium | Corrected in PR #29 M0 addendum; invalid glTF matrices must be rejected |
| F-20 | PR #29 did not distinguish original glTF node indices from dense internal node-record indices, and its uint32 MeshInstance ID had no collision-free allocation rule | High | Clarified in PR #29 M0 addendum |

### 8.2 Current follow-up code state

- PR #31 now decodes JSON Unicode escapes, including valid UTF-16 surrogate pairs, emits UTF-8, and rejects invalid escapes, unescaped control characters, isolated surrogate code units and duplicate object keys.
- PR #33 now checks finiteness of base vertex colors in addition to base tangents and Morph normal/tangent deltas.
- PR #29 now specifies source/internal node index separation, scene membership policy, collision-free asset-local identity, valid TRS matrix handling, Node-selected SkinBinding requirements, non-joint ancestor transforms, and stricter M1 acceptance criteria.

All changes above were committed and GitHub-read-back verified. They have **not** been built or executed locally. The current heads of PRs #31 and #33 have no associated GitHub Actions runs.

### 8.3 Updated gating decision

- Keep PR #20 open until the 65-core versus 22-core-plus-extended Canonical Rig decision is explicitly approved.
- Keep PR #29 as a proposal; M1 code must remain dependent on approval of the revised M0 model.
- Keep PR #31 Draft; it is a hardened partial importer, not a complete glTF/VRM adapter.
- Keep PR #33 Draft until its tests run in CI or a verified local build.
- Do not claim Phase 1 completion or Phase 1.5 real-asset acceptance based on source read-back alone.


### 8.4 JSON parser follow-up findings (2026-12-08)

| ID | Finding | Severity | Action |
|---|---|---|---|
| F-21 | Numeric tokens were delegated directly to `strtod`, which can accept forms outside the JSON number grammar (for example leading plus, leading zeroes, or missing fraction/exponent digits) | High | PR #31 now validates the JSON number grammar before `std::from_chars`; regression cases cover invalid forms and valid exponent notation |
| F-22 | `std::isspace` accepted vertical tab and form feed as JSON whitespace, although JSON permits only space, tab, LF and CR | Medium | PR #31 now recognizes only the four permitted whitespace characters; regression tests cover rejected and accepted cases |
| F-23 | Unescaped non-ASCII bytes in JSON strings were copied without UTF-8 validation | High | PR #31 now validates UTF-8 scalar sequences and rejects malformed continuation bytes, overlong forms, surrogate encodings and values above U+10FFFF; tests cover valid raw UTF-8 and malformed sequences |

The F-21 through F-23 changes are committed to PR #31 and GitHub-read-back verified. They have not been compiled or executed. The latest PR #31 head has no associated GitHub Actions run. These parser hardening changes do not expand the importer's supported glTF feature set and do not satisfy the real-asset or Architecture Gate requirements.


### 8.5 Skin binding and node hierarchy follow-up (2026-12-08)

A source review of the current PR #31 importer implementation found additional correctness gaps. These are findings, not approved implementation changes:

| ID | Finding | Severity | Evidence / consequence | Required disposition |
|---|---|---|---|---|
| F-24 | The importer reads only `skins[0]` and does not reject additional skin objects | Critical | Joint ordinal lookup is built from the first skin only; assets containing multiple skins can be accepted while later skin definitions are ignored | Until per-instance SkinBinding exists, explicitly reject assets with more than one skin; later implement per-node/per-instance skin association |
| F-25 | The importer does not associate a mesh instance's Node `skin` property with its selected skin | Critical | Skinning is generated while iterating mesh primitives, using the single global first-skin joint list; the node-to-mesh instance relationship is not represented | Require Node/MeshInstance/SkinBinding model before accepting skinned scene instances; do not apply one global skin to all primitives |
| F-26 | Non-joint intermediary Node transforms are not preserved in the imported deform skeleton hierarchy | High | Parent relationships are considered only when the direct parent is also in the selected skin's joints array; a non-joint parent is skipped and the joint is attached as a root, losing ancestor transform contribution | Preserve the complete node transform chain or compute an explicitly validated equivalent joint-local transform; test a non-joint intermediary between joints |
| F-27 | `skin.inverseBindMatrices` is not read or represented by the current importer path | Critical | The imported SkinningData stores per-vertex joint weights only; no skin-specific inverse-bind matrix array is populated | Add explicit SkinBinding inverse-bind data and validate accessor count/type/order against the selected skin's joints; when absent, follow the glTF-defined identity default |

The source path currently creates one skeleton from the first skin, maps JOINTS_0 ordinals through that first skin's joint list, and creates SkinningData while iterating mesh primitives. It does not create SceneNodeData or MeshInstanceData and does not read a skin's inverseBindMatrices property. This makes the present implementation a constrained single-skin mesh importer, not a correct general skinned-scene importer.

**Safety gate:** until F-24 through F-27 are resolved, PR #31 must not be described as supporting general multi-skin or scene-instanced skinned glTF/VRM assets. A conservative interim policy is to reject unsupported combinations explicitly rather than return a seemingly successful but incorrectly bound AvatarAsset.

These findings are based on GitHub source read-back only. No local build, CTest, CI run, or real-asset validation was performed in this review.


### 8.6 Conservative skin-import rejection hardening (2026-12-08)

PR #31 now adds explicit fail-closed checks for unsupported skin constructs:

| ID | Guard | Diagnostic |
|---|---|---|
| F-28 | Reject more than one skin until per-instance SkinBinding is represented | `GLB-SKIN-09` |
| F-29 | Reject `skin.inverseBindMatrices` rather than silently discarding it | `GLB-SKIN-10` |
| F-30 | Reject Node-level `skin` selection until Node/MeshInstance/SkinBinding association exists | `GLB-SKIN-11` |
| F-31 | Reject a skin joint whose direct parent is not in the same skin joint list, because intermediary transform chains are not preserved | `GLB-SKIN-13` |
| F-32 | Reject out-of-range or duplicate skin joint node indices | `GLB-SKIN-12`, `GLB-SKIN-14` |

Regression fixtures were added for multiple skins, duplicate joint nodes, inverse bind matrix presence, Node skin selection, and a non-joint intermediary parent. The tests rebuild the GLB container after JSON fixture edits so JSON/BIN chunk lengths and offsets remain valid.

This is intentionally conservative: it narrows the accepted skinned-GLB subset and does not implement the missing SkinBinding model. It does not establish support for general skinned glTF/VRM. The baseline fixture remains a synthetic single-skin case without Node skin binding or explicit inverse bind matrices.

**Verification status:** source and test files were committed and read back from GitHub. No local compilation, CTest execution, CI run, or real-asset validation is claimed.


### 8.7 SkinBinding transform-space contract and repository model gap (2026-12-08)

PR #29's proposal now contains a mathematical SkinBinding addendum based on Khronos glTF 2.0 §3.7.3:

```text
P_k(t) = inverse(G_meshNode(t)) * G_joint_k(t) * inverseBindMatrix_k
S_v(t) = sum_k(weight[v,k] * P_k(t))
p_world(t) = G_meshNode(t) * S_v(t) * vec4(p_mesh, 1)
```

The bind-pose invariant is `P_k(bind) = identity` within a declared numerical tolerance. Every ordinary intermediary node in the source node hierarchy must contribute to the evaluated global joint transform.

The current `SkinningData` source structure stores only mesh association, CSR vertex influence offsets and internal `JointIndex` influences. It does not represent source Skin identity, ordered source joint nodes, per-skin inverse-bind matrices, mesh-node binding, or common-root/scene provenance. The existence of AvatarAsset::bindPose and deformSkeleton does not prove equivalence to glTF's per-Skin inverse-bind relationship.

Important glTF conformance details recorded in the design:
- inverseBindMatrices accessor must be FLOAT/MAT4 and its count must be **greater than or equal to** the skin joint count (the first N entries follow skin.joints order);
- if inverseBindMatrices is omitted, glTF defines one identity matrix per joint;
- the Skin joint list must have a valid common hierarchy root; when skin.skeleton is present, its relationship to that root and the scene must be validated;
- JOINTS_n values are ordinals into the selected Skin's joints array and must be mapped to internal deform JointIndex values;
- all JOINTS_n/WEIGHTS_n sets must be handled consistently; silently dropping later influence sets is not acceptable;
- non-negative weights, unique non-zero joint influence per vertex, and glTF weight-sum requirements must be validated.

This is a design/audit update only. No SkinBinding implementation, local build, CTest, CI, or real-asset validation is claimed.


### 8.8 BindPose / SkeletonDefinition / SkinBinding separation review (2026-12-08)

Source files reviewed:
- `source/avatar_core/include/uvw/avatar/BindPose.hpp` and `source/avatar_core/src/BindPose.cpp`;
- `SkeletonDefinition.hpp/.cpp` and `SkeletonValidator.cpp`;
- `PoseBuffer.hpp/.cpp`;
- `source/avatar_asset/include/uvw/asset/SkinningData.hpp`;
- `AvatarAsset.hpp` and `AvatarAssetValidator.cpp`;
- `CanonicalReferencePose.hpp` and `CanonicalReferencePose.cpp`.

Confirmed behavior:
- BindPose derives skeleton model-bind matrices from the represented joint-only hierarchy and stores their inverses.
- PoseBuffer computes each skin matrix as current joint model matrix multiplied by the BindPose inverse matrix; no Mesh Node global transform is an input.
- SkeletonDefinition does not preserve ordinary source scene nodes, source node IDs, source Skin order or Mesh Node relationships.
- AvatarAsset has one BindPose for its deformSkeleton and per-Mesh SkinningData vertex influences; no independent source Skin binding record exists.
- Asset validation does not check source Skin identity, IBM count/order, Mesh Node-to-Skin selection or per-instance palette requirements.
- CanonicalReferencePose is distinct and must remain so.

The current BindPose inverse matrix is equivalent to a glTF inverse-bind matrix only in the special case where the source Mesh Node bind global transform is identity in the same coordinate space. General glTF requires:
`IBM_k = inverse(G_joint_bind[k]) * G_mesh_bind`.
The runtime palette is per Mesh Instance:
`inverse(G_meshNode_current) * G_joint_current[k] * IBM_k`.

The design now proposes three separate ownership levels:
1. SkeletonDefinition = normalized deform-joint topology/local bind transforms;
2. BindPose = shared skeleton-space reference pose/matrices;
3. SkinBindingData = immutable per-source-Skin joint order, mapping and inverse-bind matrices.

MeshInstanceData references the SkinBinding and carries the Mesh Node transform association. Palette generation is per Mesh Instance, even when multiple Mesh Nodes share one Skin.

The existing PoseBuffer API must not be represented as a full glTF mesh-instance skinning implementation. This is a design/audit update only; no source implementation, local build, CTest, CI or real-asset validation is claimed.


### 8.9 Latest PR #31 production-path re-audit (2026-12-08)

This re-audit reads the current integration/gltf-morph-accessor-hardening source, not only the earlier audit prose. It supersedes stale wording in §1 and §8.5–§8.6 where those sections describe guards that have since been added.

#### Current fail-closed behavior confirmed in source

| Earlier finding | Current source behavior | Correct status |
|---|---|---|
| F-24: multiple Skin objects could be accepted while only skins[0] was used | Before reading skins[0], the importer rejects skins[] with more than one entry using GLB-SKIN-09 | Interim guard present; multi-Skin import unsupported |
| F-25: Node skin association was not represented | Any Node containing a skin property is rejected using GLB-SKIN-11 | Fail-closed guard present; Node-to-Skin import unsupported |
| F-26: non-joint intermediary parents could be dropped | A skin joint whose direct parent is not in the same Skin joint list is rejected using GLB-SKIN-13 | Fail-closed guard present; intermediary transform support absent |
| F-27: explicit inverse bind matrices could be discarded | A Skin containing inverseBindMatrices is rejected using GLB-SKIN-10 | Fail-closed guard present; explicit IBM import unsupported |

The source also rejects out-of-range and duplicate joint-node indices using GLB-SKIN-12 and GLB-SKIN-14.

These guards are important data-loss protections. They do not mean that the corresponding glTF capabilities have been implemented.

#### F-33 — Current importer rejects every conforming skinned Node instance

**Severity: Critical for skinned-GLB feature availability**

The early Node scan returns GLB-SKIN-11 whenever any Node has a skin property. In glTF, a skinned mesh instance is represented by a Node that references both mesh and skin. Consequently, a conforming skinned scene reaches this rejection before mesh primitive decoding.

The later code that reads skins[0], maps source joint ordinals through nodeToJoint, and constructs per-primitive SkinningData is therefore not an end-to-end path for a conforming skinned Node instance. It can only be reached by a structurally incomplete/non-conforming fixture that supplies Skin data and vertex joint attributes without a Node skin binding.

**Disposition:** Keep GLB-SKIN-11 until Node/MeshInstance/SkinBinding data is implemented. Describe PR #31 as a static-mesh/partial-importer path with conservative skin guards, not as a functioning skinned-avatar importer.

#### F-34 — glTF Node matrix transforms are not decoded or rejected

**Severity: Critical before enabling skinned scene nodes**

The joint import path reads translation, rotation, and scale fields into a local Transform. The current importer source has no matrix property handling and no explicit diagnostic for a Node that supplies matrix.

glTF Nodes may provide either matrix or TRS. If a source joint uses matrix, the current code does not preserve that transform. A later implementation must parse a valid glTF matrix, validate that it is decomposable into the supported TRS representation where required by the project contract, and reject unsupported/non-TRS cases explicitly. It must also enforce the glTF rule that matrix and TRS properties cannot be supplied together.

**Disposition:** Add a dedicated Node transform decoder/validator before enabling GLB-SKIN-11 removal. Include valid matrix decomposition/recomposition tests and invalid matrix/TRS-conflict tests.

#### F-35 — skin.skeleton and source scene membership are not represented

**Severity: High**

The current importer does not read skin.skeleton, does not preserve source Scene membership, and does not create a source Node graph. It builds a parent map from all nodes[].children and builds a joint-only skeleton from the first Skin's joint list. Mesh data is created by iterating meshes[] and primitives, not by resolving active Scene Node instances.

**Impact:** The importer cannot validate Skin common-root provenance against the selected Scene, distinguish source Node identity from dense internal records, or preserve one source Mesh referenced by multiple Nodes. The absence of these records also prevents a correct per-instance SkinBinding contract.

**Disposition:** Implement the approved scene graph / MeshInstance model from PR #29 before enabling arbitrary Node-to-Skin associations. Validate skin.skeleton when present and preserve enough source provenance to diagnose scene/root mismatches.

#### F-36 — The current BindPose builder is not a substitute for glTF inverseBindMatrices

**Severity: Critical when Skin import is enabled**

AvatarAssetBuilder::build() derives one BindPose from the imported joint-only SkeletonDefinition. BindPose::buildFromSkeleton() computes inverse joint model-bind matrices in the internal skeleton coordinate space. It does not consume a source Skin's IBM accessor or source Mesh Node bind transform.

glTF defines an omitted inverseBindMatrices property as identity matrices, while an explicit IBM accessor is ordered by skin.joints. Therefore, simply removing GLB-SKIN-10 and allowing the builder-generated BindPose to stand in for the source data would be incorrect in general.

**Disposition:** Keep BindPose and SkinBindingData as separate concepts. Import the source IBM exactly (or synthesize the glTF-defined identity array when the property is absent), retain source joint ordinal mapping, and validate the resulting final world-space deformation against the CPU oracle before accepting skinned Nodes.

#### Production data-model gap confirmed

Current repository structures read in this audit:

- AvatarAsset contains one deformSkeleton, one bindPose, primitive meshes, and a vector of SkinningData.
- SkinningData contains meshIndex, resource ID, CSR influence offsets and internal JointIndex influences only.
- SkeletonDefinition contains ordered joint definitions and a name lookup; it does not contain ordinary glTF Nodes or source Node indices.
- MeshData contains primitive geometry but no source glTF Mesh index, Node instance identity, local/world transform, or selected Skin reference.
- AvatarAssetValidator validates CSR influence layout and JointIndex ranges, but cannot validate source Skin identity, source joint order, IBM count/order, Node-to-Skin selection, or per-instance scene transforms.

This confirms that PR #40's fixture/CPU oracle currently tests a mathematical contract external to the production import path. The next meaningful implementation milestone is not another oracle expansion; it is the approved immutable asset representation for source Nodes, MeshInstances and SkinBindings, followed by importer integration tests that feed the same GLB fixture through the production importer.

#### Updated disposition

1. Keep GLB-SKIN-09 through GLB-SKIN-14 fail-closed guards until the corresponding data representation and importer tests exist.
2. Do not remove GLB-SKIN-11 as a quick patch. Its removal without MeshInstance/SkinBinding representation would turn a safe rejection into a likely silent binding error.
3. Implement Node transform parsing (TRS and valid matrix), scene membership, skin.skeleton provenance, source Skin joint order and IBM semantics as one coherent importer milestone.
4. Connect the deterministic PR #40 fixture to the production importer only after the importer can represent every relevant source relationship. Keep the independent CPU oracle as the expected-value authority.
5. Keep PR #31 Draft and do not claim skinned glTF/VRM support, local build success, CTest success, CI success, or real-asset acceptance.

**Verification boundary:** this section is based on GitHub source read-back of GlbVrmImporter.cpp, AvatarAssetBuilder.cpp, BindPose.cpp, SkeletonDefinition.hpp, SkinningData.hpp, MeshData.hpp, AvatarAsset.hpp and AvatarAssetValidator.cpp. No local compilation, CTest, CI, or real-asset execution was performed.
