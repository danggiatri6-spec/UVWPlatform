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
3. Additional influence sets (`JOINTS_1 / WEIGHTS_1`, and further numbered sets) are not consumed or explicitly rejected.
4. The existing importer previously skipped invalid positive-weight joint indices and silently substituted joint 0. This was corrected on the PR #31 integration branch, but the fix has not been built or tested.
5. The PR #31 UINT8/UINT16 normalized-attribute regression assertions were inconsistent with their fixture values. The assertions were corrected, but the tests have not been run.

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

### F-04 — Additional skin influence sets are not handled
**Severity: High**

The importer consumes only `JOINTS_0` and `WEIGHTS_0`. The current code does not import numbered additional sets such as `JOINTS_1 / WEIGHTS_1`, despite `SkinningData` being designed for variable influence counts.

**Impact:** Assets with more than four influences per vertex can lose valid influences without a clear failure.

**Required action:** Either merge all paired numbered sets in order, with strict matching/count/type validation, or reject any unsupported additional set with an actionable error diagnostic. Do not silently ignore them.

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

### F-07 — BufferView buffer reference is not mandatory in resolver
**Severity: High**

The accessor resolver validates `bufferView.buffer` only when the property is present. A missing required buffer reference is therefore treated as buffer 0.

**Impact:** Invalid glTF may be accepted rather than diagnosed.

**Required action:** Require an integer buffer index, validate it against the supported GLB buffer set, and reject unsupported external/multiple-buffer layouts explicitly.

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

### F-09 — Validator does not fully validate all imported Morph vector channels
**Severity: Medium**

The current asset validator checks finite POSITION deltas, but checks only the count (not finite values) for Morph normal/tangent deltas. It also checks tangent vertex count but not tangent finiteness on base MeshData.

**Impact:** Non-finite tangent or normal deltas may pass asset validation and reach later processing.

**Required action:** Add finite checks for every imported Morph vector channel and base tangent data, with negative tests.

### F-10 — Phase 1 completion evidence is not established by current PRs
**Severity: Critical for phase governance**

The current audit found no current-head GitHub Actions runs for PR #31. The integration PR is still Draft. No evidence was provided in this audit for the complete ten-item Phase 1 delivery package in paragraph 1556 or formal acceptance in paragraph 1568.

**Required action:** Do not label Phase 1 accepted or Phase 1.5 production-ready. Collect the build, test, inspector, dependency scan, compiler warning, and build-path evidence required by the source document.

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
- F-01 through F-04 and F-07 are addressed or explicitly rejected by importer diagnostics;
- F-05 and F-06 fixes are built and tested;
- F-09 validator gaps are closed;
- the GLB parser tests run in CI;
- the PR description lists exact supported and unsupported glTF features;
- no false claim is made about real-asset or Architecture Gate completion.

The predecessor PRs #28 and #30 should not be merged independently while #31 is the integration candidate.

## 6. Recommended development sequence

1. **Audit fixes (current):** keep PR #31 Draft; fix incorrect tests and stop silent skin influence fallback. These edits are already present on the integration branch but unverified.
2. **M0 architecture approval:** review PR #29 and decide the four items in section 4.
3. **M1 asset model:** implement SceneNodeData / MeshInstanceData, validation and isolated asset-model tests.
4. **M2 runtime state:** add per-instance Morph state and immutable frame snapshot representation.
5. **M3 importer:** preserve node hierarchy, matrix/TRS transforms, Node > Mesh > zero weights, and explicit skin association.
6. **Importer hardening:** reject or support additional influence sets, validate buffer references and all typed data, complete Morph vector validation.
7. **Real asset acceptance:** test real generic glTF and VRM assets; keep SL Bento as a separate required adapter/gate.
8. **Only then** proceed to MakeHuman target conversion or Canonical Body selection.

## 7. Verification boundary

This audit used source-document paragraphs and GitHub source/test read-back. It did **not** run a local C++ build, CTest, Python tests, or real-asset importer suite. Source edits on PR #31 are not test results. No Phase 1 or Architecture Gate pass is claimed.
