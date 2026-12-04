# UVW Avatar Animation Runtime

## Status

Initial standalone C++20 implementation added under `modules/avatar-animation`.
This is a first vertical slice, not the complete animation graph/state-machine milestone.

## Implemented

- `AnimationClip` with per-joint translation, rotation, and scale keyframes.
- Linear vector interpolation and quaternion SLERP.
- Clamp and loop playback time modes.
- Sampling into a caller-provided local-pose buffer, preserving bind-pose values for unanimated channels/joints.
- Weighted local-pose blending.
- Standalone CMake target and dependency-free test executable.

## Deliberately not implemented yet

- Animation graph node evaluation and graph serialization.
- State-machine transition conditions and cross-fade scheduling.
- Additive animation layers and masks.
- Retargeting, IK, root-motion extraction, events, and compression.
- Direct integration with the existing Avatar Runtime / Render Bridge.

## Design boundaries

- C++20 only; no Qt, V8, OpenGL, renderer, or viewer dependency.
- Joint references are numeric indices. Importers must map source skeleton identifiers to the target skeleton's stable joint indices before runtime sampling.
- Pose values in this module are local-space transforms. Absolute-pose solving remains the responsibility of the skeleton runtime.
- The caller owns bind pose and output storage.

## Build and test

From this directory:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The GitHub file-writing operation does not execute a compiler. Windows/MSVC and the project's supported CI toolchains must run these commands before this module is considered build-verified.

## Known limitations / next increment

- Validate keyframe ordering and finite values at asset-build time; runtime currently assumes each channel is sorted by timestamp.
- Add graph/state-machine and cross-fade evaluation after the core sampler is integrated against the actual Avatar Skeleton API.
- Add explicit coordinate-system and quaternion convention tests when the shared math contract is confirmed.
