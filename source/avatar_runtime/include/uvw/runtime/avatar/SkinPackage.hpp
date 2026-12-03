#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "AvatarInstance.hpp"

namespace uvw::runtime::avatar {

struct SkinZoneSpec {
    std::string baseColorUri;
    std::string sha256;
    std::string normalUri;
    std::string normalSha256;
    std::string metallicRoughnessUri;
    std::string metallicRoughnessSha256;
};

/// Standalone, marketplace-tradable skin package (analogous to Second Life Skin assets),
/// decoupled from the base body mesh and compatible with MakeSkinStudio's uvw-skin-override-v1 output.
struct SkinPackageManifest {
    std::string format = "uvw-skin-override-v1";
    std::string layout = "two-part";
    std::string skinId;
    std::string displayName;
    std::string author;
    std::string targetTopology;

    std::optional<SkinZoneSpec> headSkin;
    std::optional<SkinZoneSpec> bodySkin;
};

[[nodiscard]] bool parseSkinPackageJson(
    std::string_view jsonText,
    SkinPackageManifest& out,
    std::string* errorOut = nullptr);

[[nodiscard]] bool applySkinPackage(
    const SkinPackageManifest& skin,
    AvatarInstance& target,
    std::string* errorOut = nullptr);

} // namespace uvw::runtime::avatar
