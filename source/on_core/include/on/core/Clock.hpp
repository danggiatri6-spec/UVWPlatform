#pragma once
#include "on/core/Time.hpp"
namespace on::core {
class Clock final {
public:
    // Monotonic, process/platform-specific epoch; never persist this value.
    [[nodiscard]] static TimePoint now() noexcept;
};
class Stopwatch final {
public:
    Stopwatch() noexcept;
    void reset() noexcept;
    [[nodiscard]] Duration elapsed() const noexcept;
private:
    TimePoint startedAt_{};
};
} // namespace on::core
