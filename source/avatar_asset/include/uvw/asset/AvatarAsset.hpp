#pragma once

#include <string>
#include <vector>

#include <uvw/avatar/BindPose.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/avatar/CanonicalReferencePose.hpp>
#include <uvw/avatar/SkeletonDefinition.hpp>

#include "AppearanceData.hpp"
#include "AssetTypes.hpp"
#include "MaterialData.hpp"
#include "MeshData.hpp"
#include "MorphTargetData.hpp"
#include "SkinningData.hpp"

namespace uvw::asset {

/// Unified static Avatar asset model (contains NO runtime pose/animation/network state).
struct AvatarAsset {
    AvatarOrigin origin = AvatarOrigin::ImportedExternal;
    NativeAvatarManifest nativeManifest;

    AssetIdentity identity;
    AssetMetadata metadata;

    uvw::avatar::CanonicalRigBinding canonicalRig;
    uvw::avatar::CanonicalReferencePose canonicalRefPose;
    uvw::avatar::SkeletonDefinition deformSkeleton;
    uvw::avatar::BindPose bindPose;

    std::vector<MeshData> meshes;
    std::vector<MaterialData> materials;
    std::vector<SkinningData> skinning;
    std::vector<MorphTargetData> morphTargets;
    std::vector<LogicalExpression> expressions;
    AppearanceData appearance;

    std::vector<ResourceRef> resources;
    SourceProvenance sourceProvenance;
    AssetExtensions extensions;
};

struct AssetValidationResult {
    bool valid = true;
    std::vector<std::string> errors;
};

class AvatarAssetValidator {
public:
    [[nodiscard]] static AssetValidationResult validate(const AvatarAsset& asset);
};

} // namespace uvw::asset
