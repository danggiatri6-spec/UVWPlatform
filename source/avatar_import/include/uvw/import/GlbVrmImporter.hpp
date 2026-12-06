#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

#include "IAvatarImporter.hpp"

namespace uvw::import {

/// Real binary glTF 2.0 (.glb) and VRM (.vrm) importer producing ImportedExternal AvatarAssets.
/// Mesh-node transforms must be baked by the exporter: non-identity transforms on a
/// mesh node or its ancestors, and multiple node instances of one mesh, are rejected.
class GlbVrmImporter final : public IAvatarImporter {
public:
    explicit GlbVrmImporter(AvatarSourceFormat defaultFormat = AvatarSourceFormat::GltfBinary) noexcept
        : _defaultFormat(defaultFormat) {}

    [[nodiscard]] AvatarSourceFormat format() const noexcept override { return _defaultFormat; }
    [[nodiscard]] std::string_view importerName() const noexcept override { return "GlbVrmBinaryImporter"; }

    /// Interprets raw bytes in `glbBytes` as a GLB/VRM binary container.
    [[nodiscard]] ImportResult importFromMemory(std::string_view glbBytes) const override;

    [[nodiscard]] ImportResult importFromBytes(std::span<const std::uint8_t> glbBytes) const;
    [[nodiscard]] ImportResult importFromFile(const std::filesystem::path& filePath) const;

private:
    AvatarSourceFormat _defaultFormat = AvatarSourceFormat::GltfBinary;
};

} // namespace uvw::import
