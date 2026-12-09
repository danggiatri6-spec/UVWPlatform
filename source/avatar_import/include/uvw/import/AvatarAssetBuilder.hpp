#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>

#include "ImportDiagnostics.hpp"

namespace uvw::import {

/// Constructs and validates an immutable shared AvatarAsset with BindPose & CanonicalReferencePose.
class AvatarAssetBuilder {
public:
    AvatarAssetBuilder();
    /// Clones an existing imported asset so additional native resources (such as MHCLO garments) can be appended without losing its rig, skinning, or metadata.
    explicit AvatarAssetBuilder(const uvw::asset::AvatarAsset& source);

    void setOrigin(uvw::asset::AvatarOrigin origin);
    void setIdentity(uvw::asset::AssetIdentity identity);
    void setMetadata(uvw::asset::AssetMetadata metadata);
    void setSourceProvenance(uvw::asset::SourceProvenance provenance);
    void setNativeManifest(uvw::asset::NativeAvatarManifest manifest);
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

    /// Adds an MHCLO garment fit binding after its clothing/body meshes are present.
    /// If body SkinningData exists, interpolated clothing SkinningData replaces any
    /// existing SkinningData for clothingMeshIndex, or is appended for a newly added mesh.
    [[nodiscard]] bool addMhcloClothingBinding(
        std::string_view mhcloText,
        std::uint32_t clothingMeshIndex,
        std::uint32_t bodyMeshIndex,
        std::string itemId,
        std::string* errorOut = nullptr,
        std::string_view mhwJson = {});

    /// Applies multiple MPFB2 sidecar weight files in order (base, force, then rig-specific).
    [[nodiscard]] bool addMhcloClothingBinding(
        std::string_view mhcloText,
        std::uint32_t clothingMeshIndex,
        std::uint32_t bodyMeshIndex,
        std::string itemId,
        std::span<const std::string_view> mhwJsonLayers,
        std::string* errorOut = nullptr);

    /// Loads an MHCLO file and its MPFB2-ordered MHW sidecars from disk, then builds the garment binding.
    /// Imports the MHCLO companion OBJ and optional MHMAT textures, appends them to this
    /// AvatarAsset, then creates the fit binding and applies ordered MHW sidecars.
    [[nodiscard]] bool addMhcloClothingAssetFromFiles(
        const std::filesystem::path& mhcloPath,
        std::string_view rigType,
        std::uint32_t bodyMeshIndex,
        std::string itemId,
        std::uint32_t* meshIndexOut = nullptr,
        std::string* errorOut = nullptr);

    /// Binds an MHCLO sidecar to existing GLB meshes. Both meshes must carry
    /// complete source topology metadata and _UVW_SOURCE_VERTEX_ID correspondence;
    /// unlike the in-memory importer path, this file-binding path never assumes
    /// source vertex identity from matching render indices.
    [[nodiscard]] bool addMhcloClothingBindingFromFiles(
        const std::filesystem::path& mhcloPath,
        std::string_view rigType,
        std::uint32_t clothingMeshIndex,
        std::uint32_t bodyMeshIndex,
        std::string itemId,
        std::string* errorOut = nullptr);

    [[nodiscard]] ImportResult build();

private:
    std::shared_ptr<uvw::asset::AvatarAsset> _asset;
    std::vector<glm::mat4> _inverseBindMatrices;
    std::vector<ImportDiagnostic> _diagnostics;
};

} // namespace uvw::import
