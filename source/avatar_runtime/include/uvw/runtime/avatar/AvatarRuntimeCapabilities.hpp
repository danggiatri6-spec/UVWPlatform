#pragma once

#include <cstddef>
#include <variant>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>

namespace uvw::runtime::avatar {

/// Reflects actual runtime capabilities of an AvatarAsset (missing optional features never invalidate the avatar).
struct AvatarCapabilities {
    bool bodyMorphSliders = false;
    bool faceMorphSliders = false;
    bool muscleMorphSliders = false;
    bool nativeSkeleton = false;
    bool animationRetargeting = false;
    bool expressionControls = false;
    bool genericMorphControls = false;
};

struct AvatarRuntimeCapabilities {
    uvw::asset::AvatarOrigin origin = uvw::asset::AvatarOrigin::ImportedExternal;
    AvatarCapabilities avatar;

    uvw::avatar::RigCapabilities rig;
    bool hasExtendedRig = false;
    bool hasMorphTargets = false;
    bool hasLogicalExpressions = false;
    bool hasSkinning = false;
    bool hasValidAppearance = false;
    std::size_t meshCount = 0;
    std::size_t skinnedMeshCount = 0;
    std::size_t staticMeshCount = 0;

    [[nodiscard]] bool canShowBodyMorphUI() const noexcept { return avatar.bodyMorphSliders; }
    [[nodiscard]] bool canShowFaceMorphUI() const noexcept { return avatar.faceMorphSliders; }
    [[nodiscard]] bool canShowMuscleMorphUI() const noexcept { return avatar.muscleMorphSliders; }
    [[nodiscard]] bool canShowExpressionUI() const noexcept { return avatar.expressionControls; }
    [[nodiscard]] bool canShowGenericMorphUI() const noexcept { return avatar.genericMorphControls; }
    [[nodiscard]] bool canUseAnimation() const noexcept { return avatar.animationRetargeting; }

    [[nodiscard]] static AvatarRuntimeCapabilities compute(const uvw::asset::AvatarAsset& asset) noexcept {
        AvatarRuntimeCapabilities caps;
        caps.origin = asset.origin;
        caps.rig = asset.canonicalRig.computeCapabilities();
        caps.hasExtendedRig = caps.rig.hasLeftFingers || caps.rig.hasRightFingers || caps.rig.hasEyes || caps.rig.hasJaw;
        caps.hasMorphTargets = !asset.morphTargets.empty();
        caps.hasLogicalExpressions = !asset.expressions.empty();
        caps.hasSkinning = !asset.skinning.empty();
        caps.meshCount = asset.meshes.size();
        caps.skinnedMeshCount = asset.skinning.size();
        caps.staticMeshCount = (caps.meshCount >= caps.skinnedMeshCount) ? (caps.meshCount - caps.skinnedMeshCount) : 0;

        if (asset.origin == uvw::asset::AvatarOrigin::NativeMakeHuman) {
            caps.avatar.bodyMorphSliders = asset.nativeManifest.hasBodyMorphSliders;
            caps.avatar.faceMorphSliders = asset.nativeManifest.hasFaceMorphSliders;
            caps.avatar.muscleMorphSliders = asset.nativeManifest.hasMuscleMorphSliders;
            caps.avatar.nativeSkeleton = caps.rig.hasCoreComplete;
            caps.avatar.animationRetargeting = caps.rig.hasCoreComplete && caps.hasSkinning;
            caps.avatar.expressionControls = caps.hasLogicalExpressions || caps.hasMorphTargets;
        } else {
            caps.avatar.nativeSkeleton = false;
            caps.avatar.animationRetargeting = caps.rig.hasCoreComplete && caps.hasSkinning;
            caps.avatar.expressionControls = caps.hasLogicalExpressions;
            bool hasGenericMorphs = false;
            for (const auto& morph : asset.morphTargets) {
                const auto semanticIt = morph.extensions.find("uvw.semanticMapping");
                const auto* semantic = semanticIt == morph.extensions.end()
                    ? nullptr : std::get_if<bool>(&semanticIt->second.data);
                const bool hasUvwSemanticMapping = semantic && *semantic;
                if (!hasUvwSemanticMapping) {
                    hasGenericMorphs = true;
                    continue;
                }
                switch (morph.category) {
                case uvw::asset::MorphCategory::Body:
                    caps.avatar.bodyMorphSliders = true;
                    break;
                case uvw::asset::MorphCategory::Face:
                    caps.avatar.faceMorphSliders = true;
                    break;
                case uvw::asset::MorphCategory::Muscle:
                    caps.avatar.muscleMorphSliders = true;
                    break;
                case uvw::asset::MorphCategory::Expression:
                    caps.avatar.expressionControls = true;
                    break;
                case uvw::asset::MorphCategory::Custom:
                    hasGenericMorphs = true;
                    break;
                }
            }
            // Legacy third-party morphs remain generic; MPFB2 morphs with explicit UVW
            // semantic metadata can use the corresponding body/face/muscle slider groups.
            caps.avatar.genericMorphControls = hasGenericMorphs;
        }

        bool appValid = true;
        for (const auto& entry : asset.appearance.entries) {
            for (const auto mIdx : entry.meshIndices) {
                if (mIdx >= asset.meshes.size()) {
                    appValid = false;
                    break;
                }
            }
            for (const auto& ov : entry.materialOverrides) {
                if (ov.targetMaterialIndex >= asset.materials.size() ||
                    ov.overrideMaterialIndex >= asset.materials.size()) {
                    appValid = false;
                    break;
                }
            }
            if (!appValid) {
                break;
            }
        }
        caps.hasValidAppearance = appValid;
        return caps;
    }
};

} // namespace uvw::runtime::avatar
