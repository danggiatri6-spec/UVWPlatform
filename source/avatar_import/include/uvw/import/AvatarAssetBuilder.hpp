#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>

#include "ImportDiagnostics.hpp"

namespace uvw::import {

/// Constructs and validates an immutable shared AvatarAsset with BindPose & CanonicalReferencePose.
class AvatarAssetBuilder {
public:
    AvatarAssetBuilder();

    void setOrigin(uvw::asset::AvatarOrigin origin);
    void setIdentity(uvw::asset::AssetIdentity identity);
    void setMetadata(uvw::asset::AssetMetadata metadata);
    void setSourceProvenance(uvw::asset::SourceProvenance provenance);
    void setInverseBindMatrices(std::vector<glm::mat4> inverseBindMatrices);

    uvw::avatar::JointIndex addJoint(
        std::string name,
        uvw::avatar::JointIndex parentIndex,
        const uvw::avatar::Transform& localBindTransform);

    bool bindCanonicalBone(uvw::avatar::BoneID boneId, uvw::avatar::JointIndex jointIndex);
    bool addCustomBone(uvw::avatar::CustomBoneEntry entry);

    void addMesh(uvw::asset::MeshData mesh);
    void addMaterial(uvw::asset::MaterialData material);
    void addSkinning(uvw::asset::SkinningData skinning);
    void addMorphTarget(uvw::asset::MorphTargetData morphTarget);
    void addLogicalExpression(uvw::asset::LogicalExpression expr);
    void addResource(uvw::asset::ResourceRef resource);

    [[nodiscard]] ImportResult build();

private:
    std::shared_ptr<uvw::asset::AvatarAsset> _asset;
    std::vector<glm::mat4> _inverseBindMatrices;
    std::vector<ImportDiagnostic> _diagnostics;
};

} // namespace uvw::import
