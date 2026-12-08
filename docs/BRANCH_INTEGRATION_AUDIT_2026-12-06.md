# Branch Integration Audit — 2026-12-06

Repository: `danggiatri6-spec/uvw`
Current integration candidate: `feature/platform-world-runtime-core`
Current head when recorded: `06622fbc62cdd65104b86e60fa8f87e50ae11b28` (subsequently advanced by documentation/header cleanup commits)

## Findings

### Main is a stale base, not a competing implementation

- `main`: `5cc63930d6bc39c557426bb8a386f08fb789bb0b`
- `feature/mpfb2-glb-morph-import`: 635 commits ahead of main, 0 behind.
- `feature/platform-world-runtime-core`: 647 commits ahead of main, 0 behind.
- `feature/platform-world-runtime-core` is a direct descendant of `feature/mpfb2-glb-morph-import`; at the audit point it added 12 commits and 9 files (World Core, CMake registration, and CI changes). Later integration work added the README, portable presets, regression-test repairs, and documentation alignment.

The 635/647 values are Git commit ancestry counts from the old main base. They do not mean 635/647 independent feature branches or files. Review the incremental diff against the correct parent branch.

### Branches already contained by the integration candidate

The following branch tips are ancestors of `feature/platform-world-runtime-core` at the audit point:

| Branch | Integration candidate is ahead by |
|---|---:|
| `feature/animation-runtime-core` | 540 commits |
| `feature/avatar-animation-runtime-unification` | 508 commits |
| `feature/overte-live-animation-integration` | 507 commits |
| `feature/spatial-core-bounds-query` | 508 commits |
| `feature/mpfb2-glb-import` | 500 commits |
| `feature/mpfb2-glb-morph-import` | 22 commits |
| `feature/v0-viewer` | 503 commits |

These are not independent missing features to merge again. In particular, the `feature/spatial-core-bounds-query` branch tip is in the integration candidate's history, but the current source tree still has no `spatial_core` module; the branch's existence/name must not be mistaken for a completed platform spatial index.

### Diverged branches requiring separate review

| Branch | Candidate-only commits | Branch-only commits | Action |
|---|---:|---:|---|
| `feature/avatar-render-bridge-core` | 570 | 40 | Compare unique changes; do not merge wholesale |
| `feature/gltf-animation-import` | 508 | 51 | Compare unique changes; do not merge wholesale |
| `feature/motion-spec-c1` | 507 | 1 | Inspect the one branch-only commit |
| `feature/retargeting-remediation` | 508 | 138 | Review independently; likely substantial unique work |
| `feature/terrain-height-layer-system` | 657 | 4 | Review the four unique commits |
| `feature/world-runtime-foundation` | 657 | 16 | Duplicate World Core line created from old main; do not continue in parallel |

No branch was deleted and no PR was merged as part of this audit.

## Controlled integration path

1. Use `feature/platform-world-runtime-core` as the temporary integration candidate.
2. PR #13 integrates its incremental diff into `feature/mpfb2-glb-morph-import`; it does not target main.
3. Keep PR #13 draft until Ubuntu and Windows configure/build/CTest both pass.
4. After PR #13 is reviewed and merged, update PR #11's source branch and continue the controlled promotion toward main.
5. Do not merge PR #12 (`feature/world-runtime-foundation`) as a second World Core implementation. Close/archive it only after confirming PR #13 contains the required code.
6. Review diverged branches by their branch-only commits and file diffs; never merge a branch solely because its name sounds relevant.

## Architecture guardrails before further world-runtime expansion

- Keep `world_core` limited to platform-neutral identity/coordinate/transform contracts until the Overte kernel audit is complete.
- Audit Overte EntityTree/Octree, Region/Domain authority, Avatar Mixer, packet replication, and renderer lifecycle before implementing replacement ECS, AOI, or a second Viewer.
- First playable client should use the Overte host/renderer path while the SDL3 + Vulkan/RHI path remains a measured comparison spike under ADR-003.
- Initial deployment is centrally operated. Do not implement decentralized land ownership or user-hosted regions in the first milestone; preserve adapter boundaries for future approved regional operators and jurisdiction policy.

## Validation status

The integration candidate's latest Linux CI run is the authoritative Linux result for the commit it built. Windows must be checked independently; do not promote this branch based on Linux-only success.
