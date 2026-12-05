#include "uvw/avatar/CanonicalReferencePose.hpp"

#include <cmath>

namespace uvw::avatar {

CanonicalReferencePose CanonicalReferencePose::buildCanonicalTPose() {
    return buildScaledTPose(BodyProportionProfile{});
}

CanonicalReferencePose CanonicalReferencePose::buildScaledTPose(const BodyProportionProfile& profile) {
    CanonicalReferencePose pose;
    for (const auto& b : CanonicalBoneRegistry::allBones()) {
        Transform local;
        glm::vec3 pos = b.defaultLocalTranslation;

        if (b.id == CanonicalBones::LeftShoulder || b.id == CanonicalBones::RightShoulder ||
            b.id == CanonicalBones::LeftUpperArm || b.id == CanonicalBones::RightUpperArm) {
            pos.x *= profile.shoulderWidthScale;
            pos.y *= profile.heightScale;
        } else if (b.id == CanonicalBones::LeftLowerArm || b.id == CanonicalBones::RightLowerArm ||
                   b.id == CanonicalBones::LeftHand || b.id == CanonicalBones::RightHand ||
                   b.id == CanonicalBones::LeftUpperArmTwist || b.id == CanonicalBones::LeftLowerArmTwist ||
                   b.id == CanonicalBones::RightUpperArmTwist || b.id == CanonicalBones::RightLowerArmTwist) {
            pos.x *= profile.armLengthScale;
        } else if (b.id == CanonicalBones::LeftUpperLeg || b.id == CanonicalBones::RightUpperLeg) {
            pos.x *= profile.pelvisWidthScale;
            pos.y *= profile.legLengthScale;
        } else if (b.id == CanonicalBones::LeftLowerLeg || b.id == CanonicalBones::RightLowerLeg ||
                   b.id == CanonicalBones::LeftFoot || b.id == CanonicalBones::RightFoot ||
                   b.id == CanonicalBones::LeftUpperLegTwist || b.id == CanonicalBones::LeftLowerLegTwist ||
                   b.id == CanonicalBones::RightUpperLegTwist || b.id == CanonicalBones::RightLowerLegTwist) {
            pos.y *= profile.legLengthScale;
        } else if (b.tier == BoneTier::Core) {
            pos.y *= profile.heightScale;
        }

        local.translation = pos;
        pose._localTransforms.emplace(b.id, local);

        const glm::mat4 localMat = local.toMatrix();
        if (b.parentId == kInvalidBoneID || !pose._modelMatrices.contains(b.parentId)) {
            pose._modelMatrices.emplace(b.id, localMat);
        } else {
            pose._modelMatrices.emplace(b.id, pose._modelMatrices.at(b.parentId) * localMat);
        }

        const float len = glm::length(b.referenceDirection);
        pose._referenceDirections.emplace(b.id, len > 1e-6f ? (b.referenceDirection / len) : glm::vec3{0.0f, 1.0f, 0.0f});
    }
    return pose;
}

bool CanonicalReferencePose::buildFromSkeleton(const SkeletonDefinition& skeleton, const CanonicalRigBinding& binding) {
    _localTransforms.clear();
    _modelMatrices.clear();
    _referenceDirections.clear();

    if (skeleton.isEmpty()) {
        return false;
    }

    const std::size_t n = skeleton.jointCount();
    std::vector<glm::mat4> modelMats(n, glm::mat4(1.0f));
    for (std::size_t i = 0; i < n; ++i) {
        const JointDefinition& j = skeleton.joints()[i];
        const glm::mat4 localMat = j.localBindTransform.toMatrix();
        if (j.parentIndex == kInvalidJointIndex) {
            modelMats[i] = localMat;
        } else {
            if (j.parentIndex < 0 || static_cast<std::size_t>(j.parentIndex) >= i) {
                return false;
            }
            modelMats[i] = modelMats[static_cast<std::size_t>(j.parentIndex)] * localMat;
        }

        const BoneID bid = binding.findBone(static_cast<JointIndex>(i));
        if (bid != kInvalidBoneID) {
            _localTransforms.emplace(bid, j.localBindTransform);
            _modelMatrices.emplace(bid, modelMats[i]);
            if (const auto* def = CanonicalBoneRegistry::findById(bid)) {
                const float len = glm::length(def->referenceDirection);
                _referenceDirections.emplace(bid, len > 1e-6f ? (def->referenceDirection / len) : glm::vec3{0.0f, 1.0f, 0.0f});
            }
        }
    }
    return !_localTransforms.empty();
}

const Transform* CanonicalReferencePose::localTransform(BoneID id) const noexcept {
    auto it = _localTransforms.find(id);
    return (it == _localTransforms.end()) ? nullptr : &it->second;
}

const glm::mat4* CanonicalReferencePose::modelMatrix(BoneID id) const noexcept {
    auto it = _modelMatrices.find(id);
    return (it == _modelMatrices.end()) ? nullptr : &it->second;
}

const glm::vec3* CanonicalReferencePose::referenceDirection(BoneID id) const noexcept {
    auto it = _referenceDirections.find(id);
    return (it == _referenceDirections.end()) ? nullptr : &it->second;
}

ReferencePoseValidationResult ReferencePoseValidator::validate(
    const CanonicalReferencePose& refPose,
    const CanonicalRigBinding* binding,
    bool enforceSymmetry) {
    ReferencePoseValidationResult res;
    if (refPose.isEmpty()) {
        res.valid = false;
        res.errors.emplace_back("CanonicalReferencePose is empty.");
        return res;
    }

    const bool checkSymmetry = enforceSymmetry || (binding == nullptr);

    for (const auto& b : CanonicalBoneRegistry::allBones()) {
        const bool shouldHave = (binding == nullptr)
            ? (b.tier == BoneTier::Core && b.required)
            : binding->hasBone(b.id);

        if (!shouldHave) {
            continue;
        }
        const Transform* t = refPose.localTransform(b.id);
        const glm::vec3* dir = refPose.referenceDirection(b.id);
        if (!t || !dir) {
            res.valid = false;
            res.errors.push_back(std::string("Missing reference pose entry for bone: ") + std::string(b.name));
            continue;
        }
        if (!t->isFinite() || !t->hasValidScale() || !t->isValidRotation()) {
            res.valid = false;
            res.errors.push_back(std::string("Invalid transform in reference pose for bone: ") + std::string(b.name));
        }
        const float dirLen = glm::length(*dir);
        if (!std::isfinite(dirLen) || std::abs(dirLen - 1.0f) > 1e-3f) {
            res.valid = false;
            res.errors.push_back(std::string("Non-unit reference direction for bone: ") + std::string(b.name));
        }

        // Check left/right X-axis mirror symmetry only when validating canonical T-Pose
        if (checkSymmetry && b.symmetryPairId != kInvalidBoneID && b.id < b.symmetryPairId) {
            const glm::mat4* mL = refPose.modelMatrix(b.id);
            const glm::mat4* mR = refPose.modelMatrix(b.symmetryPairId);
            if (mL && mR) {
                const float xL = (*mL)[3].x;
                const float xR = (*mR)[3].x;
                if (xL <= 0.0f || xR >= 0.0f || std::abs(xL + xR) > 1e-3f) {
                    res.valid = false;
                    res.errors.push_back(std::string("Asymmetric L/R X position in reference pose for: ") + std::string(b.name));
                }
            }
        }
    }
    return res;
}

} // namespace uvw::avatar
