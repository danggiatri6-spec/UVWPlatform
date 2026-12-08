# UVW — Universal Virtual World Platform

UVW is a desktop-first, XR-ready virtual-world and user-generated game platform. The repository contains reusable platform runtime modules and integrations; it is not an Avatar-only application.

## Current engineering baseline

The active integration line is `feature/platform-world-runtime-core`. It is based on `feature/mpfb2-glb-morph-import` and adds the first `world_core` primitives. Do not treat the old `main` branch as the current implementation baseline until the integration PR sequence has been reviewed and merged.

Product direction and milestone acceptance:
- [Platform engineering direction](docs/PLATFORM_ENGINEERING_DIRECTION.md)
- [Development roadmap](docs/DEVELOPMENT_ROADMAP.md)
- [Implementation gap matrix](docs/IMPLEMENTATION_GAP_MATRIX.md)
- [Branch integration audit](docs/BRANCH_INTEGRATION_AUDIT_2026-12-06.md)
- [Overte kernel reuse audit](docs/OVERTE_KERNEL_REUSE_AUDIT_2026-12-06.md)
- [Architecture decisions](docs/ARCHITECTURE_DECISIONS.md)
- [Desktop-first / XR-ready specification](docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md)
- [InRealm ecosystem asset ingestion and runtime bridge v1](docs/architecture/INREALM_ECOSYSTEM_ASSET_BRIDGE_V1.md)

## Repository layout

- `source/avatar_core`, `avatar_asset`, `avatar_runtime`, `avatar_import`: Avatar data, runtime, and import foundations.
- `source/avatar_render_bridge`: Renderer-independent Avatar presentation contract.
- `integrations/overte`: Integration adapters and versioned Overte host patches.
- `source/world_core`: Initial world identity, large-world coordinates, and transform primitives.
- `source/v0_viewer`: Windows/OpenGL diagnostic prototype; not the final product Viewer.
- `tools/`: asset validation, metadata, and pipeline audit utilities.

## Build

Requirements:
- CMake 3.25+ with Ninja (the repository currently uses CMake Presets schema version 6).
- C++20 compiler.
- GLM and Catch2 CMake packages, installed system-wide or through vcpkg.

Portable system-package build:

```sh
cmake --preset ninja-debug -S source
cmake --build --preset debug
ctest --preset debug
```

Portable vcpkg build (set `VCPKG_ROOT` to the local vcpkg checkout first):

PowerShell:
```powershell
$env:VCPKG_ROOT = "D:\path\to\vcpkg"
cmake --preset vcpkg-ninja-release -S source
cmake --build --preset vcpkg-release
ctest --preset vcpkg-release
```

Linux/macOS:
```sh
export VCPKG_ROOT=/path/to/vcpkg
cmake --preset vcpkg-ninja-release -S source
cmake --build --preset vcpkg-release
ctest --preset vcpkg-release
```

To select a specific vcpkg triplet, pass `-DVCPKG_TARGET_TRIPLET=...` at configure time. Build output is placed in the repository-level `build/` directory and is not tied to a drive letter or a developer-specific path.

## Validation policy

A green unit-test workflow proves only the code paths exercised by those tests. Milestone status must separately record configure/build, unit tests, integration tests, process launch, visual verification, multi-client verification, and persistence/restart verification.
