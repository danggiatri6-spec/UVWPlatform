#pragma once

#include <filesystem>
#include <string_view>

#include "IAvatarImporter.hpp"

namespace uvw::import {

/// Real Wavefront OBJ importer producing a static ImportedExternal AvatarAsset.
class ObjImporter final : public IAvatarImporter {
public:
    [[nodiscard]] AvatarSourceFormat format() const noexcept override { return AvatarSourceFormat::WavefrontOBJ; }
    [[nodiscard]] std::string_view importerName() const noexcept override { return "WavefrontOBJImporter"; }

    /// Parses raw Wavefront OBJ text passed in `objContent`.
    [[nodiscard]] ImportResult importFromMemory(std::string_view objContent) const override;

    [[nodiscard]] ImportResult importFromFile(const std::filesystem::path& objPath) const;
};

} // namespace uvw::import
