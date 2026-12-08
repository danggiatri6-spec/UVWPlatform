#pragma once
#include <compare>
#include <concepts>
#include <cstdint>
#include <functional>
namespace on::core {
template <typename Tag, std::unsigned_integral Rep=std::uint64_t>
class Id final {
public:
    using value_type=Rep;
    constexpr Id() noexcept=default;
    explicit constexpr Id(Rep value) noexcept : value_(value) {}
    [[nodiscard]] constexpr Rep value() const noexcept { return value_; }
    [[nodiscard]] constexpr bool isValid() const noexcept { return value_!=Rep{0}; }
    explicit constexpr operator bool() const noexcept { return isValid(); }
    auto operator<=>(const Id&) const=default;
private:
    Rep value_{0};
};
} // namespace on::core
namespace std {
template <typename Tag, std::unsigned_integral Rep>
struct hash<on::core::Id<Tag,Rep>> {
    [[nodiscard]] std::size_t operator()(on::core::Id<Tag,Rep> id) const noexcept {
        return std::hash<Rep>{}(id.value());
    }
};
} // namespace std
