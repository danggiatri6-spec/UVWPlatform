#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "AvatarInstance.hpp"

namespace uvw::runtime::avatar {

struct SkinZoneSpec {
    std::string baseColorUri;
    std::string baseColorMediaType = "image/png";
    std::string sha256;
    std::string normalUri;
    std::string normalSha256;
    std::string metallicRoughnessUri;
    std::string metallicRoughnessSha256;
    // Absent in legacy packages; v1 compatibility defaults to UV0.
    std::optional<std::uint32_t> texCoordSet;
};

/// Standalone, marketplace-tradable skin package (analogous to Second Life Skin assets),
/// decoupled from the base body mesh and compatible with MakeSkinStudio's uvw-skin-override-v1 output.
struct SkinPackageManifest {
    std::string format = "uvw-skin-override-v1";
    std::string layout = "two-part";
    std::string skinId;
    std::string displayName;
    std::string author;
    /// UVW native topology standard, when the package targets a UVW-authored native body.
    std::string targetTopology;
    /// External source topology family (e.g. hm08), independent of UVW runtime topology.
    std::string targetSourceTopology;
    /// Optional exact source topology version; empty preserves ID-only legacy compatibility.
    std::string targetSourceTopologyVersion;

    std::optional<SkinZoneSpec> headSkin;
    std::optional<SkinZoneSpec> bodySkin;
};

[[nodiscard]] bool parseSkinPackageJson(
    std::string_view jsonText,
    SkinPackageManifest& out,
    std::string* errorOut = nullptr);

[[nodiscard]] std::string serializeSkinPackageJson(const SkinPackageManifest& skin);

[[nodiscard]] bool exportSkinPackageFromInstance(
    const AvatarInstance& source,
    const std::string& skinId,
    const std::string& displayName,
    const std::string& author,
    SkinPackageManifest& outSkin,
    std::string* errorOut = nullptr);

[[nodiscard]] bool saveSkinPackageToFile(
    const std::filesystem::path& filePath,
    const SkinPackageManifest& skin,
    std::string* errorOut = nullptr);

[[nodiscard]] bool loadSkinPackageFromFile(
    const std::filesystem::path& filePath,
    SkinPackageManifest& out,
    std::string* errorOut = nullptr);

[[nodiscard]] bool applySkinPackage(
    const SkinPackageManifest& skin,
    AvatarInstance& target,
    std::string* errorOut = nullptr);

} // namespace uvw::runtime::avatar
