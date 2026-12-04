# UVW Avatar Animation Runtime

## Status

The standalone C++20 code under `modules/avatar-animation` is now an experimental prototype/test slice, not the production AvatarInstance animation API. Production clip data, bone mapping, math, pose storage, and graph playback live in `source/avatar_runtime` and are documented in [P1 Animation Runtime Unification](P1_ANIMATION_RUNTIME_UNIFICATION.md).

**Validation boundary:** the Animation Graph source is compiled by the library target and its graph-specific tests are registered independently. Passing CI is required before the module is described as build-verified. The Avatar Workspace CI separately validates the `source/` CMake workspace; neither workflow validates the Overte host adapter or real model rendering.

## Implemented

- `AnimationClip` with per-joint translation, rotation, and scale keyframes.
- Linear vector interpolation and quaternion SLERP.
- Clamp and loop playback time modes.
- Local-pose sampling with bind-pose preservation.
- Weighted pose blending and per-joint masked override blending.
- Clip validation and transactional sampling.
- `AnimationStateMachine` with explicit state IDs and timed cross-fades.
- `AnimationGraph` with Clip, Blend, and Output nodes, reference validation, cycle detection, memoized evaluation, and transactional output.

## Animation graph contract

- Clip nodes reference a clip by index in the caller-owned clip array.
- Blend nodes evaluate two inputs and perform weighted override blending (0 selects A; 1 selects B).
- The graph has exactly one Output node; its input is the graph result.
- Duplicate IDs, missing references, invalid node kinds, invalid clip indices, invalid blend weights, multiple/missing output nodes, and cycles are rejected.
- All nodes are validated, including disconnected nodes.
- All clip nodes share one time value. Per-node clocks, parameters, offsets, and event-driven evaluation are not implemented.
- Evaluation memoizes nodes only within one call and does not own clips or bind-pose storage.
- Failed evaluation leaves the caller's output pose unchanged.

## Test coverage

The graph test executable covers:
- Clip → Blend → Output evaluation and weighted pose result.
- Missing node references and out-of-range clip indices.
- Invalid blend weights and unknown node kinds.
- Cycle rejection.
- Transactional failure behavior when a referenced clip cannot be sampled.

The existing animation test executable continues to cover clip sampling, interpolation, pose blending, masked blending, validation, and state-machine transitions.

## Deliberately not implemented

Graph serialization/editing/hot reload; conditional transitions and parameter blackboard; per-node clocks; additive layers; retargeting; IK; root motion; events; compression; direct integration with Avatar Runtime / Render Bridge.

## Production API boundary

- Production clips are `uvw::runtime::avatar::AnimationClip` / `BoneTrack`, keyed by canonical `uvw::avatar::BoneID`.
- Runtime graph evaluation resolves BoneIDs through each asset's `CanonicalRigBinding` and uses `uvw::avatar::Transform`.
- `AnimationGraphPlayer` applies complete local poses through `RuntimePoseState::applyLocalPose` into the per-instance `PoseBuffer`.
- The independent Vec3/Quat/Transform/Pose types below remain prototype-only and must not own live AvatarInstance pose state.

## Design boundaries

- C++20 only; no Qt, V8, renderer, or viewer dependency.
- Joint references are numeric indices and must be mapped to stable target skeleton indices by import/configuration layers.
- Pose values are local-space transforms; hierarchy solving remains the skeleton runtime's responsibility.
- The caller owns bind pose, clips, and output storage.

## Build and test

From this directory:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Animation CI builds/tests this module on Windows and Ubuntu. Avatar Workspace CI configures, builds, and tests the full current `source/` workspace on Ubuntu.

## Known limitations

- Define shared math and coordinate-system contracts with Avatar Skeleton before integration.
- Move validation and allocation out of per-frame graph evaluation before production real-time use.
- Add graph parameters, conditional transitions, fuzz tests, and canonical local-to-absolute pose integration.
