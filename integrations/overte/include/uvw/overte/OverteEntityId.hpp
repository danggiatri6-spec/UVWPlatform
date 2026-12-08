#pragma once

#include <array>
#include <cstdint>

#include <uvw/world/WorldEntityId.hpp>

namespace uvw::overte {

// EntityItemID derives from QUuid and Overte serializes it as RFC 4122 bytes.
// This explicit network-byte-order representation is the stable bridge between
// UVW's two uint64 identity words and an Overte QUuid.
using OverteEntityUuidBytes = std::array<std::uint8_t, 16>;

[[nodiscard]] OverteEntityUuidBytes toOverteEntityUuidBytes(
    world::WorldEntityId id) noexcept;

[[nodiscard]] world::WorldEntityId fromOverteEntityUuidBytes(
    const OverteEntityUuidBytes& bytes) noexcept;

} // namespace uvw::overte
