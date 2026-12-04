#include <uvw/overte/AvatarAssetToHFM.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <QHash>
#include <QString>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
#include <graphics/Material.h>

#include <uvw/avatar/SkeletonValidator.hpp>

namespace uvw::overte {
namespace {

constexpr const char* kSyntheticRootName = "UVW_StaticRoot";
constexpr std::size_t kInfluencesPerVertex = 4;

struct WeightedInfluence {
    uvw::avatar::JointIndex jointIndex = uvw::avatar::kInvalidJointIndex;
    float weight = 0.0f;
};

struct PreparedSkinning {
    bool enabled = false;
    uvw::avatar::JointIndex rootJointIndex = 0;
    std::vector<uvw::avatar::JointIndex> clusterJointIndices;
    std::vector<std::array<std::uint16_t, kInfluencesPerVertex>> vertexClusterIndices;
    std::vector<std::array<std::uint16_t, kInfluencesPerVertex>> vertexClusterWeights;
};

struct HfmSkeletonContext {
    bool enabled = false;
    uvw::avatar::JointIndex rootJointIndex = 0;
    std::vector<glm::mat4> inverseBindMatrices;
};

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
        !std::isfinite(source.metallicFactor) || !std::isfinite(source.roughnessFactor) ||
        !std::isfinite(source.alphaCutoff)) {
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
            "' has texture references; this adapter currently maps scalar PBR factors only.");
    }
    return true;
}

bool buildHfmSkeleton(
    const uvw::asset::AvatarAsset& asset,
    HFMModel& model,
    HfmSkeletonContext& context,
    ProcessedAvatarHfm& result) {

    const auto& skeleton = asset.deformSkeleton;
    if (skeleton.isEmpty()) {
        if (!asset.skinning.empty()) {
            setError(result, "AvatarAsset has SkinningData but no deformSkeleton.");
            return false;
        }

        model.hasSkeletonJoints = false;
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
        model.joints.append(root);
        model.jointIndices.insert(QString::fromLatin1(kSyntheticRootName), 1);
        model.bindExtents.addPoint(glm::vec3(0.0f));
        context.enabled = false;
        context.rootJointIndex = 0;
        context.inverseBindMatrices = { glm::mat4(1.0f) };
        return true;
    }

    const auto validation = uvw::avatar::SkeletonValidator::validate(skeleton);
    if (!validation.valid) {
        std::string message = "DeformSkeleton is invalid:";
        for (const auto& error : validation.errors) {
            message += " " + error;
        }
        setError(result, message);
        return false;
    }

    uvw::avatar::BindPose bindPose = asset.bindPose;
    if (!bindPose.isValid() || bindPose.jointCount() != skeleton.jointCount()) {
        if (!bindPose.buildFromSkeleton(skeleton)) {
            setError(result, "Unable to build a valid BindPose from DeformSkeleton.");
            return false;
        }
        result.warnings.emplace_back(
            "AvatarAsset BindPose was missing or stale; a local bind-pose copy was rebuilt from DeformSkeleton.");
    }

    if (skeleton.jointCount() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        setError(result, "DeformSkeleton exceeds Overte joint index limits.");
        return false;
    }

    uvw::avatar::JointIndex rootJointIndex = uvw::avatar::kInvalidJointIndex;
    for (std::size_t i = 0; i < skeleton.jointCount(); ++i) {
        if (skeleton.joints()[i].parentIndex == uvw::avatar::kInvalidJointIndex) {
            if (rootJointIndex != uvw::avatar::kInvalidJointIndex) {
                setError(result, "DeformSkeleton contains more than one root joint.");
                return false;
            }
            rootJointIndex = static_cast<uvw::avatar::JointIndex>(i);
        }
    }
    if (rootJointIndex == uvw::avatar::kInvalidJointIndex) {
        setError(result, "DeformSkeleton has no root joint.");
        return false;
    }

    model.hasSkeletonJoints = true;
    model.joints.clear();
    model.jointIndices.clear();
    model.shapeVertices.resize(skeleton.jointCount());
    context.enabled = true;
    context.rootJointIndex = rootJointIndex;
    context.inverseBindMatrices = bindPose.inverseBindMatrices();
    std::vector<glm::quat> globalBindRotations(skeleton.jointCount(), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));

    for (std::size_t i = 0; i < skeleton.jointCount(); ++i) {
        const auto& definition = skeleton.joints()[i];
        const auto& local = definition.localBindTransform;
        if (!local.isFinite() || !local.hasValidScale() || !local.isValidRotation()) {
            setError(result, "DeformSkeleton joint '" + definition.name + "' has an invalid local bind transform.");
            return false;
        }

        HFMJoint joint{};
        joint.parentIndex = definition.parentIndex;
        joint.translation = local.translation;
        joint.preTransform = glm::mat4(1.0f);
        joint.preRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        joint.rotation = glm::normalize(local.rotation);
        joint.postRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        joint.postTransform = glm::scale(glm::mat4(1.0f), local.scale);
        joint.transform = local.toMatrix();
        joint.rotationMin = glm::vec3(0.0f);
        joint.rotationMax = glm::vec3(0.0f);

        const auto parentIndex = definition.parentIndex;
        glm::quat globalRotation = joint.rotation;
        if (parentIndex != uvw::avatar::kInvalidJointIndex) {
            globalRotation = glm::normalize(
                globalBindRotations[static_cast<std::size_t>(parentIndex)] * joint.rotation);
            const glm::vec3 parentPosition = glm::vec3(
                bindPose.modelMatrix(parentIndex)[3]);
            const glm::vec3 jointPosition = glm::vec3(
                bindPose.modelMatrix(static_cast<uvw::avatar::JointIndex>(i))[3]);
            joint.distanceToParent = glm::length(jointPosition - parentPosition);
        } else {
            joint.distanceToParent = 0.0f;
        }
        globalBindRotations[i] = globalRotation;
        joint.inverseDefaultRotation = glm::inverse(globalRotation);
        joint.inverseBindRotation = joint.inverseDefaultRotation;
        joint.bindTransform = bindPose.modelMatrix(static_cast<uvw::avatar::JointIndex>(i));
        joint.name = QString::fromStdString(definition.name);
        joint.isSkeletonJoint = true;

        model.joints.append(joint);
        model.jointIndices.insert(joint.name, static_cast<int>(i + 1));
        model.bindExtents.addPoint(glm::vec3(joint.bindTransform[3]));
    }

    return true;
}

bool prepareSkinning(
    const uvw::asset::MeshData& mesh,
    std::size_t meshIndex,
    const uvw::asset::SkinningData* sourceSkinning,
    const HfmSkeletonContext& skeleton,
    PreparedSkinning& prepared,
    ProcessedAvatarHfm& result) {

    prepared.enabled = skeleton.enabled;
    prepared.rootJointIndex = skeleton.rootJointIndex;
    if (!skeleton.enabled) {
        if (sourceSkinning) {
            setError(result, "Mesh " + std::to_string(meshIndex) + " has SkinningData but no deform skeleton.");
            return false;
        }
        return true;
    }

    const std::size_t vertexCount = mesh.positions.size();
    std::vector<std::array<WeightedInfluence, kInfluencesPerVertex>> selected(vertexCount);
    std::unordered_set<uvw::avatar::JointIndex> usedNonRootJoints;

    if (sourceSkinning) {
        if (sourceSkinning->vertexInfluenceOffsets.size() != vertexCount + 1 ||
            sourceSkinning->vertexInfluenceOffsets.empty() ||
            sourceSkinning->vertexInfluenceOffsets.front() != 0 ||
            sourceSkinning->vertexInfluenceOffsets.back() != sourceSkinning->influences.size()) {
            setError(result, "SkinningData for mesh " + std::to_string(meshIndex) + " has malformed CSR offsets.");
            return false;
        }
    }

    bool truncatedInfluences = false;
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        if (!sourceSkinning) {
            selected[vertex][0] = { skeleton.rootJointIndex, 1.0f };
            continue;
        }

        const std::uint32_t begin = sourceSkinning->vertexInfluenceOffsets[vertex];
        const std::uint32_t end = sourceSkinning->vertexInfluenceOffsets[vertex + 1];
        if (begin > end || end > sourceSkinning->influences.size()) {
            setError(result, "SkinningData for mesh " + std::to_string(meshIndex) + " has non-monotonic or out-of-range CSR offsets.");
            return false;
        }

        std::unordered_map<uvw::avatar::JointIndex, float> aggregated;
        float originalWeightSum = 0.0f;
        for (std::uint32_t i = begin; i < end; ++i) {
            const auto& influence = sourceSkinning->influences[i];
            if (!std::isfinite(influence.weight) || influence.weight < 0.0f || influence.weight > 1.0f) {
                setError(result, "SkinningData for mesh " + std::to_string(meshIndex) + " contains an invalid weight.");
                return false;
            }
            if (influence.weight == 0.0f) {
                continue;
            }
            if (influence.jointIndex < 0 ||
                static_cast<std::size_t>(influence.jointIndex) >= skeleton.inverseBindMatrices.size()) {
                setError(result, "SkinningData for mesh " + std::to_string(meshIndex) + " references an invalid joint.");
                return false;
            }
            aggregated[influence.jointIndex] += influence.weight;
            originalWeightSum += influence.weight;
        }

        if (std::abs(originalWeightSum - 1.0f) > 1.0e-3f || aggregated.empty()) {
            setError(result, "SkinningData for mesh " + std::to_string(meshIndex) +
                " contains a vertex whose influence weights do not sum to 1.0.");
            return false;
        }

        std::vector<WeightedInfluence> influences;
        influences.reserve(aggregated.size());
        for (const auto& [jointIndex, weight] : aggregated) {
            influences.push_back({ jointIndex, weight });
        }
        std::sort(influences.begin(), influences.end(), [](const auto& a, const auto& b) {
            if (a.weight != b.weight) {
                return a.weight > b.weight;
            }
            return a.jointIndex < b.jointIndex;
        });

        if (influences.size() > kInfluencesPerVertex) {
            truncatedInfluences = true;
            influences.resize(kInfluencesPerVertex);
        }

        for (std::size_t i = 0; i < influences.size(); ++i) {
            selected[vertex][i] = influences[i];
            if (influences[i].jointIndex != skeleton.rootJointIndex) {
                usedNonRootJoints.insert(influences[i].jointIndex);
            }
        }
    }

    if (truncatedInfluences) {
        result.warnings.push_back(
            "Mesh '" + mesh.name + "' has vertices with more than four influences; the four strongest weights are retained and renormalized for Overte's four-influence vertex format.");
    }
    if (!sourceSkinning) {
        result.warnings.push_back(
            "Mesh '" + mesh.name + "' has no SkinningData; all vertices are bound to the deform skeleton root joint.");
    }

    prepared.clusterJointIndices.assign(usedNonRootJoints.begin(), usedNonRootJoints.end());
    std::sort(prepared.clusterJointIndices.begin(), prepared.clusterJointIndices.end());
    if (prepared.clusterJointIndices.size() > std::numeric_limits<std::uint16_t>::max()) {
        setError(result, "Mesh " + std::to_string(meshIndex) + " uses too many distinct skinning joints for Overte's cluster index format.");
        return false;
    }

    const std::uint16_t rootClusterIndex = static_cast<std::uint16_t>(prepared.clusterJointIndices.size());
    prepared.clusterJointIndices.push_back(skeleton.rootJointIndex);

    std::unordered_map<uvw::avatar::JointIndex, std::uint16_t> clusterIndexByJoint;
    for (std::size_t i = 0; i < prepared.clusterJointIndices.size(); ++i) {
        clusterIndexByJoint.emplace(prepared.clusterJointIndices[i], static_cast<std::uint16_t>(i));
    }

    prepared.vertexClusterIndices.resize(vertexCount);
    prepared.vertexClusterWeights.resize(vertexCount);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        auto& clusterIndices = prepared.vertexClusterIndices[vertex];
        auto& clusterWeights = prepared.vertexClusterWeights[vertex];
        clusterIndices.fill(rootClusterIndex);
        clusterWeights.fill(0);

        float totalWeight = 0.0f;
        std::size_t influenceCount = 0;
        for (const auto& influence : selected[vertex]) {
            if (influence.jointIndex == uvw::avatar::kInvalidJointIndex || influence.weight <= 0.0f) {
                continue;
            }
            totalWeight += influence.weight;
            ++influenceCount;
        }
        if (influenceCount == 0 || !std::isfinite(totalWeight) || totalWeight <= 0.0f) {
            setError(result, "SkinningData for mesh " + std::to_string(meshIndex) + " produced an empty influence set.");
            return false;
        }

        std::uint32_t quantizedSum = 0;
        for (std::size_t slot = 0; slot < influenceCount; ++slot) {
            const auto& influence = selected[vertex][slot];
            const auto found = clusterIndexByJoint.find(influence.jointIndex);
            if (found == clusterIndexByJoint.end()) {
                setError(result, "Internal skinning remap is missing a referenced joint.");
                return false;
            }
            clusterIndices[slot] = found->second;
            const auto quantized = static_cast<std::uint32_t>(
                std::lround((influence.weight / totalWeight) * static_cast<float>(UINT16_MAX)));
            clusterWeights[slot] = static_cast<std::uint16_t>(std::min<std::uint32_t>(quantized, UINT16_MAX));
            quantizedSum += clusterWeights[slot];
        }

        const std::int32_t correction = static_cast<std::int32_t>(UINT16_MAX) -
            static_cast<std::int32_t>(quantizedSum);
        const std::int32_t correctedFirst = static_cast<std::int32_t>(clusterWeights[0]) + correction;
        clusterWeights[0] = static_cast<std::uint16_t>(
            std::clamp<std::int32_t>(correctedFirst, 0, UINT16_MAX));
    }

    return true;
}

bool appendMesh(
    const uvw::asset::MeshData& source,
    std::size_t meshIndex,
    std::size_t materialCount,
    const HfmSkeletonContext& skeleton,
    const PreparedSkinning& skinning,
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

    if (skinning.enabled) {
        for (const auto jointIndex : skinning.clusterJointIndices) {
            if (jointIndex < 0 ||
                static_cast<std::size_t>(jointIndex) >= skeleton.inverseBindMatrices.size()) {
                setError(result, "Mesh " + std::to_string(meshIndex) + " cluster references an invalid skeleton joint.");
                return false;
            }
            HFMCluster cluster{};
            cluster.jointIndex = jointIndex;
            cluster.inverseBindMatrix = skeleton.inverseBindMatrices[static_cast<std::size_t>(jointIndex)];
            cluster.inverseBindTransform = Transform(cluster.inverseBindMatrix);
            mesh.clusters.append(cluster);
        }
    } else {
        HFMCluster rootCluster{};
        rootCluster.jointIndex = 0;
        rootCluster.inverseBindMatrix = glm::mat4(1.0f);
        rootCluster.inverseBindTransform = Transform(rootCluster.inverseBindMatrix);
        mesh.clusters.append(rootCluster);
    }

    for (std::size_t rangeIndex = 0; rangeIndex < ranges.size(); ++rangeIndex) {
        const auto& range = ranges[rangeIndex];
        const std::size_t begin = range.indexOffset;
        const std::size_t count = range.indexCount;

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
                if (!source.normals.empty()) {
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
                    mesh.tangents.append(glm::vec3(tangent));
                }
                if (!source.vertexColors.empty()) {
                    const glm::vec4& color = source.vertexColors[sourceIndex];
                    mesh.colors.append(toSrgb(glm::vec3(color)));
                }

                if (skinning.enabled) {
                    for (std::size_t slot = 0; slot < kInfluencesPerVertex; ++slot) {
                        mesh.clusterIndices.append(skinning.vertexClusterIndices[sourceIndex][slot]);
                        mesh.clusterWeights.append(skinning.vertexClusterWeights[sourceIndex][slot]);
                    }
                }

                mesh.originalIndices.append(static_cast<int32_t>(sourceIndex));
                mesh.meshExtents.addPoint(position);
                target.meshExtents.addPoint(position);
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

bool appendMorphTargets(
    const uvw::asset::AvatarAsset& asset,
    HFMModel& model,
    ProcessedAvatarHfm& result) {

    if (asset.morphTargets.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        setError(result, "AvatarAsset morph target count exceeds Overte channel index limits.");
        return false;
    }

    std::unordered_set<std::string> morphIds;
    std::vector<bool> meshHasMorph(asset.meshes.size(), false);
    model.blendshapeChannelNames.clear();
    for (const auto& morph : asset.morphTargets) {
        if (morph.morphId.empty() || !morphIds.insert(morph.morphId).second) {
            setError(result, "AvatarAsset contains an empty or duplicate morphId.");
            return false;
        }
        if (morph.meshIndex >= asset.meshes.size()) {
            setError(result, "MorphTarget '" + morph.morphId + "' references an invalid mesh.");
            return false;
        }
        meshHasMorph[morph.meshIndex] = true;
        model.blendshapeChannelNames.push_back(QString::fromStdString(morph.morphId));
    }

    for (std::size_t meshIndex = 0; meshIndex < meshHasMorph.size(); ++meshIndex) {
        if (meshHasMorph[meshIndex]) {
            model.meshes[static_cast<int>(meshIndex)].blendshapes.resize(
                static_cast<int>(asset.morphTargets.size()));
        }
    }

    for (std::size_t channel = 0; channel < asset.morphTargets.size(); ++channel) {
        const auto& morph = asset.morphTargets[channel];
        if (morph.meshIndex >= asset.meshes.size() ||
            morph.meshIndex >= static_cast<std::uint32_t>(model.meshes.size())) {
            setError(result, "MorphTarget '" + morph.morphId + "' references an invalid mesh.");
            return false;
        }

        const auto& sourceMesh = asset.meshes[morph.meshIndex];
        auto& targetMesh = model.meshes[static_cast<int>(morph.meshIndex)];
        const std::size_t sourceVertexCount = sourceMesh.positions.size();
        if (!morph.hasValidWeightRange() ||
            morph.positionDeltas.size() != sourceVertexCount ||
            (!morph.normalDeltas.empty() && morph.normalDeltas.size() != sourceVertexCount) ||
            (!morph.tangentDeltas.empty() && morph.tangentDeltas.size() != sourceVertexCount) ||
            targetMesh.originalIndices.size() != targetMesh.vertices.size()) {
            setError(result, "MorphTarget '" + morph.morphId + "' has incompatible delta or expanded-vertex counts.");
            return false;
        }
        for (const auto& delta : morph.positionDeltas) {
            if (!finite(delta)) {
                setError(result, "MorphTarget '" + morph.morphId + "' contains a non-finite position delta.");
                return false;
            }
        }
        for (const auto& delta : morph.normalDeltas) {
            if (!finite(delta)) {
                setError(result, "MorphTarget '" + morph.morphId + "' contains a non-finite normal delta.");
                return false;
            }
        }
        for (const auto& delta : morph.tangentDeltas) {
            if (!finite(delta)) {
                setError(result, "MorphTarget '" + morph.morphId + "' contains a non-finite tangent delta.");
                return false;
            }
        }

        HFMBlendshape& target = targetMesh.blendshapes[static_cast<int>(channel)];
        for (int expandedIndex = 0; expandedIndex < targetMesh.originalIndices.size(); ++expandedIndex) {
            const int sourceIndex = targetMesh.originalIndices[expandedIndex];
            if (sourceIndex < 0 || static_cast<std::size_t>(sourceIndex) >= sourceVertexCount) {
                setError(result, "MorphTarget '" + morph.morphId + "' encountered an invalid expanded source vertex.");
                return false;
            }

            const auto sourceVertex = static_cast<std::size_t>(sourceIndex);
            const glm::vec3 positionDelta = morph.positionDeltas[sourceVertex];
            const glm::vec3 normalDelta = morph.normalDeltas.empty()
                ? glm::vec3(0.0f)
                : morph.normalDeltas[sourceVertex];
            const glm::vec3 tangentDelta = morph.tangentDeltas.empty()
                ? glm::vec3(0.0f)
                : morph.tangentDeltas[sourceVertex];

            if (!finite(positionDelta) || !finite(normalDelta) || !finite(tangentDelta)) {
                setError(result, "MorphTarget '" + morph.morphId + "' contains a non-finite vertex delta.");
                return false;
            }

            const bool hasDelta =
                glm::dot(positionDelta, positionDelta) > 0.0f ||
                glm::dot(normalDelta, normalDelta) > 0.0f ||
                glm::dot(tangentDelta, tangentDelta) > 0.0f;
            if (!hasDelta) {
                continue;
            }

            target.indices.append(expandedIndex);
            target.vertices.append(positionDelta);
            // Overte's Blender indexes normals for every sparse vertex entry.
            target.normals.append(normalDelta);
            if (!morph.tangentDeltas.empty()) {
                target.tangents.append(tangentDelta);
            }
        }
    }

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
    model->meshExtents.reset();
    model->bindExtents.reset();

    HfmSkeletonContext skeletonContext;
    if (!buildHfmSkeleton(asset, *model, skeletonContext, result)) {
        return {};
    }

    std::vector<const uvw::asset::SkinningData*> skinningByMesh(asset.meshes.size(), nullptr);
    for (const auto& skinning : asset.skinning) {
        if (skinning.meshIndex >= asset.meshes.size()) {
            setError(result, "SkinningData references an out-of-range meshIndex.");
            return {};
        }
        if (skinningByMesh[skinning.meshIndex] != nullptr) {
            setError(result, "AvatarAsset contains more than one SkinningData record for the same mesh.");
            return {};
        }
        skinningByMesh[skinning.meshIndex] = &skinning;
    }

    for (std::size_t i = 0; i < asset.materials.size(); ++i) {
        if (!appendMaterial(asset.materials[i], i, *model, result)) {
            return {};
        }
    }

    for (std::size_t i = 0; i < asset.meshes.size(); ++i) {
        PreparedSkinning prepared;
        if (!prepareSkinning(
                asset.meshes[i],
                i,
                skinningByMesh[i],
                skeletonContext,
                prepared,
                result)) {
            return {};
        }
        if (!appendMesh(
                asset.meshes[i],
                i,
                asset.materials.size(),
                skeletonContext,
                prepared,
                *model,
                result)) {
            return {};
        }
    }

    if (!appendMorphTargets(asset, *model, result)) {
        return {};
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

        if (!asset.deformSkeleton.isEmpty()) {
            const auto& sourceJoints = asset.deformSkeleton.joints();
            if (static_cast<std::size_t>(result.model->joints.size()) != sourceJoints.size()) {
                setError(result, "Overte Baker changed the deform skeleton joint count; RuntimePoseState mapping would be unsafe.");
                result.model.reset();
                return result;
            }
            for (std::size_t i = 0; i < sourceJoints.size(); ++i) {
                const auto& bakedJoint = result.model->joints[static_cast<int>(i)];
                const auto& sourceJoint = sourceJoints[i];
                if (bakedJoint.name != QString::fromStdString(sourceJoint.name) ||
                    bakedJoint.parentIndex != sourceJoint.parentIndex) {
                    setError(result, "Overte Baker changed deform skeleton joint order/topology at index " +
                        std::to_string(i) + "; explicit joint remapping is required before pose updates.");
                    result.model.reset();
                    return result;
                }
            }
        }

        if (static_cast<std::size_t>(result.model->blendshapeChannelNames.size()) != asset.morphTargets.size()) {
            setError(result, "Overte Baker changed the Morph channel count.");
            result.model.reset();
            return result;
        }
        std::vector<bool> meshHasMorph(asset.meshes.size(), false);
        for (std::size_t channel = 0; channel < asset.morphTargets.size(); ++channel) {
            const auto& morph = asset.morphTargets[channel];
            if (result.model->blendshapeChannelNames[static_cast<int>(channel)] !=
                QString::fromStdString(morph.morphId)) {
                setError(result, "Overte Baker changed Morph channel order at index " + std::to_string(channel) + ".");
                result.model.reset();
                return result;
            }
            meshHasMorph[morph.meshIndex] = true;
        }

        for (std::size_t i = 0; i < static_cast<std::size_t>(result.model->meshes.size()); ++i) {
            const auto& bakedMesh = result.model->meshes[static_cast<int>(i)];
            if (!bakedMesh._mesh) {
                setError(result, "Overte Baker did not create a graphics::Mesh for mesh " + std::to_string(i) + ".");
                result.model.reset();
                return result;
            }
            const std::size_t expectedChannelCount = meshHasMorph[i] ? asset.morphTargets.size() : 0;
            if (static_cast<std::size_t>(bakedMesh.blendshapes.size()) != expectedChannelCount) {
                setError(result, "Overte Baker changed the per-mesh blendshape channel layout for mesh " + std::to_string(i) + ".");
                result.model.reset();
                return result;
            }
            for (const auto& blendshape : bakedMesh.blendshapes) {
                if (blendshape.indices.size() != blendshape.vertices.size() ||
                    blendshape.indices.size() != blendshape.normals.size() ||
                    (!blendshape.tangents.isEmpty() &&
                     blendshape.tangents.size() != blendshape.indices.size())) {
                    setError(result, "Overte Baker returned inconsistent sparse blendshape arrays for mesh " + std::to_string(i) + ".");
                    result.model.reset();
                    return result;
                }
                for (const int vertexIndex : blendshape.indices) {
                    if (vertexIndex < 0 || vertexIndex >= bakedMesh.vertices.size()) {
                        setError(result, "Overte Baker returned an out-of-range blendshape vertex index.");
                        result.model.reset();
                        return result;
                    }
                }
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
