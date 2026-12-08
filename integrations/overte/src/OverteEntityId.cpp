#include <uvw/overte/OverteEntityId.hpp>

namespace uvw::overte {

OverteEntityUuidBytes toOverteEntityUuidBytes(world::WorldEntityId id) noexcept {
    OverteEntityUuidBytes bytes{};
    for (std::size_t i = 0; i < 8; ++i) {
        const auto shift = static_cast<unsigned int>((7U - i) * 8U);
        bytes[i] = static_cast<std::uint8_t>((id.high >> shift) & 0xffU);
        bytes[i + 8] = static_cast<std::uint8_t>((id.low >> shift) & 0xffU);
    }
    return bytes;
}

world::WorldEntityId fromOverteEntityUuidBytes(
    const OverteEntityUuidBytes& bytes) noexcept {
    world::WorldEntityId id{};
    for (std::size_t i = 0; i < 8; ++i) {
        id.high = (id.high << 8U) | bytes[i];
        id.low = (id.low << 8U) | bytes[i + 8];
    }
    return id;
}

} // namespace uvw::overte
