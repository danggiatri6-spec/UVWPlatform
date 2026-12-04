#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

#include "IAvatarImporter.hpp"

namespace uvw::import {

/// Real binary glTF 2.0 (.glb) importer producing static AvatarAssets and canonical runtime clips.
class GlbImporter final : public IAvatarImporter {
public:
    [[nodiscard]] AvatarSourceFormat format() const noexcept override { return AvatarSourceFormat::GltfBinary; }
    [[nodiscard]] std::string_view importerName() const noexcept override { return "GlbBinaryImporter"; }

    /// Interprets raw bytes in `glbBytes` as a binary glTF 2.0 GLB container.
    [[nodiscard]] ImportResult importFromMemory(std::string_view glbBytes) const override;

    /// Imports the static AvatarAsset plus supported LINEAR bone animation clips into ImportResult::animations.
    [[nodiscard]] ImportResult importFromBytes(std::span<const std::uint8_t> glbBytes) const;
    [[nodiscard]] ImportResult importFromFile(const std::filesystem::path& filePath) const;
};

} // namespace uvw::import
