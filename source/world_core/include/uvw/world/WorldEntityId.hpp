#pragma once

#include <compare>
#include <cstddef>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace uvw::world {

// Stable identity for world entities. Allocation/replication policy belongs to
// the authority layer; this value type deliberately performs no random or I/O work.
struct WorldEntityId {
    std::uint64_t high{0};
    std::uint64_t low{0};

    [[nodiscard]] constexpr bool isNull() const noexcept {
        return high == 0 && low == 0;
    }

    [[nodiscard]] explicit constexpr operator bool() const noexcept {
        return !isNull();
    }

    auto operator<=>(const WorldEntityId&) const = default;
};

struct WorldEntityIdHash {
    [[nodiscard]] std::size_t operator()(WorldEntityId id) const noexcept {
        const auto a = std::hash<std::uint64_t>{}(id.high);
        const auto b = std::hash<std::uint64_t>{}(id.low);
        return a ^ (b + 0x9e3779b97f4a7c15ULL + (a << 6U) + (a >> 2U));
    }
};

} // namespace uvw::world
