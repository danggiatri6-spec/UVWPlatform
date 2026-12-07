#include "uvw/avatar/CanonicalBoneRegistry.hpp"

#include <algorithm>
#include <array>
#include <unordered_set>

namespace uvw::avatar {

const BoneDefinition* CanonicalBoneRegistry::findById(BoneID id) noexcept {
    for (const auto& b : kCanonicalBoneTable) {
        if (b.id == id) {
            return &b;
        }
    }
    return nullptr;
}

const BoneDefinition* CanonicalBoneRegistry::findByName(std::string_view name) noexcept {
    for (const auto& b : kCanonicalBoneTable) {
        if (b.name == name) {
            return &b;
        }
    }
    return nullptr;
}

std::size_t CanonicalBoneRegistry::requiredCoreCount() noexcept {
    std::size_t count = 0;
    for (const auto& b : kCanonicalBoneTable) {
        if (b.tier == BoneTier::Core && b.required) {
            ++count;
        }
    }
    return count;
}

void CanonicalRigBinding::clear() noexcept {
    _boneToJoint.clear();
    _jointToBone.clear();
    _customBones.clear();
}

bool CanonicalRigBinding::bind(BoneID boneId, JointIndex jointIndex) {
    if (boneId == kInvalidBoneID || jointIndex < 0) {
        return false;
    }
    if (CanonicalBoneRegistry::findById(boneId) == nullptr) {
        return false;
    }
    if (auto it = _jointToBone.find(jointIndex); it != _jointToBone.end() && it->second != boneId) {
        return false; // 1:N semantic collision
    }
    if (auto oldIt = _boneToJoint.find(boneId); oldIt != _boneToJoint.end()) {
        _jointToBone.erase(oldIt->second);
    }
    _boneToJoint[boneId] = jointIndex;
    _jointToBone[jointIndex] = boneId;
    return true;
}

bool CanonicalRigBinding::addCustomBone(CustomBoneEntry entry) {
    if (!CanonicalBoneRegistry::isValidCustomBoneId(entry.boneId) ||
        entry.name.empty() ||
        entry.jointIndex < 0 ||
        entry.parentBoneId == kInvalidBoneID) {
        return false;
    }
    if (_boneToJoint.contains(entry.boneId) || _jointToBone.contains(entry.jointIndex)) {
        return false;
    }
    _boneToJoint[entry.boneId] = entry.jointIndex;
    _jointToBone[entry.jointIndex] = entry.boneId;
    _customBones.push_back(std::move(entry));
    return true;
}

JointIndex CanonicalRigBinding::findJoint(BoneID boneId) const noexcept {
    auto it = _boneToJoint.find(boneId);
    return (it == _boneToJoint.end()) ? kInvalidJointIndex : it->second;
}

BoneID CanonicalRigBinding::findBone(JointIndex jointIndex) const noexcept {
    auto it = _jointToBone.find(jointIndex);
    return (it == _jointToBone.end()) ? kInvalidBoneID : it->second;
}

RigCapabilities CanonicalRigBinding::computeCapabilities() const noexcept {
    RigCapabilities caps;
    caps.hasCoreComplete = true;
    for (const auto& b : kCanonicalBoneTable) {
        if (b.tier == BoneTier::Core && b.required && !hasBone(b.id)) {
            caps.hasCoreComplete = false;
            break;
        }
    }
    caps.hasChest = hasBone(CanonicalBones::Chest);
    caps.hasUpperChest = hasBone(CanonicalBones::UpperChest);
    caps.hasNeck = hasBone(CanonicalBones::Neck);
    caps.hasShoulders = hasBone(CanonicalBones::LeftShoulder) && hasBone(CanonicalBones::RightShoulder);
    caps.hasToes = hasBone(CanonicalBones::LeftToes) && hasBone(CanonicalBones::RightToes);
    // A side advertises full finger capability only when all 15 standard
    // finger joints (five digits × three segments) are bound.
    constexpr std::array<BoneID, 15> leftFingerBones{
        CanonicalBones::LeftThumbProximal, CanonicalBones::LeftThumbIntermediate, CanonicalBones::LeftThumbDistal,
        CanonicalBones::LeftIndexProximal, CanonicalBones::LeftIndexIntermediate, CanonicalBones::LeftIndexDistal,
        CanonicalBones::LeftMiddleProximal, CanonicalBones::LeftMiddleIntermediate, CanonicalBones::LeftMiddleDistal,
        CanonicalBones::LeftRingProximal, CanonicalBones::LeftRingIntermediate, CanonicalBones::LeftRingDistal,
        CanonicalBones::LeftLittleProximal, CanonicalBones::LeftLittleIntermediate, CanonicalBones::LeftLittleDistal
    };
    constexpr std::array<BoneID, 15> rightFingerBones{
        CanonicalBones::RightThumbProximal, CanonicalBones::RightThumbIntermediate, CanonicalBones::RightThumbDistal,
        CanonicalBones::RightIndexProximal, CanonicalBones::RightIndexIntermediate, CanonicalBones::RightIndexDistal,
        CanonicalBones::RightMiddleProximal, CanonicalBones::RightMiddleIntermediate, CanonicalBones::RightMiddleDistal,
        CanonicalBones::RightRingProximal, CanonicalBones::RightRingIntermediate, CanonicalBones::RightRingDistal,
        CanonicalBones::RightLittleProximal, CanonicalBones::RightLittleIntermediate, CanonicalBones::RightLittleDistal
    };
    const auto hasCompleteFingerSet = [this](const auto& bones) noexcept {
        return std::all_of(bones.begin(), bones.end(), [this](BoneID id) { return hasBone(id); });
    };
    caps.hasLeftFingers = hasCompleteFingerSet(leftFingerBones);
    caps.hasRightFingers = hasCompleteFingerSet(rightFingerBones);
    caps.hasEyes = hasBone(CanonicalBones::LeftEye) && hasBone(CanonicalBones::RightEye);
    caps.hasJaw = hasBone(CanonicalBones::Jaw);
    caps.hasTwistBones = hasBone(CanonicalBones::LeftUpperArmTwist) &&
                         hasBone(CanonicalBones::LeftLowerArmTwist) &&
                         hasBone(CanonicalBones::RightUpperArmTwist) &&
                         hasBone(CanonicalBones::RightLowerArmTwist) &&
                         hasBone(CanonicalBones::LeftUpperLegTwist) &&
                         hasBone(CanonicalBones::LeftLowerLegTwist) &&
                         hasBone(CanonicalBones::RightUpperLegTwist) &&
                         hasBone(CanonicalBones::RightLowerLegTwist);
    caps.customBoneCount = static_cast<std::uint32_t>(_customBones.size());
    return caps;
}

bool CanonicalRigBinding::validate(const SkeletonDefinition& skeleton, std::vector<std::string>* errorsOut) const {
    bool ok = true;
    const auto n = static_cast<JointIndex>(skeleton.jointCount());

    for (const auto& b : kCanonicalBoneTable) {
        if (b.tier == BoneTier::Core && b.required && !hasBone(b.id)) {
            ok = false;
            if (errorsOut) {
                errorsOut->push_back(std::string("Missing required Core bone: ") + std::string(b.name));
            }
        }
    }

    for (const auto& [bid, jidx] : _boneToJoint) {
        if (jidx < 0 || jidx >= n) {
            ok = false;
            if (errorsOut) {
                errorsOut->push_back("Out-of-range JointIndex for BoneID " + std::to_string(bid));
            }
        }
    }

    for (const auto& cb : _customBones) {
        if (!hasBone(cb.parentBoneId)) {
            ok = false;
            if (errorsOut) {
                errorsOut->push_back("Custom bone '" + cb.name + "' references unmapped parentBoneId " + std::to_string(cb.parentBoneId));
            }
        }
    }
    return ok;
}

CanonicalRigBinding CanonicalRigBinding::fromLegacyMapping(const HumanoidMapping& legacy) {
    CanonicalRigBinding binding;
    for (std::size_t i = 0; i < humanoidBoneCount(); ++i) {
        const auto hb = static_cast<HumanoidBone>(i);
        const JointIndex jidx = legacy.getJoint(hb);
        if (jidx != kInvalidJointIndex) {
            if (const auto* def = CanonicalBoneRegistry::findByName(humanoidBoneName(hb))) {
                binding.bind(def->id, jidx);
            }
        }
    }
    return binding;
}

} // namespace uvw::avatar
