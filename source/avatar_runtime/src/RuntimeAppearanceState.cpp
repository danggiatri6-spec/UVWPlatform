#include "uvw/runtime/avatar/RuntimeAppearanceState.hpp"

#include <cmath>

namespace uvw::runtime::avatar {

namespace {

bool isValidExternalTexture(const std::optional<uvw::asset::ResourceRef>& tex) noexcept {
    if (!tex.has_value()) {
        return true;
    }
    return !tex->resourceId.empty() && !tex->uri.empty();
}

bool isSkinRole(uvw::asset::MaterialSemanticRole role) noexcept {
    using uvw::asset::MaterialSemanticRole;
    return role == MaterialSemanticRole::HeadSkin ||
           role == MaterialSemanticRole::BodySkin;
}

bool roleMatchesZone(
    uvw::asset::MaterialSemanticRole role,
    SkinZone zone) noexcept {
    using uvw::asset::MaterialSemanticRole;
    switch (zone) {
    case SkinZone::Head:
        return role == MaterialSemanticRole::HeadSkin;
    case SkinZone::Body:
        return role == MaterialSemanticRole::BodySkin;
    case SkinZone::FullBody:
    case SkinZone::Custom:
        return isSkinRole(role);
    }
    return false;
}

} // namespace

void RuntimeAppearanceState::initialize(const uvw::asset::AvatarAsset& asset) {
    clear();
    _items.reserve(asset.appearance.entries.size());
    for (const auto& e : asset.appearance.entries) {
        const std::size_t idx = _items.size();
        _items.push_back(RuntimeItemState{
            e.itemId,
            e.slot,
            e.visible,
            e.materialOverrides,
        });
        _itemIndexById.emplace(e.itemId, idx);
    }
}

void RuntimeAppearanceState::clear() noexcept {
    _items.clear();
    _itemIndexById.clear();
    _skinOverrides.clear();
}

bool RuntimeAppearanceState::setItemVisible(std::string_view itemId, bool visible) {
    auto it = _itemIndexById.find(std::string(itemId));
    if (it == _itemIndexById.end()) {
        return false;
    }
    _items[it->second].visible = visible;
    return true;
}

std::optional<bool> RuntimeAppearanceState::isItemVisible(std::string_view itemId) const noexcept {
    auto it = _itemIndexById.find(std::string(itemId));
    if (it == _itemIndexById.end()) {
        return std::nullopt;
    }
    return _items[it->second].visible;
}

bool RuntimeAppearanceState::setMaterialOverride(
    std::string_view itemId,
    std::uint32_t targetMaterialIndex,
    std::uint32_t overrideMaterialIndex,
    const uvw::asset::AvatarAsset& asset) {
    if (targetMaterialIndex >= asset.materials.size() ||
        overrideMaterialIndex >= asset.materials.size()) {
        return false;
    }
    auto it = _itemIndexById.find(std::string(itemId));
    if (it == _itemIndexById.end()) {
        return false;
    }
    auto& overrides = _items[it->second].materialOverrides;
    for (auto& ov : overrides) {
        if (ov.targetMaterialIndex == targetMaterialIndex) {
            ov.overrideMaterialIndex = overrideMaterialIndex;
            return true;
        }
    }
    overrides.push_back(uvw::asset::MaterialOverride{targetMaterialIndex, overrideMaterialIndex});
    return true;
}

bool RuntimeAppearanceState::setSkinOverride(RuntimeSkinOverride skinOverride, const uvw::asset::AvatarAsset& asset) {
    if (skinOverride.targetMaterialIndex >= asset.materials.size()) {
        return false;
    }

    // Fail closed: an unclassified Generic material is never a valid skin target.
    // This prevents a missing importer semantic tag from allowing skin to overwrite
    // eyes, teeth, hair, clothing, or other non-skin materials.
    const auto role = asset.materials[skinOverride.targetMaterialIndex].semanticRole;
    if (!roleMatchesZone(role, skinOverride.zone)) {
        return false;
    }

    if (!isValidExternalTexture(skinOverride.baseColorTexture) ||
        !isValidExternalTexture(skinOverride.normalTexture) ||
        !isValidExternalTexture(skinOverride.metallicRoughnessTexture) ||
        !isValidExternalTexture(skinOverride.occlusionTexture) ||
        !isValidExternalTexture(skinOverride.emissiveTexture)) {
        return false;
    }
    if (skinOverride.metallicFactor && !std::isfinite(*skinOverride.metallicFactor)) {
        return false;
    }
    if (skinOverride.roughnessFactor && !std::isfinite(*skinOverride.roughnessFactor)) {
        return false;
    }
    _skinOverrides[skinOverride.targetMaterialIndex] = std::move(skinOverride);
    return true;
}

bool RuntimeAppearanceState::clearSkinOverride(std::uint32_t targetMaterialIndex) {
    return _skinOverrides.erase(targetMaterialIndex) > 0;
}

const RuntimeSkinOverride* RuntimeAppearanceState::findSkinOverride(std::uint32_t targetMaterialIndex) const noexcept {
    auto it = _skinOverrides.find(targetMaterialIndex);
    return (it == _skinOverrides.end()) ? nullptr : &it->second;
}

const RuntimeAppearanceState::RuntimeItemState* RuntimeAppearanceState::findItem(std::string_view itemId) const noexcept {
    auto it = _itemIndexById.find(std::string(itemId));
    if (it == _itemIndexById.end()) {
        return nullptr;
    }
    return &_items[it->second];
}

} // namespace uvw::runtime::avatar
