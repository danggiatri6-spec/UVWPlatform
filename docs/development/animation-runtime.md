# UVW Avatar Animation Runtime

## Status

The first standalone C++20 runtime slice is implemented under `modules/avatar-animation`.
It includes clip sampling, local-pose blending, clip validation, a deterministic transition state machine, and a minimal validated animation graph evaluator.

## Implemented

- `AnimationClip` with per-joint translation, rotation, and scale keyframes.
- Linear vector interpolation and quaternion SLERP.
- Clamp and loop playback time modes.
- Sampling into a caller-provided local-pose buffer, preserving bind-pose values for unanimated channels/joints.
- Weighted local-pose blending.
- Per-joint masked layer blending for upper-body/lower-body style overlays; missing mask entries default to zero influence.
- Clip validation for finite duration/key values, strictly increasing key times, key times within clip duration, nonzero finite quaternions, and duplicate joint tracks.
- Transactional sampling: a failed sample leaves the caller's output pose unchanged.
- `AnimationStateMachine` with explicit state IDs, configured transitions, timed cross-fades, and blend-weight reporting.
- `AnimationGraph` with Clip, Blend, and Output nodes, numeric node IDs, reference validation, cycle detection, memoized evaluation, and transactional output.
- Standalone CMake target and dependency-free test executable.

## Animation graph contract

- A Clip node references a clip by index in the caller-owned clip array.
- A Blend node evaluates two input nodes and performs a weighted override blend; weight 0 selects input A and weight 1 selects input B.
- An Output node identifies the graph's single output source.
- All graph nodes are validated, including disconnected nodes. Duplicate IDs, missing references, invalid clip indices, invalid blend weights, multiple/missing output nodes, and cycles are rejected.
- One shared time value is supplied to all clip nodes in this increment. Per-node time scaling, offsets, parameters, and event-driven evaluation are not yet implemented.
- Graph evaluation memoizes each node within one evaluation call. It does not persist pose caches between frames and does not own clips or bind-pose storage.
- Graph evaluation is transactional: malformed graph data or a failed clip sample leaves the caller's output pose unchanged.

## State machine contract

- The state machine stores state IDs and transition timing only; it does not own clips or poses.
- The caller maps `active_state()` and `target_state()` to clips, samples both clips, and blends the resulting local poses using `blend_weight()`.
- A transition is accepted only when a matching `from -> to` edge is configured.
- A second transition request is rejected while a cross-fade is in progress.
- Zero-duration transitions switch immediately.
- State IDs are stable numeric identifiers; display names and source-format names belong in import/configuration layers.

## Deliberately not implemented yet

- Graph serialization, graph editing tools, and runtime graph hot-reload.
- Conditional transition expressions, triggers, and parameter blackboard.
- Per-node playback speed/time offset and independent clip clocks.
- Additive animation layers (the current masked blend is a non-additive override blend).
- Retargeting, IK, root-motion extraction, animation events, and compression.
- Direct integration with the existing Avatar Runtime / Render Bridge.

## Design boundaries

- C++20 only; no Qt, V8, OpenGL, renderer, or viewer dependency.
- Joint references are numeric indices. Importers must map source skeleton identifiers to the target skeleton's stable joint indices before runtime sampling.
- Pose values in this module are local-space transforms. Absolute-pose solving remains the responsibility of the skeleton runtime.
- The caller owns bind pose, clips, and output storage.

## Build and test

From this directory:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The GitHub file-writing operation does not execute a compiler. Windows/MSVC and the project's supported CI toolchains must run these commands before this module is considered build-verified.

## Known limitations / next increment

- Define the shared math and coordinate-system contract with Avatar Skeleton before direct integration.
- Add graph parameters and conditional transitions; the current masked blend is a pose-layer primitive, not yet a full additive animation layer system.
- Add long-duration and fuzz tests for malformed imported clips.
- Add explicit local-to-absolute pose evaluation through the canonical skeleton runtime; this module intentionally does not duplicate skeleton hierarchy logic.
