# `on_core` — OverteNext Core Foundation

Standalone C++20 foundation library for the headless OverteNext core.

## Scope
- Fixed-width primitive aliases and strongly typed integer IDs.
- GLM aliases and explicit quaternion serialization mapping (`x, y, z, w`).
- Nanosecond `Duration`, monotonic `TimePoint`, `Clock`, and `Stopwatch`.
- Opaque 128-bit `ResourceId` with canonical UUID parsing and random v4 generation.
- Thread-safe configurable logging and always-on assertion failure handling.
- Standard PMR memory-resource aliases; no custom allocator policy is imposed.

## Boundaries
- C++20; no Qt, V8, Viewer, renderer, GPU initialization, or network dependency.
- GLM is the only production dependency; Catch2 is test-only.
- Resource IDs are identities, not content hashes. CAS hashing belongs to the asset layer.
- Monotonic clock values are process/platform-local and must not be persisted.
- Quaternion serialization never depends on GLM's in-memory layout.

## Build
```sh
cmake -S source -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target on_core_tests
ctest --test-dir build --output-on-failure
```
