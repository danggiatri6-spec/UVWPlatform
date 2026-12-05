#include "uvw/avatar/HumanoidMapping.hpp"

#include <unordered_set>

namespace uvw::avatar {

HumanoidMapping::HumanoidMapping() {
    clear();
}

void HumanoidMapping::clear() noexcept {
    _boneToJoint.fill(kInvalidJointIndex);
}

bool HumanoidMapping::setMapping(HumanoidBone bone, JointIndex jointIndex) {
    const auto idx = static_cast<std::size_t>(bone);
    if (idx >= humanoidBoneCount()) {
        return false;
    }
    _boneToJoint[idx] = jointIndex;
    return true;
}

JointIndex HumanoidMapping::getJoint(HumanoidBone bone) const noexcept {
    const auto idx = static_cast<std::size_t>(bone);
    if (idx >= humanoidBoneCount()) {
        return kInvalidJointIndex;
    }
    return _boneToJoint[idx];
}

std::optional<HumanoidBone> HumanoidMapping::getHumanoidBone(JointIndex jointIndex) const noexcept {
    if (jointIndex == kInvalidJointIndex) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < humanoidBoneCount(); ++i) {
        if (_boneToJoint[i] == jointIndex) {
            return static_cast<HumanoidBone>(i);
        }
    }
    return std::nullopt;
}

bool HumanoidMapping::isMapped(HumanoidBone bone) const noexcept {
    return getJoint(bone) != kInvalidJointIndex;
}

std::vector<HumanoidBone> HumanoidMapping::missingRequiredBones() const {
    std::vector<HumanoidBone> missing;
    for (std::size_t i = 0; i < humanoidBoneCount(); ++i) {
        const auto bone = static_cast<HumanoidBone>(i);
        if (isRequiredHumanoidBone(bone) && _boneToJoint[i] == kInvalidJointIndex) {
            missing.push_back(bone);
        }
    }
    return missing;
}

bool HumanoidMapping::validate(const SkeletonDefinition& skeleton, std::vector<std::string>* errorsOut) const {
    bool ok = true;
    const auto count = static_cast<JointIndex>(skeleton.jointCount());
    std::unordered_set<JointIndex> usedJoints;

    for (std::size_t i = 0; i < humanoidBoneCount(); ++i) {
        const auto bone = static_cast<HumanoidBone>(i);
        const JointIndex j = _boneToJoint[i];

        if (j == kInvalidJointIndex) {
            if (isRequiredHumanoidBone(bone)) {
                ok = false;
                if (errorsOut) {
                    errorsOut->push_back(std::string("Missing required humanoid bone: ") + std::string(humanoidBoneName(bone)));
                }
            }
            continue;
        }

        if (j < 0 || j >= count) {
            ok = false;
            if (errorsOut) {
                errorsOut->push_back(std::string("Out-of-range joint index for humanoid bone: ") + std::string(humanoidBoneName(bone)));
            }
            continue;
        }

        if (!usedJoints.insert(j).second) {
            ok = false;
            if (errorsOut) {
                errorsOut->push_back(std::string("Duplicate joint assignment for humanoid bone: ") + std::string(humanoidBoneName(bone)));
            }
        }
    }

    return ok;
}

} // namespace uvw::avatar
