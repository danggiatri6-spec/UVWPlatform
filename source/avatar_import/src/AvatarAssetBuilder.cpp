#include "uvw/import/AvatarAssetBuilder.hpp"
#include "uvw/import/MhcloClothingImporter.hpp"
#include "uvw/import/MhwWeightsImporter.hpp"
#include "uvw/import/MhwSidecarResolver.hpp"
#include "uvw/import/ObjImporter.hpp"

#include <fstream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <system_error>
#include <iterator>
#include <string>
#include <vector>

#include <array>

#include <uvw/avatar/CanonicalReferencePose.hpp>

namespace uvw::import {

namespace {

bool readTextFile(const std::filesystem::path& path, std::string& out) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    out.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    return stream.good() || stream.eof();
}

std::string mhcloValue(std::string_view text, std::string_view key) {
    std::istringstream input{std::string(text)};
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream words(line);
        std::string token;
        if (!(words >> token) || token != key) continue;
        std::string value;
        if (words >> value) return value;
    }
    return {};
}

bool parseFloatToken(const std::string& token, float& value) {
    try {
        std::size_t consumed = 0;
        value = std::stof(token, &consumed);
        return consumed == token.size() && std::isfinite(value);
    } catch (...) { return false; }
}

bool parseBoolToken(const std::string& token) {
    std::string lower = token;
    std::transform(lower.begin(), lower.end(), lower.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower == "true" || lower == "t" || lower == "1";
}

std::string normalizedResourceUri(const std::filesystem::path& path) {
    return std::filesystem::absolute(path).lexically_normal().generic_string();
}

// Resolve a referenced asset only when it remains inside the directory that owns
// the reference. canonical() also prevents a symlink inside the bundle from
// redirecting an otherwise relative path outside that directory.
bool resolveContainedRegularFile(
    const std::filesystem::path& baseDirectory,
    std::string reference,
    std::filesystem::path& resolvedPath,
    std::string* errorOut,
    std::string_view referenceKind) {
    std::replace(reference.begin(), reference.end(), '\\', '/');
    const std::filesystem::path relativePath(reference);
    const bool hasWindowsDrivePrefix = reference.size() >= 2 &&
        std::isalpha(static_cast<unsigned char>(reference[0])) && reference[1] == ':';
    if (reference.empty() || reference.find('\0') != std::string::npos ||
        hasWindowsDrivePrefix || relativePath.is_absolute() ||
        relativePath.has_root_name() || relativePath.has_root_directory()) {
        if (errorOut) *errorOut = std::string(referenceKind) + " must be a relative path inside its owning directory.";
        return false;
    }

    std::error_code ec;
    const auto effectiveBase = baseDirectory.empty()
        ? std::filesystem::current_path(ec)
        : baseDirectory;
    if (ec) {
        if (errorOut) *errorOut = "Failed to resolve current directory for " + std::string(referenceKind) + ".";
        return false;
    }
    const auto canonicalBase = std::filesystem::canonical(effectiveBase, ec);
    if (ec) {
        if (errorOut) *errorOut = "Failed to resolve " + std::string(referenceKind) + " base directory: " + baseDirectory.string();
        return false;
    }
    const auto candidate = std::filesystem::canonical(canonicalBase / relativePath, ec);
    if (ec) {
        if (errorOut) *errorOut = "Failed to resolve " + std::string(referenceKind) + ": " + (canonicalBase / relativePath).string();
        return false;
    }
    const auto relativeToBase = candidate.lexically_relative(canonicalBase);
    if (relativeToBase.empty() || relativeToBase.is_absolute() ||
        *relativeToBase.begin() == std::filesystem::path("..")) {
        if (errorOut) *errorOut = std::string(referenceKind) + " escapes its owning directory: " + reference;
        return false;
    }
    if (!std::filesystem::is_regular_file(candidate, ec) || ec) {
        if (errorOut) *errorOut = std::string(referenceKind) + " is not a readable regular file: " + candidate.string();
        return false;
    }
    resolvedPath = candidate;
    return true;
}

std::string textureMediaType(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".webp") return "image/webp";
    if (ext == ".tga") return "image/x-tga";
    return "application/octet-stream";
}

bool loadMhmat(const std::filesystem::path& path, uvw::asset::MaterialData& material,
    std::vector<uvw::asset::ResourceRef>& resources, std::string* errorOut) {
    std::string content;
    if (!readTextFile(path, content)) {
        if (errorOut) *errorOut = "Failed to read MHMAT material file: " + path.string();
        return false;
    }
    material.name = path.stem().string();
    material.semanticRole = uvw::asset::MaterialSemanticRole::Clothing;
    std::istringstream input(content);
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream words(line);
        std::string key;
        if (!(words >> key) || key.starts_with("#") || key.starts_with("//")) continue;
        std::string a, b, c;
        if (key == "name") {
            if (words >> a) material.name = a;
        } else if (key == "diffuseColor" && (words >> a >> b >> c)) {
            if (!parseFloatToken(a, material.baseColorFactor.r) ||
                !parseFloatToken(b, material.baseColorFactor.g) ||
                !parseFloatToken(c, material.baseColorFactor.b) ||
                material.baseColorFactor.r < 0.0f || material.baseColorFactor.r > 1.0f ||
                material.baseColorFactor.g < 0.0f || material.baseColorFactor.g > 1.0f ||
                material.baseColorFactor.b < 0.0f || material.baseColorFactor.b > 1.0f) {
                if (errorOut) *errorOut = "MHMAT diffuseColor contains an invalid number.";
                return false;
            }
            material.extensions["mpfb2.explicitDiffuseColor"] = true;
        } else if (key == "metallic" && (words >> a)) {
            if (!parseFloatToken(a, material.metallicFactor) ||
                material.metallicFactor < 0.0f || material.metallicFactor > 1.0f) {
                if (errorOut) *errorOut = "MHMAT metallic contains an invalid number.";
                return false;
            }
        } else if (key == "roughness" && (words >> a)) {
            if (!parseFloatToken(a, material.roughnessFactor) ||
                material.roughnessFactor < 0.0f || material.roughnessFactor > 1.0f) {
                if (errorOut) *errorOut = "MHMAT roughness contains an invalid number.";
                return false;
            }
        } else if (key == "opacity" && (words >> a)) {
            if (!parseFloatToken(a, material.baseColorFactor.a) ||
                material.baseColorFactor.a < 0.0f || material.baseColorFactor.a > 1.0f) {
                if (errorOut) *errorOut = "MHMAT opacity contains an invalid number.";
                return false;
            }
        } else if (key == "transparent" && (words >> a)) {
            if (parseBoolToken(a)) material.alphaMode = uvw::asset::AlphaMode::Blend;
        } else if (key == "backfaceCull" && (words >> a)) {
            material.doubleSided = !parseBoolToken(a);
        } else {
            std::string canonical = key;
            if (canonical == "diffusemapTexture" || canonical == "albedoTexture" ||
                canonical == "albedoMapTexture" || canonical == "basecolorTexture" ||
                canonical == "basecolorMapTexture") canonical = "diffuseTexture";
            if (canonical == "bumpTexture") canonical = "bumpmapTexture";
            if (canonical == "opacityTexture" || canonical == "opacityMapTexture") canonical = "opacitymapTexture";
            if (canonical == "emissiveTexture" || canonical == "emissionTexture") canonical = "emissionColorMapTexture";
            if (canonical == "sssTexture" || canonical == "sssMapTexture") canonical = "subsurfaceColorMapTexture";
            if (canonical == "diffuseTexture" || canonical == "normalmapTexture" ||
                canonical == "roughnessmapTexture" || canonical == "metallicmapTexture" ||
                canonical == "aomapTexture" || canonical == "emissionColorMapTexture" ||
                canonical == "bumpmapTexture" || canonical == "specularmapTexture" ||
                canonical == "displacementmapTexture" || canonical == "transparencymapTexture" ||
                canonical == "subsurfaceColorMapTexture") {
                if (!(words >> a)) continue;
                std::filesystem::path texturePath;
                if (!resolveContainedRegularFile(
                        path.parent_path(), a, texturePath, errorOut, "MHMAT texture reference")) {
                    return false;
                }
                uvw::asset::ResourceRef resource;
                resource.uri = normalizedResourceUri(texturePath);
                resource.resourceId = resource.uri;
                resource.mediaType = textureMediaType(texturePath);
                const auto existing = std::find_if(resources.begin(), resources.end(),
                    [&](const uvw::asset::ResourceRef& item) { return item.resourceId == resource.resourceId; });
                if (existing == resources.end()) resources.push_back(resource);
                const uvw::asset::TextureRef texture{resource.resourceId, 0};
                if (canonical == "diffuseTexture") material.baseColorTexture = texture;
                else if (canonical == "normalmapTexture") material.normalTexture = texture;
                else if (canonical == "aomapTexture") material.occlusionTexture = texture;
                else if (canonical == "emissionColorMapTexture") material.emissiveTexture = texture;
                else
                    material.extensions["mpfb2." + canonical] = resource.uri;
            }
        }
    }
    if (material.baseColorFactor.a < 0.999f && material.alphaMode == uvw::asset::AlphaMode::Opaque)
        material.alphaMode = uvw::asset::AlphaMode::Blend;
    return true;
}

} // namespace


AvatarAssetBuilder::AvatarAssetBuilder()
    : _asset(std::make_shared<uvw::asset::AvatarAsset>()) {}

AvatarAssetBuilder::AvatarAssetBuilder(const uvw::asset::AvatarAsset& source)
    : _asset(std::make_shared<uvw::asset::AvatarAsset>(source)),
      _inverseBindMatrices(source.bindPose.inverseBindMatrices()) {}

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

    const auto existingSkinningCount = static_cast<std::size_t>(std::count_if(
        _asset->skinning.begin(), _asset->skinning.end(),
        [clothingMeshIndex](const uvw::asset::SkinningData& skinning) {
            return skinning.meshIndex == clothingMeshIndex;
        }));
    if (existingSkinningCount > 1u) {
        if (errorOut) *errorOut = "MHCLO binding cannot replace ambiguous duplicate SkinningData entries for the clothing mesh.";
        return false;
    }

    bool hasMhwOverrideLayer = false;
    for (const auto layer : mhwJsonLayers) {
        if (layer.empty()) continue;
        hasMhwOverrideLayer = true;
        if (clothingSkinning.vertexCount() == 0) {
            if (errorOut) *errorOut = "MHW overrides require body SkinningData for interpolated garment weights.";
            return false;
        }
        if (!MhwWeightsImporter::applyOverrides(
                layer, _asset->meshes[clothingMeshIndex].vertexCount(),
                _asset->deformSkeleton, _asset->canonicalRig, clothingSkinning, nullptr, errorOut,
                _asset->meshes[clothingMeshIndex].sourceVertexIndices,
                _asset->meshes[clothingMeshIndex].sourceVertexCount)) {
            return false;
        }
    }
    if (hasMhwOverrideLayer && !MhwWeightsImporter::normalizeFinalWeights(
            _asset->meshes[clothingMeshIndex].vertexCount(), clothingSkinning, errorOut)) {
        return false;
    }

    _asset->appearance.entries.push_back(std::move(entry));
    if (clothingSkinning.vertexCount() > 0) {
        const auto existingSkinning = std::find_if(
            _asset->skinning.begin(), _asset->skinning.end(),
            [clothingMeshIndex](const uvw::asset::SkinningData& skinning) {
                return skinning.meshIndex == clothingMeshIndex;
            });
        if (existingSkinning != _asset->skinning.end()) {
            *existingSkinning = std::move(clothingSkinning);
        } else {
            _asset->skinning.push_back(std::move(clothingSkinning));
        }
    }
    return true;
}

bool AvatarAssetBuilder::addMhcloClothingAssetFromFiles(
    const std::filesystem::path& mhcloPath, std::string_view rigType,
    std::uint32_t bodyMeshIndex, std::string itemId,
    std::uint32_t* meshIndexOut, std::string* errorOut) {
    if (!MhwSidecarResolver::isValidRigType(rigType)) {
        if (errorOut) *errorOut = "MHCLO rig type contains invalid path characters.";
        return false;
    }
    if (bodyMeshIndex >= _asset->meshes.size()) {
        if (errorOut) *errorOut = "MHCLO bodyMeshIndex is out of range.";
        return false;
    }
    std::string mhcloText;
    if (!readTextFile(mhcloPath, mhcloText)) {
        if (errorOut) *errorOut = "Failed to read MHCLO file: " + mhcloPath.string();
        return false;
    }
    const std::string objName = mhcloValue(mhcloText, "obj_file");
    if (objName.empty()) {
        if (errorOut) *errorOut = "MHCLO file is missing required obj_file.";
        return false;
    }
    std::filesystem::path objPath;
    if (!resolveContainedRegularFile(
            mhcloPath.parent_path(), objName, objPath, errorOut, "MHCLO obj_file")) {
        return false;
    }
    ObjImporter objImporter;
    const ImportResult objResult = objImporter.importFromFile(objPath);
    if (!objResult.success || !objResult.asset || objResult.asset->meshes.size() != 1) {
        if (errorOut) {
            *errorOut = "Failed to import MHCLO companion OBJ: " + objPath.string();
            if (!objResult.diagnostics.empty()) *errorOut += " (" + objResult.diagnostics.front().message + ")";
        }
        return false;
    }

    const std::size_t oldMeshCount = _asset->meshes.size();
    const std::size_t oldMaterialCount = _asset->materials.size();
    const std::size_t oldResourceCount = _asset->resources.size();
    const std::size_t oldSkinningCount = _asset->skinning.size();
    const std::size_t oldAppearanceCount = _asset->appearance.entries.size();
    auto garment = objResult.asset->meshes.front();
    const std::string garmentName = mhcloValue(mhcloText, "name");
    garment.name = garmentName.empty() ? mhcloPath.stem().string() : garmentName;

    const std::string materialName = mhcloValue(mhcloText, "material");
    if (!materialName.empty()) {
        uvw::asset::MaterialData material;
        std::vector<uvw::asset::ResourceRef> materialResources;
        std::filesystem::path materialPath;
        if (!resolveContainedRegularFile(
                mhcloPath.parent_path(), materialName, materialPath, errorOut, "MHCLO material")) {
            return false;
        }
        if (!loadMhmat(materialPath, material, materialResources, errorOut)) return false;
        const auto materialIndex = static_cast<std::uint32_t>(_asset->materials.size());
        for (auto& submesh : garment.submeshes) submesh.materialIndex = materialIndex;
        _asset->materials.push_back(std::move(material));
        for (auto& resource : materialResources) {
            const auto existing = std::find_if(_asset->resources.begin(), _asset->resources.end(),
                [&](const uvw::asset::ResourceRef& item) { return item.resourceId == resource.resourceId; });
            if (existing == _asset->resources.end()) _asset->resources.push_back(std::move(resource));
        }
    } else {
        const auto materialBase = static_cast<std::uint32_t>(_asset->materials.size());
        for (const auto& material : objResult.asset->materials) _asset->materials.push_back(material);
        for (auto& submesh : garment.submeshes) submesh.materialIndex += materialBase;
    }

    const auto clothingMeshIndex = static_cast<std::uint32_t>(_asset->meshes.size());
    addMesh(std::move(garment));
    const auto sidecarPaths = MhwSidecarResolver::resolveExisting(mhcloPath, rigType);
    std::vector<std::string> sidecarContents;
    sidecarContents.reserve(sidecarPaths.size());
    for (const auto& path : sidecarPaths) {
        std::filesystem::path containedSidecarPath;
        if (!resolveContainedRegularFile(
                mhcloPath.parent_path(), path.filename().generic_string(),
                containedSidecarPath, errorOut, "MHW sidecar")) {
            _asset->meshes.resize(oldMeshCount);
            _asset->materials.resize(oldMaterialCount);
            _asset->resources.resize(oldResourceCount);
            return false;
        }
        std::string contents;
        if (!readTextFile(containedSidecarPath, contents)) {
            if (errorOut) *errorOut = "Failed to read MHW sidecar: " + containedSidecarPath.string();
            _asset->meshes.resize(oldMeshCount);
            _asset->materials.resize(oldMaterialCount);
            _asset->resources.resize(oldResourceCount);
            return false;
        }
        sidecarContents.push_back(std::move(contents));
    }
    std::vector<std::string_view> layers;
    layers.reserve(sidecarContents.size());
    for (const auto& contents : sidecarContents) layers.emplace_back(contents);
    if (!addMhcloClothingBinding(mhcloText, clothingMeshIndex, bodyMeshIndex,
            std::move(itemId), std::span<const std::string_view>(layers), errorOut)) {
        _asset->meshes.resize(oldMeshCount);
        _asset->materials.resize(oldMaterialCount);
        _asset->resources.resize(oldResourceCount);
        _asset->skinning.resize(oldSkinningCount);
        _asset->appearance.entries.resize(oldAppearanceCount);
        return false;
    }
    if (meshIndexOut) *meshIndexOut = clothingMeshIndex;
    return true;
}

bool AvatarAssetBuilder::addMhcloClothingBindingFromFiles(
    const std::filesystem::path& mhcloPath,
    std::string_view rigType,
    std::uint32_t clothingMeshIndex,
    std::uint32_t bodyMeshIndex,
    std::string itemId,
    std::string* errorOut) {
    if (!MhwSidecarResolver::isValidRigType(rigType)) {
        if (errorOut) *errorOut = "MHCLO rig type contains invalid path characters.";
        return false;
    }
    if (clothingMeshIndex >= _asset->meshes.size() || bodyMeshIndex >= _asset->meshes.size() ||
        clothingMeshIndex == bodyMeshIndex) {
        if (errorOut) *errorOut = "MHCLO existing-mesh binding has invalid clothing/body mesh indices.";
        return false;
    }
    const auto& bodyMesh = _asset->meshes[bodyMeshIndex];
    const auto& clothingMesh = _asset->meshes[clothingMeshIndex];
    const auto hasExactSourceCorrespondence = [](const uvw::asset::MeshData& mesh) {
        return !mesh.sourceTopologyId.empty() && !mesh.sourceTopologyVersion.empty() &&
               mesh.sourceVertexCount > 0 &&
               mesh.sourceVertexIndices.size() == mesh.vertexCount();
    };
    if (!hasExactSourceCorrespondence(bodyMesh)) {
        if (errorOut) {
            *errorOut = "MHCLO existing-GLB binding requires explicit body sourceTopologyId, "
                        "sourceTopologyVersion, sourceVertexCount, and one _UVW_SOURCE_VERTEX_ID "
                        "per body render vertex; identity-by-index fallback is not accepted.";
        }
        return false;
    }
    if (!hasExactSourceCorrespondence(clothingMesh)) {
        if (errorOut) {
            *errorOut = "MHCLO existing-GLB binding requires explicit clothing sourceTopologyId, "
                        "sourceTopologyVersion, sourceVertexCount, and one _UVW_SOURCE_VERTEX_ID "
                        "per clothing render vertex so MHCLO fit records can be expanded across seams.";
        }
        return false;
    }

    std::string mhcloText;
    if (!readTextFile(mhcloPath, mhcloText)) {
        if (errorOut) *errorOut = "Failed to read MHCLO file: " + mhcloPath.string();
        return false;
    }

    const auto sidecarPaths = MhwSidecarResolver::resolveExisting(mhcloPath, rigType);
    std::vector<std::string> sidecarContents;
    sidecarContents.reserve(sidecarPaths.size());
    for (const auto& path : sidecarPaths) {
        std::filesystem::path containedSidecarPath;
        if (!resolveContainedRegularFile(
                mhcloPath.parent_path(), path.filename().generic_string(),
                containedSidecarPath, errorOut, "MHW sidecar")) {
            return false;
        }
        std::string contents;
        if (!readTextFile(containedSidecarPath, contents)) {
            if (errorOut) *errorOut = "Failed to read MHW sidecar: " + containedSidecarPath.string();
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
