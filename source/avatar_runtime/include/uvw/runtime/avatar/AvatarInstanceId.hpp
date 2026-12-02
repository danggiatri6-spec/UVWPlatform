#pragma once

#include <atomic>
#include <cstdint>

namespace uvw::runtime::avatar {

using AvatarInstanceId = std::uint64_t;
inline constexpr AvatarInstanceId kInvalidAvatarInstanceId = 0;

/// Thread-safe monotonic generator for runtime AvatarInstance IDs.
[[nodiscard]] inline AvatarInstanceId nextAvatarInstanceId() noexcept {
    static std::atomic<std::uint64_t> counter{1};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

} // namespace uvw::runtime::avatar
