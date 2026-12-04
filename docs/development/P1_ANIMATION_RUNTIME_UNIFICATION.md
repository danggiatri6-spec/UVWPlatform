# P1 — Canonical Avatar Animation Runtime Unification

Date: 2026-12-04
Branch: `feature/avatar-animation-runtime-unification`

## Goal

Use one production animation data and pose path for native UVW avatars. Animation clips must address stable canonical `BoneID` values, use the canonical UVW `Transform` / GLM math contract, evaluate against an asset's `CanonicalRigBinding`, and write the resulting complete local pose through `RuntimePoseState` into the instance's `PoseBuffer`.

This increment does not connect the Overte host renderer. It creates the canonical runtime-side pose path that a renderer bridge can consume later.

## Source audit findings

The production Avatar Runtime already had:
- `uvw::runtime::avatar::AnimationClip` and `BoneTrack`, keyed by stable `uvw::avatar::BoneID`;
- `CanonicalRigBinding` to map stable BoneIDs to each asset's actual `JointIndex` order;
- `uvw::avatar::Transform` backed by GLM;
- `RuntimePoseState` owning the per-instance `PoseBuffer`, FK evaluation, and skin matrices;
- `AnimationPlayer` applying a single clip to an `AvatarInstance`.

The independent `modules/avatar-animation` prototype instead used its own Vec3, Quat, Transform, Pose vector, and numeric joint indices. That was a second data contract and did not drive an AvatarInstance.

## P1 implementation

### 1. Canonical clip validation

Added `validateAnimationClip` in the existing runtime clip module:
- finite, non-negative duration;
- nonzero stable BoneID for every track;
- no duplicate BoneID tracks;
- finite key times within clip duration and strictly increasing;
- finite translation/scale values;
- finite, non-zero quaternions.

The runtime graph refuses malformed clips before evaluation.

### 2. Runtime-native animation graph

Added:
- `source/avatar_runtime/include/uvw/runtime/avatar/AnimationGraph.hpp`
- `source/avatar_runtime/src/AnimationGraph.cpp`

Graph nodes are Clip, Blend, and Output. Clip nodes reference canonical runtime `AnimationClip` objects. Clip tracks resolve through the target asset's `CanonicalRigBinding`; missing optional source bones are skipped. Blend nodes use `uvw::avatar::Transform::blend`, not a second math implementation.

Validation rejects duplicate node IDs, invalid node kinds, null/out-of-range clip references, invalid blend weights, missing inputs, multiple/missing outputs, and cycles. Evaluation is transactional: caller output is only replaced after a successful graph evaluation.

### 3. AvatarInstance graph player

Added:
- `source/avatar_runtime/include/uvw/runtime/avatar/AnimationGraphPlayer.hpp`
- `source/avatar_runtime/src/AnimationGraphPlayer.cpp`

`AnimationGraphPlayer` owns a validated graph configuration and shared immutable clip references. It supports play/pause/stop, time, speed, looping, and direct evaluation into an `AvatarInstance`.

The player evaluates from the asset BindPose every time. This prevents stale transforms from a previously played clip from leaking into channels that the current graph does not animate.

### 4. One pose-application boundary

Added `RuntimePoseState::applyLocalPose`:
- requires a complete pose matching the instance joint count;
- validates every transform;
- applies the pose to the instance-local `PoseBuffer`;
- runs FK and computes skin matrices;
- restores the previous pose and recomputes derived matrices if application fails.

Both the existing single-clip `AnimationPlayer` and the new graph player now use this common path. The single-clip player also evaluates from BindPose and rejects malformed clips.

### 5. Tests

Added runtime tests for:
- canonical BoneID track mapping into the target AvatarInstance;
- Clip → Clip → Blend → Output evaluation;
- expected weighted translation;
- bind-pose restoration for joints omitted by the graph;
- invalid graph replacement preserving the previous valid player configuration;
- clip validation and graph rejection of malformed clips.

The existing complete Avatar workspace CI now runs on this branch and on PRs targeting the animation integration branch.

## Production API boundary

Production animation types and runtime ownership are now:
- Clip data: `uvw::runtime::avatar::AnimationClip` / `BoneTrack`;
- stable bone identity: `uvw::avatar::BoneID`;
- asset-specific joint resolution: `uvw::avatar::CanonicalRigBinding`;
- math and pose values: `uvw::avatar::Transform`;
- instance pose storage and derived matrices: `RuntimePoseState` / `PoseBuffer`;
- graph evaluation and playback: `AnimationGraph` / `AnimationGraphPlayer`.

The former `modules/avatar-animation` code remains a standalone prototype/test slice only. It is not the production AvatarInstance animation API and must not become a second live pose owner. Follow-up work should either turn it into import/authoring tooling over the canonical runtime types or retire it after downstream consumers are migrated.

## Overte pose bridge status

The existing source tree already contains an unverified host-side bridge entry point:
`uvw::overte::AvatarModelInstance::applyPose(const RuntimePoseState&)`. Its current implementation reads the canonical local transforms and forwards rotation/translation to Overte `Model::setJointState` on the Model owning thread. It rejects runtime scale changes because this Overte API path only accepts rotation and translation.

The intended call sequence is therefore:

```cpp
if (animationPlayer.update(deltaSeconds, avatarInstance)) {
    overteModelInstance.applyPose(avatarInstance.poseState(), 1.0f, &error);
}
```

This is a source-level integration path only. The optional Overte adapter target and host patches have not yet been compiled against the pinned Overte checkout, and no live Scene motion has been demonstrated.

## Not yet claimed

- No real MakeHuman/VRM animation asset has yet been played through this graph.
- No Overte renderer/host pose update has yet been compiled or run.
- No GPU skinning or live-scene motion has been demonstrated.
- Graph evaluation currently allocates temporary pose/cache containers; persistent compiled graphs and reusable scratch buffers are a performance follow-up.
- Graph blend nodes currently use fixed override weights. Parameters, state-machine graph nodes, per-node clocks, additive layers, retargeting, IK, root motion, and animation events are not included in this increment.

## Validation results (2026-12-04)

<https://github.com/danggiatri6-spec/uvw/actions/runs/47366357665>

- Ubuntu: dependency install, full `source/` configure, build, and CTest — **passed**.
- Windows Server 2025 / MSVC: vcpkg dependency install, full `source/` configure, build, and CTest — **passed**.
- Both platforms ran the complete current Avatar workspace test suite (5 CTest targets), including the new graph playback clock/speed test.
- Added `source/vcpkg-configuration.json` with a pinned vcpkg registry baseline so Windows dependency installation is reproducible.
- The first Windows test attempt exposed an old test fixture writing to the developer-specific `K:/UVW/temp` path. Replaced it with `std::filesystem::temp_directory_path()`; the subsequent Windows and Ubuntu runs both passed.

## Acceptance

The P1 canonical animation graph and pose-application changes are **build- and unit-test-verified on Windows and Ubuntu** in the current Avatar workspace. This does not replace real MakeHuman/VRM asset playback or Overte host/Scene validation.
