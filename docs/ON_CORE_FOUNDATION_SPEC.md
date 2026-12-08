# OverteNext `on_core` Foundation — Initial Implementation

## Purpose
`on_core` is the first dependency layer of the headless OverteNext Core. It provides common types, GLM mapping, high-resolution monotonic time, logging, assertions, memory-resource access, and resource identity. It must not depend on Viewer/UI, Qt, V8, graphics APIs, or networking.

## Implemented API surface
| Header | Responsibility |
|---|---|
| `on/core/Types.hpp` | Fixed-width aliases, byte/string types, invalid index |
| `on/core/Id.hpp` | Strongly typed unsigned integer IDs; zero is invalid |
| `on/core/Math.hpp` | GLM aliases and explicit XYZW quaternion mapping |
| `on/core/Time.hpp` | Nanosecond `Duration` and monotonic `TimePoint` value types with checked arithmetic |
| `on/core/Clock.hpp` | `Clock::now()` and `Stopwatch` |
| `on/core/ResourceId.hpp` | Opaque 128-bit resource identity, UUID text conversion |
| `on/core/Log.hpp` | Thread-safe logger with configurable sink and severity threshold |
| `on/core/Assert.hpp` | Always-on assertion macros and fatal failure reporting |
| `on/core/Memory.hpp` | Standard C++ PMR resource aliases and default resource access |

## Dependency and integration rules
- Production dependency: GLM only; test dependency: Catch2.
- Public language level: C++20; CMake target: `on::core` (backed by `on_core`).
- `ON_CORE_BUILD_TESTS` defaults ON for standalone `on_core` builds and OFF when consumed as a subdirectory. The `source/` workspace explicitly enables the `on_core` tests; CI also passes `-DON_CORE_BUILD_TESTS=ON`.
- Existing `uvw::avatar_core` remains intact in this first slice. Migration to shared `on::core` primitives must be a separate, tested change; do not silently change existing public types or ABI.
- No unimplemented module is declared or stubbed here.

## Initial verification coverage
Tests cover strong-ID validity and hashing, ResourceId parsing/generation (including output preservation on parse failure), nanosecond duration conversion and positive/negative overflow, fractional-nanosecond truncation toward zero, monotonic clock behavior, logger filtering and concurrent sink dispatch, explicit quaternion component mapping, and PMR default-resource access.

## Known limitations
- ResourceId v4 generation uses standard-library random-device/PRNG facilities; cryptographic guarantees are not claimed.
- `Duration::fromSeconds()` converts to integer nanoseconds by truncating fractional nanoseconds toward zero. Callers requiring a different rounding policy must apply it before conversion.
- Logger configuration access may throw if mutex operations fail; `Logger::instance()` may throw during first-time initialization. The default logger writes to `std::clog`; file rotation, async queues, structured fields, and real-time-safe logging are out of scope. Sink callbacks execute outside the logger configuration mutex and may be invoked concurrently; custom sinks must synchronize their own shared state.
- GitHub Actions has verified standalone Release builds and CTest on Windows/MSVC 2022, Ubuntu/GCC 12, and Ubuntu/Clang 15. A local build on the target development machine remains an additional integration check.
