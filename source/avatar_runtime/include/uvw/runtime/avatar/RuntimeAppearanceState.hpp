#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include <uvw/asset/AvatarAsset.hpp>

namespace uvw::runtime::avatar {

enum class SkinZone : std::uint8_t {
    Head = 0,
    Body,
    FullBody,
    Custom,
};

/// External runtime texture/material override for a target material slot (never mutates shared AvatarAsset).
struct RuntimeSkinOverride {
    std::uint32_t targetMaterialIndex = 0;
    SkinZone zone = SkinZone::Custom;
    std::optional<std::uint32_t> texCoordSet;

    std::optional<uvw::asset::ResourceRef> baseColorTexture;
    std::optional<uvw::asset::ResourceRef> normalTexture;
    std::optional<uvw::asset::ResourceRef> metallicRoughnessTexture;
    std::optional<uvw::asset::ResourceRef> occlusionTexture;
    std::optional<uvw::asset::ResourceRef> emissiveTexture;

    std::optional<glm::vec4> baseColorFactor;
    std::optional<float> metallicFactor;
    std::optional<float> roughnessFactor;
};

/// Per-instance mutable appearance & runtime skin override state (does not mutate AvatarAsset).
class RuntimeAppearanceState {
public:
    struct RuntimeItemState {
        std::string itemId;
        uvw::asset::AppearanceSlot slot = uvw::asset::AppearanceSlot::Clothing;
        bool visible = true;
        std::vector<uvw::asset::MaterialOverride> materialOverrides;
        std::vector<std::uint32_t> meshIndices;
        std::vector<uvw::asset::HiddenFaceGroup> hiddenFaceGroups;
    };

    void initialize(const uvw::asset::AvatarAsset& asset);
    void clear() noexcept;

    bool setItemVisible(std::string_view itemId, bool visible);
    [[nodiscard]] std::optional<bool> isItemVisible(std::string_view itemId) const noexcept;

    bool setMaterialOverride(
        std::string_view itemId,
        std::uint32_t targetMaterialIndex,
        std::uint32_t overrideMaterialIndex,
        const uvw::asset::AvatarAsset& asset);

    /// Sets an independent external Skin/Material override on a specific material slot without modifying AvatarAsset.
    bool setSkinOverride(RuntimeSkinOverride skinOverride, const uvw::asset::AvatarAsset& asset);
    bool clearSkinOverride(std::uint32_t targetMaterialIndex);
    void clearAllSkinOverrides() noexcept { _skinOverrides.clear(); }
    [[nodiscard]] const RuntimeSkinOverride* findSkinOverride(std::uint32_t targetMaterialIndex) const noexcept;
    [[nodiscard]] const std::unordered_map<std::uint32_t, RuntimeSkinOverride>& skinOverrides() const noexcept {
        return _skinOverrides;
    }

    [[nodiscard]] const std::vector<std::uint8_t>& bodyTriangleMask(std::size_t meshIndex) const noexcept;
    [[nodiscard]] bool isMeshVisible(std::size_t meshIndex) const noexcept;
    [[nodiscard]] const std::vector<RuntimeItemState>& items() const noexcept { return _items; }
    [[nodiscard]] const RuntimeItemState* findItem(std::string_view itemId) const noexcept;

private:
    void rebuildBodyTriangleMasks();
    std::vector<RuntimeItemState> _items;
    std::vector<std::vector<std::uint8_t>> _bodyTriangleMasks;
    std::unordered_map<std::string, std::size_t> _itemIndexById;
    std::unordered_map<std::uint32_t, RuntimeSkinOverride> _skinOverrides;
};

} // namespace uvw::runtime::avatar
