#pragma once

#include <map>
#include <string>
#include <string_view>

#include <uvw/asset/AssetTypes.hpp>

namespace uvw::runtime::avatar {

/// Character save data preserving AvatarOrigin and versioning for safe serialization/migration.
struct AvatarSaveData {
    std::string avatarUuid;
    uvw::asset::AvatarOrigin origin = uvw::asset::AvatarOrigin::ImportedExternal;
    std::string assetVersion = "1.0.0";
    std::string morphParamVersion = "1.0.0";
    std::string activeSkinId;

    std::map<std::string, float> morphWeights;
    std::map<std::string, float> expressionWeights;
};

[[nodiscard]] std::string serializeAvatarSaveData(const AvatarSaveData& data);
[[nodiscard]] bool deserializeAvatarSaveData(
    std::string_view jsonText,
    AvatarSaveData& out,
    std::string* errorOut = nullptr);

} // namespace uvw::runtime::avatar
