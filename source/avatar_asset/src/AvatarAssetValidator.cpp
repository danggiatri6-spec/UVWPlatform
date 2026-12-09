#include "uvw/asset/AvatarAsset.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

#include <uvw/avatar/SkeletonValidator.hpp>

namespace uvw::asset {

namespace {

bool isFiniteVec2(const glm::vec2& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y);
}

bool isFiniteVec3(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool isFiniteVec4(const glm::vec4& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.w);
}

void checkTexRef(
    const TextureRef& ref,
    const std::unordered_set<ResourceId>& validResources,
    const std::string& label,
    AssetValidationResult& out) {
    if (!ref.resourceId.empty() && !validResources.contains(ref.resourceId)) {
        out.valid = false;
        out.errors.push_back(label + " references missing texture resourceId: " + ref.resourceId);
    }
}

void validateMesh(
    std::size_t meshIdx,
    const MeshData& mesh,
    std::size_t materialCount,
    const std::unordered_set<ResourceId>& validResources,
    AssetValidationResult& out) {
    if (!mesh.resourceId.empty() && !validResources.contains(mesh.resourceId)) {
        out.valid = false;
        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " references missing resourceId: " + mesh.resourceId);
    }

    if (mesh.positions.empty()) {
        out.valid = false;
        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has empty positions.");
        return;
    }

    const std::size_t vCount = mesh.positions.size();
    if (!mesh.sourceVertexIndices.empty()) {
        if (mesh.sourceVertexIndices.size() != vCount) {
            out.valid = false;
            out.errors.push_back("Mesh " + std::to_string(meshIdx) + " sourceVertexIndices count mismatch.");
        } else {
            for (const std::uint32_t sourceIndex : mesh.sourceVertexIndices) {
                if (mesh.sourceVertexCount != 0 && sourceIndex >= mesh.sourceVertexCount) {
                    out.valid = false;
                    out.errors.push_back("Mesh " + std::to_string(meshIdx) + " sourceVertexIndices contains an out-of-range source index.");
                    break;
                }
            }
        }
    }
    for (std::size_t v = 0; v < vCount; ++v) {
        if (!isFiniteVec3(mesh.positions[v])) {
            out.valid = false;
            out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has non-finite position.");
            break;
        }
    }

    if (!mesh.normals.empty()) {
        if (mesh.normals.size() != vCount) {
            out.valid = false;
            out.errors.push_back("Mesh " + std::to_string(meshIdx) + " normals count mismatch.");
        } else {
            for (const auto& n : mesh.normals) {
                if (!isFiniteVec3(n)) {
                    out.valid = false;
                    out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has non-finite normal.");
                    break;
                }
            }
        }
    }

    if (!mesh.tangents.empty()) {
        if (mesh.tangents.size() != vCount) {
            out.valid = false;
            out.errors.push_back("Mesh " + std::to_string(meshIdx) + " tangents count mismatch.");
        } else {
            for (const auto& tangent : mesh.tangents) {
                if (!isFiniteVec4(tangent)) {
                    out.valid = false;
                    out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has non-finite tangent.");
                    break;
                }
            }
        }
    }

    auto checkUv = [&](const std::vector<glm::vec2>& uvs, const char* name) {
        if (!uvs.empty()) {
            if (uvs.size() != vCount) {
                out.valid = false;
                out.errors.push_back("Mesh " + std::to_string(meshIdx) + " " + name + " count mismatch.");
            } else {
                for (const auto& uv : uvs) {
                    if (!isFiniteVec2(uv)) {
                        out.valid = false;
                        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has non-finite " + name + ".");
                        break;
                    }
                }
            }
        }
    };
    checkUv(mesh.texCoords0, "texCoords0");
    checkUv(mesh.texCoords1, "texCoords1");
    checkUv(mesh.texCoords2, "texCoords2");

    if (!mesh.vertexColors.empty() && mesh.vertexColors.size() != vCount) {
        out.valid = false;
        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " vertexColors count mismatch.");
    }

    if (mesh.indices.empty() || (mesh.indices.size() % 3) != 0) {
        out.valid = false;
        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has empty or non-triangle indices.");
    } else {
        for (const std::uint32_t idx : mesh.indices) {
            if (idx >= vCount) {
                out.valid = false;
                out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has out-of-range vertex index.");
                break;
            }
        }
    }

    if (mesh.submeshes.empty()) {
        out.valid = false;
        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has no submeshes.");
    }
    for (const auto& sub : mesh.submeshes) {
        if (sub.indexCount == 0 ||
            static_cast<std::size_t>(sub.indexOffset) + sub.indexCount > mesh.indices.size()) {
            out.valid = false;
            out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has invalid submesh index range.");
        }
        if (sub.materialIndex >= materialCount) {
            out.valid = false;
            out.errors.push_back("Mesh " + std::to_string(meshIdx) + " submesh references out-of-range materialIndex.");
        }
    }

    if (!mesh.boundingBox.isValid()) {
        out.valid = false;
        out.errors.push_back("Mesh " + std::to_string(meshIdx) + " has invalid bounding box.");
    }
}

void validateSkinning(
    std::size_t skinIdx,
    const SkinningData& skin,
    const std::vector<MeshData>& meshes,
    std::size_t jointCount,
    const std::unordered_set<ResourceId>& validResources,
    AssetValidationResult& out) {
    if (!skin.resourceId.empty() && !validResources.contains(skin.resourceId)) {
        out.valid = false;
        out.errors.push_back("Skinning " + std::to_string(skinIdx) + " references missing resourceId: " + skin.resourceId);
    }
    if (skin.meshIndex >= meshes.size()) {
        out.valid = false;
        out.errors.push_back("Skinning " + std::to_string(skinIdx) + " references out-of-range meshIndex.");
        return;
    }

    if (!skin.inverseBindMatrices.empty()) {
        if (skin.inverseBindMatrices.size() != jointCount) {
            out.valid = false;
            out.errors.push_back("Skinning " + std::to_string(skinIdx) + " inverseBindMatrices count does not match skeleton joint count.");
            return;
        }
        for (const auto& matrix : skin.inverseBindMatrices) {
            for (int col = 0; col < 4; ++col) {
                for (int row = 0; row < 4; ++row) {
                    if (!std::isfinite(matrix[col][row])) {
                        out.valid = false;
                        out.errors.push_back("Skinning " + std::to_string(skinIdx) + " has non-finite inverse bind matrix.");
                        return;
                    }
                }
            }
        }
    }

    const std::size_t vCount = meshes[skin.meshIndex].vertexCount();
    if (skin.vertexInfluenceOffsets.size() != vCount + 1) {
        out.valid = false;
        out.errors.push_back("Skinning " + std::to_string(skinIdx) + " vertexCount does not match mesh vertexCount.");
        return;
    }
    if (skin.vertexInfluenceOffsets.front() != 0 ||
        skin.vertexInfluenceOffsets.back() != skin.influences.size()) {
        out.valid = false;
        out.errors.push_back("Skinning " + std::to_string(skinIdx) + " CSR offsets are malformed.");
        return;
    }

    for (std::size_t v = 0; v < vCount; ++v) {
        const std::uint32_t begin = skin.vertexInfluenceOffsets[v];
        const std::uint32_t end = skin.vertexInfluenceOffsets[v + 1];
        if (begin > end) {
            out.valid = false;
            out.errors.push_back("Skinning " + std::to_string(skinIdx) + " CSR offsets are not monotonic.");
            return;
        }
        float sum = 0.0f;
        for (std::uint32_t k = begin; k < end; ++k) {
            const SkinInfluence& inf = skin.influences[k];
            if (!std::isfinite(inf.weight) ||
                (!skin.allowSignedWeights && (inf.weight < 0.0f || inf.weight > 1.0f))) {
                out.valid = false;
                out.errors.push_back("Skinning " + std::to_string(skinIdx) + " has invalid weight for its signed-weight policy.");
                return;
            }
            if (std::abs(inf.weight) > 0.0f &&
                (inf.jointIndex < 0 || static_cast<std::size_t>(inf.jointIndex) >= jointCount)) {
                out.valid = false;
                out.errors.push_back("Skinning " + std::to_string(skinIdx) + " has out-of-range JointIndex.");
                return;
            }
            sum += inf.weight;
        }
        if (std::abs(sum - 1.0f) > 1e-3f) {
            out.valid = false;
            out.errors.push_back("Skinning " + std::to_string(skinIdx) + " vertex weights do not sum to 1.0 (zero-weight or unnormalized vertex).");
            return;
        }
    }
}

} // namespace

AssetValidationResult AvatarAssetValidator::validate(const AvatarAsset& asset) {
    AssetValidationResult res;

    if (asset.identity.avatarUuid.empty() || asset.identity.schemaVersion.empty()) {
        res.valid = false;
        res.errors.emplace_back("AvatarAsset identity missing avatarUuid or schemaVersion.");
    }

    if (asset.origin == AvatarOrigin::NativeMakeHuman) {
        if (!asset.nativeManifest.isComplete()) {
            res.valid = false;
            res.errors.emplace_back(
                "NativeMakeHuman AvatarAsset requires a complete NativeAvatarManifest "
                "(manifestId, topologyStandard, skeletonStandard, morphTargetSetVersion).");
        }
        if (asset.sourceProvenance.sourceFormat != "native" &&
            asset.sourceProvenance.sourceFormat != "makehuman") {
            res.valid = false;
            res.errors.push_back(
                "NativeMakeHuman AvatarAsset has incompatible sourceFormat: " +
                asset.sourceProvenance.sourceFormat);
        }
        if (asset.identity.assetVersion.empty() || asset.identity.morphParamVersion.empty()) {
            res.valid = false;
            res.errors.emplace_back(
                "NativeMakeHuman AvatarAsset identity missing assetVersion or morphParamVersion.");
        }
        if ((asset.nativeManifest.hasBodyMorphSliders ||
             asset.nativeManifest.hasFaceMorphSliders ||
             asset.nativeManifest.hasMuscleMorphSliders) &&
            asset.morphTargets.empty()) {
            res.valid = false;
            res.errors.emplace_back(
                "NativeMakeHuman AvatarAsset declares morph sliders in manifest but has no morphTargets.");
        }
    }

    std::unordered_set<ResourceId> validResources;
    for (const auto& r : asset.resources) {
        if (r.resourceId.empty() || !validResources.insert(r.resourceId).second) {
            res.valid = false;
            res.errors.push_back("Duplicate or empty resourceId: " + r.resourceId);
        }
        if (!r.embeddedData.empty() && r.byteLength != r.embeddedData.size()) {
            res.valid = false;
            res.errors.push_back("Resource " + r.resourceId + " byteLength does not match embeddedData size.");
        }
    }

    const bool allowStaticExternalWithoutSkeleton =
        (asset.origin == AvatarOrigin::ImportedExternal) &&
        asset.deformSkeleton.isEmpty() &&
        asset.skinning.empty();

    if (!allowStaticExternalWithoutSkeleton) {
        const auto skelVal = uvw::avatar::SkeletonValidator::validate(asset.deformSkeleton);
        if (!skelVal.valid) {
            res.valid = false;
            for (const auto& e : skelVal.errors) {
                res.errors.push_back("DeformSkeleton: " + e);
            }
        }

        if (!asset.bindPose.isValid() || asset.bindPose.jointCount() != asset.deformSkeleton.jointCount()) {
            res.valid = false;
            res.errors.emplace_back("BindPose is invalid or jointCount mismatches DeformSkeleton.");
        }

        std::vector<std::string> rigErrors;
        if (!asset.canonicalRig.validate(asset.deformSkeleton, &rigErrors)) {
            res.valid = false;
            res.errors.insert(res.errors.end(), rigErrors.begin(), rigErrors.end());
        }
    }

    if (asset.meshes.empty()) {
        res.valid = false;
        res.errors.emplace_back("AvatarAsset must contain at least one MeshData.");
    }
    if (asset.materials.empty()) {
        res.valid = false;
        res.errors.emplace_back("AvatarAsset must contain at least one MaterialData.");
    }

    for (std::size_t i = 0; i < asset.meshes.size(); ++i) {
        validateMesh(i, asset.meshes[i], asset.materials.size(), validResources, res);
    }

    for (std::size_t m = 0; m < asset.materials.size(); ++m) {
        const auto& mat = asset.materials[m];
        if (!isFiniteVec4(mat.baseColorFactor) || !isFiniteVec3(mat.emissiveFactor) ||
            !std::isfinite(mat.metallicFactor) || !std::isfinite(mat.roughnessFactor) ||
            !std::isfinite(mat.normalScale) || !std::isfinite(mat.occlusionStrength) ||
            !std::isfinite(mat.alphaCutoff)) {
            res.valid = false;
            res.errors.push_back("Material " + std::to_string(m) + " has non-finite PBR factor.");
        }
        const std::string prefix = "Material " + std::to_string(m);
        checkTexRef(mat.baseColorTexture, validResources, prefix + " baseColorTexture", res);
        checkTexRef(mat.metallicRoughnessTexture, validResources, prefix + " metallicRoughnessTexture", res);
        checkTexRef(mat.normalTexture, validResources, prefix + " normalTexture", res);
        checkTexRef(mat.occlusionTexture, validResources, prefix + " occlusionTexture", res);
        checkTexRef(mat.emissiveTexture, validResources, prefix + " emissiveTexture", res);
    }

    for (std::size_t i = 0; i < asset.skinning.size(); ++i) {
        validateSkinning(i, asset.skinning[i], asset.meshes, asset.deformSkeleton.jointCount(), validResources, res);
    }

    std::unordered_set<std::string> seenMorphIds;
    std::unordered_map<std::string, std::vector<const MorphTargetData*>> morphsById;
    const auto hasSemanticMapping = [](const MorphTargetData& morph) {
        const auto it = morph.extensions.find("uvw.semanticMapping");
        const auto* value = it == morph.extensions.end() ? nullptr : std::get_if<bool>(&it->second.data);
        return value && *value;
    };
    for (std::size_t i = 0; i < asset.morphTargets.size(); ++i) {
        const auto& mt = asset.morphTargets[i];
        if (mt.morphId.empty()) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + std::to_string(i) + " has empty morphId.");
        } else {
            auto& sameId = morphsById[mt.morphId];
            if (sameId.empty()) {
                seenMorphIds.insert(mt.morphId);
            } else {
                const auto& first = *sameId.front();
                const bool sameSemantic = hasSemanticMapping(first) && hasSemanticMapping(mt);
                const bool sameDefinition =
                    first.name == mt.name && first.category == mt.category &&
                    std::abs(first.defaultWeight - mt.defaultWeight) <= 1.0e-6f &&
                    std::abs(first.minWeight - mt.minWeight) <= 1.0e-6f &&
                    std::abs(first.maxWeight - mt.maxWeight) <= 1.0e-6f &&
                    first.expressionTags == mt.expressionTags;
                const bool distinctMesh = std::none_of(sameId.begin(), sameId.end(),
                    [&](const MorphTargetData* existing) { return existing->meshIndex == mt.meshIndex; });
                if (!sameSemantic || !sameDefinition || !distinctMesh) {
                    res.valid = false;
                    res.errors.push_back("MorphTarget " + mt.morphId +
                        " duplicates an ID without a consistent cross-mesh UVW semantic mapping.");
                }
            }
            sameId.push_back(&mt);
        }
        if (mt.meshIndex >= asset.meshes.size()) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + std::to_string(i) + " references out-of-range meshIndex.");
            continue;
        }
        const std::size_t vCount = asset.meshes[mt.meshIndex].vertexCount();
        if (mt.positionDeltas.size() != vCount) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + mt.morphId + " positionDeltas count mismatch.");
        }
        for (const auto& d : mt.positionDeltas) {
            if (!isFiniteVec3(d)) {
                res.valid = false;
                res.errors.push_back("MorphTarget " + mt.morphId + " has non-finite delta.");
                break;
            }
        }
        if (!mt.normalDeltas.empty() && mt.normalDeltas.size() != vCount) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + mt.morphId + " normalDeltas count mismatch.");
        }
        if (!mt.normalDeltas.empty() && asset.meshes[mt.meshIndex].normals.empty()) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + mt.morphId + " has normalDeltas but its mesh has no base normals.");
        }
        for (const auto& d : mt.normalDeltas) {
            if (!isFiniteVec3(d)) {
                res.valid = false;
                res.errors.push_back("MorphTarget " + mt.morphId + " has non-finite normal delta.");
                break;
            }
        }
        if (!mt.tangentDeltas.empty() && mt.tangentDeltas.size() != vCount) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + mt.morphId + " tangentDeltas count mismatch.");
        }
        if (!mt.tangentDeltas.empty() && asset.meshes[mt.meshIndex].tangents.empty()) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + mt.morphId + " has tangentDeltas but its mesh has no base tangents.");
        }
        for (const auto& d : mt.tangentDeltas) {
            if (!isFiniteVec3(d)) {
                res.valid = false;
                res.errors.push_back("MorphTarget " + mt.morphId + " has non-finite tangent delta.");
                break;
            }
        }
        if (!mt.hasValidWeightRange()) {
            res.valid = false;
            res.errors.push_back("MorphTarget " + mt.morphId + " has invalid weight range.");
        }
    }

    std::unordered_set<std::string> seenExprIds;
    for (const auto& expr : asset.expressions) {
        if (expr.expressionId.empty() || !seenExprIds.insert(expr.expressionId).second) {
            res.valid = false;
            res.errors.push_back("Duplicate or empty expressionId: " + expr.expressionId);
        }
        for (const auto& b : expr.bindings) {
            if (!seenMorphIds.contains(b.morphId)) {
                res.valid = false;
                res.errors.push_back("Expression '" + expr.expressionId + "' references missing morphId: " + b.morphId);
            }
            if (!std::isfinite(b.weightMultiplier)) {
                res.valid = false;
                res.errors.push_back("Expression '" + expr.expressionId + "' has non-finite weightMultiplier.");
            }
        }
    }

    std::unordered_set<std::string> appearanceItemIds;
    for (const auto& entry : asset.appearance.entries) {
        if (entry.itemId.empty() || !appearanceItemIds.insert(entry.itemId).second) {
            res.valid = false;
            res.errors.push_back("Appearance entries require unique, non-empty itemId values: '" + entry.itemId + "'.");
        }
        for (const auto mIdx : entry.meshIndices) {
            if (mIdx >= asset.meshes.size()) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' references out-of-range meshIndex.");
            }
        }
        for (const auto& ov : entry.materialOverrides) {
            if (ov.targetMaterialIndex >= asset.materials.size() ||
                ov.overrideMaterialIndex >= asset.materials.size()) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' has out-of-range materialOverride.");
            }
        }
        for (const auto& hfg : entry.hiddenFaceGroups) {
            if (hfg.targetMeshIndex >= asset.meshes.size()) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' hiddenFaceGroup references out-of-range meshIndex.");
                continue;
            }
            const auto& targetMesh = asset.meshes[hfg.targetMeshIndex];
            if (hfg.indexCount == 0 || hfg.firstIndex % 3u != 0u || hfg.indexCount % 3u != 0u ||
                static_cast<std::size_t>(hfg.firstIndex) + static_cast<std::size_t>(hfg.indexCount) > targetMesh.indices.size()) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' hiddenFaceGroup has an invalid triangle index range.");
            }
            const bool nativeTopologyMismatch = !hfg.targetTopologyId.empty() &&
                hfg.targetTopologyId != asset.nativeManifest.topologyStandard;
            const bool sourceTopologyMismatch = !hfg.targetSourceTopologyId.empty() &&
                (hfg.targetSourceTopologyId != targetMesh.sourceTopologyId ||
                 hfg.targetSourceTopologyVersion.empty() ||
                 hfg.targetSourceTopologyVersion != targetMesh.sourceTopologyVersion);
            if (nativeTopologyMismatch || sourceTopologyMismatch ||
                ((!hfg.targetTopologyId.empty() || !hfg.targetSourceTopologyId.empty()) &&
                 (hfg.targetVertexCount != targetMesh.vertexCount() || hfg.targetIndexCount != targetMesh.indices.size() ||
                  hfg.targetTopologyFingerprint == 0 || hfg.targetTopologyFingerprint != targetMesh.topologyFingerprint()))) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' hiddenFaceGroup topology identity mismatch.");
            }
        }
        for (const auto& fit : entry.clothingFits) {
            if (fit.clothingMeshIndex >= asset.meshes.size() ||
                fit.bodyMeshIndex >= asset.meshes.size() ||
                fit.clothingMeshIndex == fit.bodyMeshIndex) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' clothingFit has invalid mesh indices.");
                continue;
            }
            const auto& bodyMesh = asset.meshes[fit.bodyMeshIndex];
            const std::size_t clothVCount = asset.meshes[fit.clothingMeshIndex].vertexCount();
            const std::size_t bodyVCount = bodyMesh.vertexCount();
            const bool nativeTopologyMismatch = !fit.targetTopologyId.empty() &&
                fit.targetTopologyId != asset.nativeManifest.topologyStandard;
            const bool sourceTopologyMismatch = !fit.targetSourceTopologyId.empty() &&
                (fit.targetSourceTopologyId != bodyMesh.sourceTopologyId ||
                 fit.targetSourceTopologyVersion.empty() ||
                 fit.targetSourceTopologyVersion != bodyMesh.sourceTopologyVersion);
            if (nativeTopologyMismatch || sourceTopologyMismatch ||
                ((!fit.targetTopologyId.empty() || !fit.targetSourceTopologyId.empty()) &&
                 (fit.targetVertexCount != bodyMesh.vertexCount() || fit.targetIndexCount != bodyMesh.indices.size() ||
                  fit.targetTopologyFingerprint == 0 || fit.targetTopologyFingerprint != bodyMesh.topologyFingerprint()))) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' clothingFit topology identity mismatch.");
            }
            if (fit.hasMhcloScaleReferences) {
                std::uint8_t seenAxes = 0u;
                for (const auto& scale : fit.mhcloScaleReferences) {
                    if (scale.coordinateAxis > 2u ||
                        (seenAxes & static_cast<std::uint8_t>(1u << scale.coordinateAxis)) != 0u ||
                        scale.bodyVertexIndices[0] >= bodyVCount ||
                        scale.bodyVertexIndices[1] >= bodyVCount ||
                        scale.bodyVertexIndices[0] == scale.bodyVertexIndices[1] ||
                        !std::isfinite(scale.referenceDistance) || scale.referenceDistance <= 1.0e-8f) {
                        res.valid = false;
                        res.errors.push_back("Appearance entry '" + entry.itemId + "' clothingFit has invalid MHCLO axis scale references.");
                        break;
                    }
                    seenAxes |= static_cast<std::uint8_t>(1u << scale.coordinateAxis);
                }
                if (seenAxes != 0x07u) {
                    res.valid = false;
                    res.errors.push_back("Appearance entry '" + entry.itemId + "' clothingFit must define all three MHCLO axis scale references.");
                }
            }
            if (fit.vertexFits.size() != clothVCount) {
                res.valid = false;
                res.errors.push_back("Appearance entry '" + entry.itemId + "' clothingFit vertexFits count mismatch.");
                continue;
            }
            for (const auto& vf : fit.vertexFits) {
                float wSum = 0.0f;
                bool badVert = !isFiniteVec3(vf.normalOffset) ||
                    !std::isfinite(vf.normalOffsetDistance) || !isFiniteVec3(vf.surfaceFrameOffset) ||
                    !isFiniteVec3(vf.mhcloSourceOffset);
                for (int k = 0; k < 3; ++k) {
                    if (vf.bodyVertexIndices[k] >= bodyVCount || !std::isfinite(vf.weights[k])) {
                        badVert = true;
                        break;
                    }
                    wSum += vf.weights[k];
                }
                if (badVert || std::abs(wSum - 1.0f) > 1e-3f) {
                    res.valid = false;
                    res.errors.push_back("Appearance entry '" + entry.itemId + "' clothingFit has invalid vertex reference or unnormalized weights.");
                    break;
                }
            }
        }
    }

    return res;
}

} // namespace uvw::asset
