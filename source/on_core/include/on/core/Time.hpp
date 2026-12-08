#pragma once
#include <chrono>
#include <cmath>
#include <compare>
#include <cstdint>
#include <limits>
#include <stdexcept>
namespace on::core {
namespace detail {
[[nodiscard]] constexpr std::int64_t checkedAddNanoseconds(std::int64_t lhs,std::int64_t rhs) {
    if((rhs>0&&lhs>std::numeric_limits<std::int64_t>::max()-rhs) ||
       (rhs<0&&lhs<std::numeric_limits<std::int64_t>::min()-rhs))
        throw std::overflow_error("Nanosecond time arithmetic overflow");
    return lhs+rhs;
}
[[nodiscard]] constexpr std::int64_t checkedSubtractNanoseconds(std::int64_t lhs,std::int64_t rhs) {
    if((rhs>0&&lhs<std::numeric_limits<std::int64_t>::min()+rhs) ||
       (rhs<0&&lhs>std::numeric_limits<std::int64_t>::max()+rhs))
        throw std::overflow_error("Nanosecond time arithmetic overflow");
    return lhs-rhs;
}
} // namespace detail
class Duration final {
public:
    using Rep=std::int64_t; using Native=std::chrono::nanoseconds;
    constexpr Duration() noexcept=default;
    explicit constexpr Duration(Rep ns) noexcept : nanoseconds_(ns) {}
    [[nodiscard]] static constexpr Duration zero() noexcept { return {}; }
    [[nodiscard]] static constexpr Duration fromNanoseconds(Rep value) noexcept { return Duration{value}; }
    /// Converts seconds to integer nanoseconds, truncating fractional nanoseconds toward zero.
    /// Throws invalid_argument for non-finite input and out_of_range outside the int64 nanosecond range.
    [[nodiscard]] static Duration fromSeconds(double value) {
        if(!std::isfinite(value)) throw std::invalid_argument("Duration seconds must be finite");
        const long double scaled=static_cast<long double>(value)*1'000'000'000.0L;
        if(scaled>static_cast<long double>(std::numeric_limits<Rep>::max()) ||
           scaled<static_cast<long double>(std::numeric_limits<Rep>::min()))
            throw std::out_of_range("Duration seconds exceed nanosecond range");
        return Duration{static_cast<Rep>(scaled)};
    }
    [[nodiscard]] constexpr Rep nanoseconds() const noexcept { return nanoseconds_; }
    [[nodiscard]] constexpr Native native() const noexcept { return Native{nanoseconds_}; }
    [[nodiscard]] double seconds() const noexcept { return static_cast<double>(nanoseconds_)/1'000'000'000.0; }
    auto operator<=>(const Duration&) const=default;
    [[nodiscard]] constexpr Duration operator+(Duration rhs) const {
        return Duration{detail::checkedAddNanoseconds(nanoseconds_,rhs.nanoseconds_)};
    }
    [[nodiscard]] constexpr Duration operator-(Duration rhs) const {
        return Duration{detail::checkedSubtractNanoseconds(nanoseconds_,rhs.nanoseconds_)};
    }
private:
    Rep nanoseconds_{0};
};
class TimePoint final {
public:
    using Rep=std::int64_t;
    constexpr TimePoint() noexcept=default;
    explicit constexpr TimePoint(Rep steadyNs) noexcept : steadyNanoseconds_(steadyNs) {}
    [[nodiscard]] constexpr Rep timeSinceEpochNanoseconds() const noexcept { return steadyNanoseconds_; }
    auto operator<=>(const TimePoint&) const=default;
    [[nodiscard]] constexpr TimePoint operator+(Duration d) const {
        return TimePoint{detail::checkedAddNanoseconds(steadyNanoseconds_,d.nanoseconds())};
    }
    [[nodiscard]] constexpr TimePoint operator-(Duration d) const {
        return TimePoint{detail::checkedSubtractNanoseconds(steadyNanoseconds_,d.nanoseconds())};
    }
    [[nodiscard]] constexpr Duration operator-(TimePoint rhs) const {
        return Duration::fromNanoseconds(detail::checkedSubtractNanoseconds(steadyNanoseconds_,rhs.steadyNanoseconds_));
    }
private:
    Rep steadyNanoseconds_{0};
};
} // namespace on::core
