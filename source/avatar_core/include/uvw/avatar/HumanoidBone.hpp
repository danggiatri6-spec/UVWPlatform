#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace uvw::avatar {

/// Canonical UVW Humanoid Rig bone identifiers.
enum class HumanoidBone : std::uint16_t {
    Hips = 0,
    Spine,
    Chest,
    UpperChest,
    Neck,
    Head,
    LeftEye,
    RightEye,
    Jaw,

    LeftShoulder,
    LeftUpperArm,
    LeftLowerArm,
    LeftHand,

    RightShoulder,
    RightUpperArm,
    RightLowerArm,
    RightHand,

    LeftUpperLeg,
    LeftLowerLeg,
    LeftFoot,
    LeftToes,

    RightUpperLeg,
    RightLowerLeg,
    RightFoot,
    RightToes,

    Count
};

[[nodiscard]] constexpr std::size_t humanoidBoneCount() noexcept {
    return static_cast<std::size_t>(HumanoidBone::Count);
}

[[nodiscard]] constexpr bool isRequiredHumanoidBone(HumanoidBone bone) noexcept {
    switch (bone) {
        case HumanoidBone::Hips:
        case HumanoidBone::Spine:
        case HumanoidBone::Head:
        case HumanoidBone::LeftUpperArm:
        case HumanoidBone::LeftLowerArm:
        case HumanoidBone::LeftHand:
        case HumanoidBone::RightUpperArm:
        case HumanoidBone::RightLowerArm:
        case HumanoidBone::RightHand:
        case HumanoidBone::LeftUpperLeg:
        case HumanoidBone::LeftLowerLeg:
        case HumanoidBone::LeftFoot:
        case HumanoidBone::RightUpperLeg:
        case HumanoidBone::RightLowerLeg:
        case HumanoidBone::RightFoot:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] constexpr std::string_view humanoidBoneName(HumanoidBone bone) noexcept {
    switch (bone) {
        case HumanoidBone::Hips: return "Hips";
        case HumanoidBone::Spine: return "Spine";
        case HumanoidBone::Chest: return "Chest";
        case HumanoidBone::UpperChest: return "UpperChest";
        case HumanoidBone::Neck: return "Neck";
        case HumanoidBone::Head: return "Head";
        case HumanoidBone::LeftEye: return "LeftEye";
        case HumanoidBone::RightEye: return "RightEye";
        case HumanoidBone::Jaw: return "Jaw";
        case HumanoidBone::LeftShoulder: return "LeftShoulder";
        case HumanoidBone::LeftUpperArm: return "LeftUpperArm";
        case HumanoidBone::LeftLowerArm: return "LeftLowerArm";
        case HumanoidBone::LeftHand: return "LeftHand";
        case HumanoidBone::RightShoulder: return "RightShoulder";
        case HumanoidBone::RightUpperArm: return "RightUpperArm";
        case HumanoidBone::RightLowerArm: return "RightLowerArm";
        case HumanoidBone::RightHand: return "RightHand";
        case HumanoidBone::LeftUpperLeg: return "LeftUpperLeg";
        case HumanoidBone::LeftLowerLeg: return "LeftLowerLeg";
        case HumanoidBone::LeftFoot: return "LeftFoot";
        case HumanoidBone::LeftToes: return "LeftToes";
        case HumanoidBone::RightUpperLeg: return "RightUpperLeg";
        case HumanoidBone::RightLowerLeg: return "RightLowerLeg";
        case HumanoidBone::RightFoot: return "RightFoot";
        case HumanoidBone::RightToes: return "RightToes";
        case HumanoidBone::Count: return "Invalid";
    }
    return "Invalid";
}

} // namespace uvw::avatar
