#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "ImportDiagnostics.hpp"

namespace uvw::import {

enum class AvatarSourceFormat : std::uint8_t {
    MockVRM = 0,
    MockGLTF,
    MockSLBento,
    WavefrontOBJ,
    GltfBinary,
    VrmBinary,
};

/// Unified importer interface (Phase 1 uses Mock importers; real binary VRM/glTF/SL parsers are Planned).
class IAvatarImporter {
public:
    virtual ~IAvatarImporter() = default;
    [[nodiscard]] virtual AvatarSourceFormat format() const noexcept = 0;
    [[nodiscard]] virtual std::string_view importerName() const noexcept = 0;
    [[nodiscard]] virtual ImportResult importFromMemory(std::string_view label) const = 0;
};

} // namespace uvw::import
