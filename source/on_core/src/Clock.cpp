#include "on/core/Clock.hpp"
#include <chrono>
namespace on::core {
TimePoint Clock::now() noexcept {
    const auto value=std::chrono::steady_clock::now().time_since_epoch();
    return TimePoint{std::chrono::duration_cast<std::chrono::nanoseconds>(value).count()};
}
Stopwatch::Stopwatch() noexcept : startedAt_(Clock::now()) {}
void Stopwatch::reset() noexcept { startedAt_=Clock::now(); }
Duration Stopwatch::elapsed() const noexcept { return Clock::now()-startedAt_; }
} // namespace on::core
