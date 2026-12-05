#include "uvw/import/AvatarAssetBuilder.hpp"
#include "uvw/import/MhcloClothingImporter.hpp"
#include "uvw/import/MhwWeightsImporter.hpp"
#include "uvw/import/MhwSidecarResolver.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <array>

#include <uvw/avatar/CanonicalReferencePose.hpp>

namespace uvw::import {

AvatarAssetBuilder::AvatarAssetBuilder()
    : _asset(std::make_shared<uvw::asset::AvatarAsset>()) {}

void AvatarAssetBuilder::setOrigin(uvw::asset::AvatarOrigin origin) {
    _asset->origin = origin;
}

void AvatarAssetBuilder::setIdentity(uvw::asset::AssetIdentity identity) {
    _asset->identity = std::move(identity);
}

void AvatarAssetBuilder::setMetadata(uvw::asset::AssetMetadata metadata) {
    _asset->metadata = std::move(metadata);
}

void AvatarAssetBuilder::setSourceProvenance(uvw::asset::SourceProvenance provenance) {
    _asset->sourceProvenance = std::move(provenance);
}

void AvatarAssetBuilder::setNativeManifest(uvw::asset::NativeAvatarManifest manifest) {
    _asset->nativeManifest = std::move(manifest);
}

void AvatarAssetBuilder::setInverseBindMatrices(std::vector<glm::mat4> inverseBindMatrices) {
    _inverseBindMatrices = std::move(inverseBindMatrices);
}

uvw::avatar::JointIndex AvatarAssetBuilder::addJoint(
    std::string name,
    uvw::avatar::JointIndex parentIndex,
    const uvw::avatar::Transform& localBindTransform) {
    return _asset->deformSkeleton.addJoint(std::move(name), parentIndex, localBindTransform);
}

bool AvatarAssetBuilder::bindCanonicalBone(uvw::avatar::BoneID boneId, uvw::avatar::JointIndex jointIndex) {
    if (!_asset->canonicalRig.bind(boneId, jointIndex)) {
        _diagnostics.push_back(ImportDiagnostic{
            DiagnosticSeverity::Warning,
            "IMP-BIND-01",
            "Failed to bind BoneID " + std::to_string(boneId) + " to JointIndex " + std::to_string(jointIndex),
        });
        return false;
    }
    return true;
}

bool AvatarAssetBuilder::addCustomBone(uvw::avatar::CustomBoneEntry entry) {
    if (!_asset->canonicalRig.addCustomBone(std::move(entry))) {
        _diagnostics.push_back(ImportDiagnostic{
            DiagnosticSeverity::Warning,
            "IMP-CUSTOM-01",
            "Failed to register custom bone.",
        });
        return false;
    }
    return true;
}

void AvatarAssetBuilder::addMesh(uvw::asset::MeshData mesh) {
    mesh.recomputeBoundingBox();
    _asset->meshes.push_back(std::move(mesh));
}

void AvatarAssetBuilder::addMaterial(uvw::asset::MaterialData material) {
    _asset->materials.push_back(std::move(material));
}

void AvatarAssetBuilder::addSkinning(uvw::asset::SkinningData skinning) {
    _asset->skinning.push_back(std::move(skinning));
}

void AvatarAssetBuilder::addMorphTarget(uvw::asset::MorphTargetData morphTarget) {
    _asset->morphTargets.push_back(std::move(morphTarget));
}

void AvatarAssetBuilder::addLogicalExpression(uvw::asset::LogicalExpression expr) {
    _asset->expressions.push_back(std::move(expr));
}

void AvatarAssetBuilder::addResource(uvw::asset::ResourceRef resource) {
    _asset->resources.push_back(std::move(resource));
}

bool AvatarAssetBuilder::addMhcloClothingBinding(
    std::string_view mhcloText,
    std::uint32_t clothingMeshIndex,
    std::uint32_t bodyMeshIndex,
    std::string itemId,
    std::string* errorOut,
    std::string_view mhwJson) {
    if (mhwJson.empty()) {
        return addMhcloClothingBinding(
            mhcloText, clothingMeshIndex, bodyMeshIndex, std::move(itemId),
            std::span<const std::string_view>{}, errorOut);
    }
    const std::array<std::string_view, 1> layers{{mhwJson}};
    return addMhcloClothingBinding(
        mhcloText, clothingMeshIndex, bodyMeshIndex, std::move(itemId),
        std::span<const std::string_view>(layers), errorOut);
}

bool AvatarAssetBuilder::addMhcloClothingBinding(
    std::string_view mhcloText,
    std::uint32_t clothingMeshIndex,
    std::uint32_t bodyMeshIndex,
    std::string itemId,
    std::span<const std::string_view> mhwJsonLayers,
    std::string* errorOut) {
    uvw::asset::AppearanceEntry entry;
    uvw::asset::SkinningData clothingSkinning;
    if (!MhcloClothingImporter::buildAppearanceEntry(
            mhcloText, *_asset, clothingMeshIndex, bodyMeshIndex,
            std::move(itemId), entry, errorOut, &clothingSkinning)) {
        return false;
    }

    for (const auto layer : mhwJsonLayers) {
        if (layer.empty()) continue;
        if (clothingSkinning.vertexCount() == 0) {
            if (errorOut) *errorOut = "MHW overrides require body SkinningData for interpolated garment weights.";
            return false;
        }
        if (!MhwWeightsImporter::applyOverrides(
                layer, _asset->meshes[clothingMeshIndex].vertexCount(),
                _asset->deformSkeleton, _asset->canonicalRig, clothingSkinning, nullptr, errorOut)) {
            return false;
        }
    }

    _asset->appearance.entries.push_back(std::move(entry));
    if (clothingSkinning.vertexCount() > 0) {
        _asset->skinning.push_back(std::move(clothingSkinning));
    }
    return true;
}

bool AvatarAssetBuilder::addMhcloClothingBindingFromFiles(
    const std::filesystem::path& mhcloPath,
    std::string_view rigType,
    std::uint32_t clothingMeshIndex,
    std::uint32_t bodyMeshIndex,
    std::string itemId,
    std::string* errorOut) {
    const auto readTextFile = [](const std::filesystem::path& path, std::string& out) {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) return false;
        out.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        return stream.good() || stream.eof();
    };

    std::string mhcloText;
    if (!readTextFile(mhcloPath, mhcloText)) {
        if (errorOut) *errorOut = "Failed to read MHCLO file: " + mhcloPath.string();
        return false;
    }

    const auto sidecarPaths = MhwSidecarResolver::resolveExisting(mhcloPath, rigType);
    std::vector<std::string> sidecarContents;
    sidecarContents.reserve(sidecarPaths.size());
    for (const auto& path : sidecarPaths) {
        std::string contents;
        if (!readTextFile(path, contents)) {
            if (errorOut) *errorOut = "Failed to read MHW sidecar: " + path.string();
            return false;
        }
        sidecarContents.push_back(std::move(contents));
    }

    std::vector<std::string_view> layers;
    layers.reserve(sidecarContents.size());
    for (const auto& contents : sidecarContents) layers.emplace_back(contents);

    return addMhcloClothingBinding(
        mhcloText, clothingMeshIndex, bodyMeshIndex, std::move(itemId),
        std::span<const std::string_view>(layers), errorOut);
}

ImportResult AvatarAssetBuilder::build() {
    ImportResult result;
    result.diagnostics = _diagnostics;

    const bool staticExternalWithoutSkeleton =
        (_asset->origin == uvw::asset::AvatarOrigin::ImportedExternal) &&
        _asset->deformSkeleton.isEmpty() &&
        _asset->skinning.empty();

    if (!staticExternalWithoutSkeleton) {
        if (!_asset->bindPose.buildFromSkeleton(_asset->deformSkeleton)) {
            result.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Error,
                "IMP-BINDPOSE-01",
                "Failed to build BindPose from DeformSkeleton.",
            });
            return result;
        }
        if (!_inverseBindMatrices.empty() &&
            !_asset->bindPose.overrideInverseBindMatrices(_inverseBindMatrices)) {
            result.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Error,
                "IMP-BINDPOSE-02",
                "Imported inverse bind matrices are invalid or do not match the deform skeleton.",
            });
            return result;
        }

        if (!_asset->canonicalRefPose.buildFromSkeleton(_asset->deformSkeleton, _asset->canonicalRig)) {
            result.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Warning,
                "IMP-REFPOSE-01",
                "Could not capture CanonicalReferencePose from skeleton; falling back to canonical T-Pose.",
            });
            _asset->canonicalRefPose = uvw::avatar::CanonicalReferencePose::buildCanonicalTPose();
        }

        const auto caps = _asset->canonicalRig.computeCapabilities();
        if (!caps.hasNeck) {
            result.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Info,
                "IMP-OPT-NECK",
                "Optional Core bone 'Neck' is absent; runtime will use virtual Neck anchor at Head pivot.",
            });
        }
    }

    const auto val = uvw::asset::AvatarAssetValidator::validate(*_asset);
    if (!val.valid) {
        for (const auto& err : val.errors) {
            result.diagnostics.push_back(ImportDiagnostic{
                DiagnosticSeverity::Error,
                "IMP-VAL-ERR",
                err,
            });
        }
        return result;
    }

    result.success = true;
    result.asset = _asset;
    return result;
}

} // namespace uvw::import
