#include <uvw/overte/AvatarAssetToHFM.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <utility>

#include <QHash>
#include <QString>

#include <graphics/Material.h>

namespace uvw::overte {
namespace {

constexpr const char* kSyntheticRootName = "UVW_StaticRoot";

bool finite(const glm::vec2& v) {
    return std::isfinite(v.x) && std::isfinite(v.y);
}

bool finite(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool finite(const glm::vec4& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) &&
           std::isfinite(v.z) && std::isfinite(v.w);
}

glm::vec3 safeFaceNormal(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    const glm::vec3 n = glm::cross(b - a, c - a);
    const float length = glm::length(n);
    return (std::isfinite(length) && length > 1.0e-8f)
        ? (n / length)
        : glm::vec3(0.0f, 1.0f, 0.0f);
}

QString materialId(std::size_t index) {
    return QStringLiteral("uvw_material_%1").arg(static_cast<qulonglong>(index));
}

float linearToSrgb(float value) {
    value = std::max(value, 0.0f);
    return value <= 0.0031308f
        ? 12.92f * value
        : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
}

glm::vec3 toSrgb(const glm::vec3& linear) {
    return glm::vec3(
        linearToSrgb(linear.r),
        linearToSrgb(linear.g),
        linearToSrgb(linear.b));
}

void setError(ProcessedAvatarHfm& result, const std::string& message) {
    result.error = message;
}

bool appendMaterial(
    const uvw::asset::MaterialData& source,
    std::size_t index,
    HFMModel& target,
    ProcessedAvatarHfm& result) {

    if (!finite(source.baseColorFactor) || !finite(source.emissiveFactor) ||
        !std::isfinite(source.metallicFactor) || !std::isfinite(source.roughnessFactor)) {
        setError(result, "Material " + std::to_string(index) + " contains a non-finite PBR factor.");
        return false;
    }

    const QString id = materialId(index);
    const glm::vec3 albedo = toSrgb(glm::vec3(source.baseColorFactor));
    const glm::vec3 emissive = toSrgb(source.emissiveFactor);
    const float opacity = std::clamp(source.baseColorFactor.a, 0.0f, 1.0f);

    HFMMaterial material(
        albedo,
        glm::vec3(0.02f),
        emissive,
        23.0f,
        opacity);

    material.name = QString::fromStdString(
        source.name.empty() ? ("Material " + std::to_string(index)) : source.name);
    material.materialID = id;
    material.isPBSMaterial = true;
    material.metallic = std::clamp(source.metallicFactor, 0.0f, 1.0f);
    material.roughness = std::clamp(source.roughnessFactor, 0.0f, 1.0f);
    material.alphaCutoff = std::clamp(source.alphaCutoff, 0.0f, 1.0f);
    material._material = std::make_shared<graphics::Material>();
    material._material->setAlbedo(albedo);
    material._material->setMetallic(material.metallic);
    material._material->setRoughness(material.roughness);
    material._material->setEmissive(emissive);
    material._material->setOpacity(opacity);
    material._material->setOpacityCutoff(material.alphaCutoff);

    switch (source.alphaMode) {
        case uvw::asset::AlphaMode::Opaque:
            material.alphaMode = graphics::MaterialKey::OPACITY_MAP_OPAQUE;
            break;
        case uvw::asset::AlphaMode::Mask:
            material.alphaMode = graphics::MaterialKey::OPACITY_MAP_MASK;
            break;
        case uvw::asset::AlphaMode::Blend:
            material.alphaMode = graphics::MaterialKey::OPACITY_MAP_BLEND;
            break;
        default:
            material.alphaMode = graphics::MaterialKey::OPACITY_MAP_OPAQUE;
            break;
    }
    material._material->setOpacityMapMode(material.alphaMode);
    if (source.doubleSided) {
        material._material->setCullFaceMode(graphics::MaterialKey::CullFaceMode::CULL_NONE);
    }

    target.materials.insert(id, material);

    const auto hasTexture =
        !source.baseColorTexture.resourceId.empty() ||
        !source.metallicRoughnessTexture.resourceId.empty() ||
        !source.normalTexture.resourceId.empty() ||
        !source.occlusionTexture.resourceId.empty() ||
        !source.emissiveTexture.resourceId.empty();
    if (hasTexture) {
        result.warnings.push_back(
            "Material '" + material.name.toStdString() +
            "' has texture references; this static HFM adapter currently maps scalar PBR factors only.");
    }
    return true;
}

bool appendMesh(
    const uvw::asset::MeshData& source,
    std::size_t meshIndex,
    std::size_t materialCount,
    HFMModel& target,
    ProcessedAvatarHfm& result) {

    if (source.positions.empty()) {
        setError(result, "Mesh " + std::to_string(meshIndex) + " has no positions.");
        return false;
    }
    if (source.indices.empty() || (source.indices.size() % 3) != 0) {
        setError(result, "Mesh " + std::to_string(meshIndex) + " must contain triangle indices.");
        return false;
    }
    if (source.positions.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
        source.indices.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        setError(result, "Mesh " + std::to_string(meshIndex) + " exceeds Overte QVector index limits.");
        return false;
    }

    const auto vertexCount = source.positions.size();
    if ((!source.normals.empty() && source.normals.size() != vertexCount) ||
        (!source.tangents.empty() && source.tangents.size() != vertexCount) ||
        (!source.texCoords0.empty() && source.texCoords0.size() != vertexCount) ||
        (!source.texCoords1.empty() && source.texCoords1.size() != vertexCount) ||
        (!source.vertexColors.empty() && source.vertexColors.size() != vertexCount)) {
        setError(result, "Mesh " + std::to_string(meshIndex) + " has a vertex attribute count mismatch.");
        return false;
    }

    for (const auto& position : source.positions) {
        if (!finite(position)) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite position.");
            return false;
        }
    }
    for (const auto& normal : source.normals) {
        if (!finite(normal)) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite normal.");
            return false;
        }
    }
    for (const auto& tangent : source.tangents) {
        if (!finite(tangent)) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite tangent.");
            return false;
        }
    }
    for (const auto& uv : source.texCoords0) {
        if (!finite(uv)) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite UV0 coordinate.");
            return false;
        }
    }
    for (const auto& uv : source.texCoords1) {
        if (!finite(uv)) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite UV1 coordinate.");
            return false;
        }
    }
    for (const auto& color : source.vertexColors) {
        if (!finite(color)) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite vertex color.");
            return false;
        }
    }
    for (const auto& index : source.indices) {
        if (index >= vertexCount) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " contains an out-of-range index.");
            return false;
        }
    }

    std::vector<uvw::asset::SubmeshRange> ranges = source.submeshes;
    if (ranges.empty()) {
        ranges.push_back({0u, static_cast<std::uint32_t>(source.indices.size()), 0u});
        result.warnings.push_back(
            "Mesh '" + source.name + "' has no submesh ranges; one default material part was synthesized.");
    }

    std::vector<std::uint8_t> coveredIndices(source.indices.size(), 0);
    for (std::size_t rangeIndex = 0; rangeIndex < ranges.size(); ++rangeIndex) {
        const auto& range = ranges[rangeIndex];
        const std::size_t begin = range.indexOffset;
        const std::size_t count = range.indexCount;
        if (count == 0 || (count % 3) != 0 || begin + count > source.indices.size()) {
            setError(result, "Mesh " + std::to_string(meshIndex) +
                " has an invalid triangle submesh range at index " + std::to_string(rangeIndex) + ".");
            return false;
        }
        if (range.materialIndex >= materialCount) {
            setError(result, "Mesh " + std::to_string(meshIndex) +
                " submesh references an out-of-range material.");
            return false;
        }
        for (std::size_t index = begin; index < begin + count; ++index) {
            if (coveredIndices[index] != 0) {
                setError(result, "Mesh " + std::to_string(meshIndex) +
                    " has overlapping submesh index ranges.");
                return false;
            }
            coveredIndices[index] = 1;
        }
    }
    if (std::any_of(coveredIndices.begin(), coveredIndices.end(), [](std::uint8_t covered) { return covered == 0; })) {
        setError(result, "Mesh " + std::to_string(meshIndex) +
            " has indices not assigned to any submesh.");
        return false;
    }

    HFMMesh mesh;
    mesh.meshIndex = static_cast<unsigned int>(meshIndex);
    mesh.modelTransform = glm::mat4(1.0f);
    mesh.meshExtents.reset();

    HFMCluster rootCluster{};
    rootCluster.jointIndex = 0;
    rootCluster.inverseBindMatrix = glm::mat4(1.0f);
    rootCluster.inverseBindTransform = Transform(rootCluster.inverseBindMatrix);
    mesh.clusters.append(rootCluster);

    for (std::size_t rangeIndex = 0; rangeIndex < ranges.size(); ++rangeIndex) {
        const auto& range = ranges[rangeIndex];
        const std::size_t begin = range.indexOffset;
        const std::size_t count = range.indexCount;

        if (count == 0 || (count % 3) != 0 || begin + count > source.indices.size()) {
            setError(result, "Mesh " + std::to_string(meshIndex) +
                " has an invalid triangle submesh range at index " + std::to_string(rangeIndex) + ".");
            return false;
        }
        if (range.materialIndex >= materialCount) {
            setError(result, "Mesh " + std::to_string(meshIndex) +
                " submesh references an out-of-range material.");
            return false;
        }

        HFMMeshPart part;
        part.materialID = materialId(range.materialIndex);

        for (std::size_t offset = begin; offset < begin + count; offset += 3) {
            const std::uint32_t i0 = source.indices[offset + 0];
            const std::uint32_t i1 = source.indices[offset + 1];
            const std::uint32_t i2 = source.indices[offset + 2];
            const glm::vec3 faceNormal = safeFaceNormal(
                source.positions[i0], source.positions[i1], source.positions[i2]);

            const std::uint32_t triangle[3] = {i0, i1, i2};
            for (const std::uint32_t sourceIndex : triangle) {
                const int destinationIndex = mesh.vertices.size();
                const glm::vec3& position = source.positions[sourceIndex];
                mesh.vertices.append(position);

                glm::vec3 normal = faceNormal;
                if (!source.normals.empty() && finite(source.normals[sourceIndex])) {
                    const glm::vec3 candidate = source.normals[sourceIndex];
                    const float normalLength = glm::length(candidate);
                    if (std::isfinite(normalLength) && normalLength > 1.0e-8f) {
                        normal = candidate / normalLength;
                    }
                }
                mesh.normals.append(normal);

                mesh.texCoords.append(source.texCoords0.empty()
                    ? glm::vec2(0.0f, 1.0f)
                    : source.texCoords0[sourceIndex]);

                if (!source.texCoords1.empty()) {
                    mesh.texCoords1.append(source.texCoords1[sourceIndex]);
                }
                if (!source.tangents.empty()) {
                    const glm::vec4& tangent = source.tangents[sourceIndex];
                    if (!finite(tangent)) {
                        setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite tangent.");
                        return false;
                    }
                    mesh.tangents.append(glm::vec3(tangent));
                }
                if (!source.vertexColors.empty()) {
                    const glm::vec4& color = source.vertexColors[sourceIndex];
                    if (!finite(color)) {
                        setError(result, "Mesh " + std::to_string(meshIndex) + " contains a non-finite vertex color.");
                        return false;
                    }
                    mesh.colors.append(glm::vec3(color));
                }

                mesh.originalIndices.append(static_cast<int32_t>(sourceIndex));
                mesh.meshExtents.addPoint(position);
                target.meshExtents.addPoint(position);
                target.bindExtents.addPoint(position);
                part.triangleIndices.append(destinationIndex);
            }
        }

        mesh.parts.append(part);
    }

    target.meshIndicesToModelNames.insert(
        static_cast<int>(meshIndex),
        QString::fromStdString(source.name.empty() ? ("Mesh " + std::to_string(meshIndex)) : source.name));
    target.meshes.append(mesh);
    return true;
}

HFMModel::Pointer makeRawModel(
    const uvw::asset::AvatarAsset& asset,
    ProcessedAvatarHfm& result) {

    if (asset.meshes.empty()) {
        setError(result, "AvatarAsset contains no meshes.");
        return {};
    }
    if (asset.materials.empty()) {
        setError(result, "AvatarAsset contains no materials.");
        return {};
    }

    auto model = std::make_shared<HFMModel>();
    model->originalURL = QStringLiteral("uvw-memory://avatar");
    model->offset = glm::mat4(1.0f);
    model->neckPivot = glm::vec3(0.0f);
    // Match Overte's static OBJ path: the synthetic root is present for Model setup,
    // but the mesh is not advertised as a deform-skeleton skinned model.
    model->hasSkeletonJoints = false;
    model->meshExtents.reset();
    model->bindExtents.reset();

    HFMJoint root{};
    root.parentIndex = -1;
    root.distanceToParent = 0.0f;
    root.translation = glm::vec3(0.0f);
    root.preTransform = glm::mat4(1.0f);
    root.preRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    root.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    root.postRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    root.postTransform = glm::mat4(1.0f);
    root.transform = glm::mat4(1.0f);
    root.rotationMin = glm::vec3(0.0f);
    root.rotationMax = glm::vec3(0.0f);
    root.inverseDefaultRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    root.inverseBindRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    root.bindTransform = glm::mat4(1.0f);
    root.name = QString::fromLatin1(kSyntheticRootName);
    root.isSkeletonJoint = true;
    model->joints.append(root);
    model->jointIndices.insert(QString::fromLatin1(kSyntheticRootName), 1);

    for (std::size_t i = 0; i < asset.materials.size(); ++i) {
        if (!appendMaterial(asset.materials[i], i, *model, result)) {
            return {};
        }
    }

    for (std::size_t i = 0; i < asset.meshes.size(); ++i) {
        if (!appendMesh(asset.meshes[i], i, asset.materials.size(), *model, result)) {
            return {};
        }
    }

    if (!asset.skinning.empty()) {
        result.warnings.emplace_back(
            "AvatarAsset skinning data is retained in the source asset but not applied by this bind-pose adapter; all vertices use UVW_StaticRoot.");
    }
    if (!asset.deformSkeleton.isEmpty()) {
        result.warnings.emplace_back(
            "AvatarAsset deform skeleton is not mapped in this milestone; a synthetic root joint is used for static display.");
    }
    if (!asset.morphTargets.empty()) {
        result.warnings.emplace_back(
            "AvatarAsset morph targets are not converted in this milestone; the base mesh is displayed without morph deformation.");
    }
    if (!asset.appearance.entries.empty()) {
        result.warnings.emplace_back(
            "AvatarAsset appearance entries, clothing masks and fit bindings are not applied in this milestone.");
    }

    return model;
}

} // namespace

ProcessedAvatarHfm buildProcessedAvatarHfm(const uvw::asset::AvatarAsset& asset) {
    ProcessedAvatarHfm result;
    auto rawModel = makeRawModel(asset, result);
    if (!rawModel || !result.error.empty()) {
        return result;
    }

    try {
        baker::Baker baker(rawModel, hifi::VariantHash{}, hifi::URL());
        baker.run();

        result.model = baker.getHFMModel();
        result.materialMapping = baker.getMaterialMapping();

        if (!result.model || result.model->meshes.empty() || result.model->joints.empty()) {
            setError(result, "Overte Baker returned an empty HFM model.");
            result.model.reset();
            return result;
        }

        for (std::size_t i = 0; i < static_cast<std::size_t>(result.model->meshes.size()); ++i) {
            if (!result.model->meshes[static_cast<int>(i)]._mesh) {
                setError(result, "Overte Baker did not create a graphics::Mesh for mesh " + std::to_string(i) + ".");
                result.model.reset();
                return result;
            }
        }
    } catch (const std::exception& exception) {
        setError(result, std::string("Overte Baker failed: ") + exception.what());
    } catch (const QString& exception) {
        setError(result, "Overte Baker failed: " + exception.toStdString());
    }

    return result;
}

} // namespace uvw::overte
