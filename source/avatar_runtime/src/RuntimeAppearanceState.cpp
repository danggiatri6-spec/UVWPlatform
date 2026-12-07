#include "uvw/runtime/avatar/RuntimeAppearanceState.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace uvw::runtime::avatar {

namespace {

bool isValidHiddenFaceGroup(
    const uvw::asset::HiddenFaceGroup& group,
    const uvw::asset::AvatarAsset& asset) noexcept {
    if (group.targetMeshIndex >= asset.meshes.size() ||
        (group.targetTopologyId.empty() && group.targetSourceTopologyId.empty())) return false;
    const auto& mesh = asset.meshes[group.targetMeshIndex];
    if (!group.targetTopologyId.empty() && group.targetTopologyId != asset.nativeManifest.topologyStandard) return false;
    if (!group.targetSourceTopologyId.empty() &&
        (group.targetSourceTopologyId != mesh.sourceTopologyId ||
         group.targetSourceTopologyVersion.empty() ||
         group.targetSourceTopologyVersion != mesh.sourceTopologyVersion)) return false;
    const std::uint64_t end = static_cast<std::uint64_t>(group.firstIndex) + group.indexCount;
    return group.targetVertexCount == mesh.vertexCount() &&
        group.targetIndexCount == mesh.indices.size() &&
        group.targetTopologyFingerprint != 0 &&
        group.targetTopologyFingerprint == mesh.topologyFingerprint() &&
        group.indexCount > 0 && group.firstIndex % 3u == 0u &&
        group.indexCount % 3u == 0u && end <= mesh.indices.size();
}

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
        RuntimeItemState item;
        item.itemId = e.itemId;
        item.slot = e.slot;
        item.visible = e.visible;
        item.materialOverrides = e.materialOverrides;
        item.meshIndices = e.meshIndices;
        for (const auto& group : e.hiddenFaceGroups)
            if (isValidHiddenFaceGroup(group, asset)) item.hiddenFaceGroups.push_back(group);
        _items.push_back(std::move(item));
        _itemIndexById.emplace(e.itemId, idx);
    }
    _bodyTriangleMasks.resize(asset.meshes.size());
    for (std::size_t i = 0; i < asset.meshes.size(); ++i)
        _bodyTriangleMasks[i].assign(asset.meshes[i].indices.size() / 3u, 0u);
    rebuildBodyTriangleMasks();
}

void RuntimeAppearanceState::clear() noexcept {
    _items.clear();
    _itemIndexById.clear();
    _skinOverrides.clear();
    _bodyTriangleMasks.clear();
}

bool RuntimeAppearanceState::setItemVisible(std::string_view itemId, bool visible) {
    auto it = _itemIndexById.find(std::string(itemId));
    if (it == _itemIndexById.end()) {
        return false;
    }
    _items[it->second].visible = visible;
    rebuildBodyTriangleMasks();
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
    // Unclassified Generic materials are never valid skin override targets.
    // Importers must provide an explicit semantic role; material names are not evidence.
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
    if (skinOverride.texCoordSet && *skinOverride.texCoordSet > 2u) return false;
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

void RuntimeAppearanceState::rebuildBodyTriangleMasks() {
    for (auto& mask : _bodyTriangleMasks) std::fill(mask.begin(), mask.end(), 0u);
    for (const auto& item : _items) {
        if (!item.visible) continue;
        for (const auto& group : item.hiddenFaceGroups) {
            if (group.targetMeshIndex >= _bodyTriangleMasks.size()) continue;
            auto& mask = _bodyTriangleMasks[group.targetMeshIndex];
            const std::size_t first = group.firstIndex / 3u;
            const std::size_t end = std::min(mask.size(), first + group.indexCount / 3u);
            for (std::size_t tri = first; tri < end; ++tri) mask[tri] = 1u;
        }
    }
}
const std::vector<std::uint8_t>& RuntimeAppearanceState::bodyTriangleMask(std::size_t meshIndex) const noexcept {
    static const std::vector<std::uint8_t> empty;
    return meshIndex < _bodyTriangleMasks.size() ? _bodyTriangleMasks[meshIndex] : empty;
}
bool RuntimeAppearanceState::isMeshVisible(std::size_t meshIndex) const noexcept {
    bool hasOwner = false, anyVisibleOwner = false;
    for (const auto& item : _items) {
        if (std::find(item.meshIndices.begin(), item.meshIndices.end(), meshIndex) == item.meshIndices.end()) continue;
        hasOwner = true;
        anyVisibleOwner = anyVisibleOwner || item.visible;
    }
    return !hasOwner || anyVisibleOwner;
}
const RuntimeAppearanceState::RuntimeItemState* RuntimeAppearanceState::findItem(std::string_view itemId) const noexcept {
    auto it = _itemIndexById.find(std::string(itemId));
    if (it == _itemIndexById.end()) {
        return nullptr;
    }
    return &_items[it->second];
}

} // namespace uvw::runtime::avatar
