#pragma once
// AUTO-GENERATED from source/avatar_core/schema/canonical_bones.json — DO NOT EDIT BY HAND.

#include <array>
#include <cstdint>
#include <string_view>
#include <glm/glm.hpp>

namespace uvw::avatar {

using BoneID = std::uint32_t;
inline constexpr BoneID kInvalidBoneID = 0;
inline constexpr BoneID kCustomBoneIDMin = 4096;
inline constexpr std::string_view kCanonicalRigVersion = "1.0.0";
inline constexpr std::string_view kCanonicalGeneratorVersion = "1.0.0";

enum class BoneTier : std::uint8_t {
    Core = 1,
    Extended = 2,
    Custom = 3,
};

struct BoneDefinition {
    BoneID id = kInvalidBoneID;
    std::string_view name;
    BoneTier tier = BoneTier::Core;
    bool required = false;
    BoneID parentId = kInvalidBoneID;
    BoneID symmetryPairId = kInvalidBoneID;
    glm::vec3 referenceDirection{0.0f, 1.0f, 0.0f};
    glm::vec3 defaultLocalTranslation{0.0f, 0.0f, 0.0f};
};

namespace CanonicalBones {
    inline constexpr BoneID Hips = 1u;
    inline constexpr BoneID Spine = 2u;
    inline constexpr BoneID Chest = 3u;
    inline constexpr BoneID UpperChest = 4u;
    inline constexpr BoneID Neck = 5u;
    inline constexpr BoneID Head = 6u;
    inline constexpr BoneID LeftShoulder = 9u;
    inline constexpr BoneID LeftUpperArm = 10u;
    inline constexpr BoneID LeftLowerArm = 11u;
    inline constexpr BoneID LeftHand = 12u;
    inline constexpr BoneID RightShoulder = 13u;
    inline constexpr BoneID RightUpperArm = 14u;
    inline constexpr BoneID RightLowerArm = 15u;
    inline constexpr BoneID RightHand = 16u;
    inline constexpr BoneID LeftUpperLeg = 18u;
    inline constexpr BoneID LeftLowerLeg = 19u;
    inline constexpr BoneID LeftFoot = 20u;
    inline constexpr BoneID LeftToes = 21u;
    inline constexpr BoneID RightUpperLeg = 22u;
    inline constexpr BoneID RightLowerLeg = 23u;
    inline constexpr BoneID RightFoot = 24u;
    inline constexpr BoneID RightToes = 25u;
    inline constexpr BoneID LeftThumbProximal = 256u;
    inline constexpr BoneID LeftThumbIntermediate = 257u;
    inline constexpr BoneID LeftThumbDistal = 258u;
    inline constexpr BoneID LeftIndexProximal = 259u;
    inline constexpr BoneID LeftIndexIntermediate = 260u;
    inline constexpr BoneID LeftIndexDistal = 261u;
    inline constexpr BoneID LeftMiddleProximal = 262u;
    inline constexpr BoneID LeftMiddleIntermediate = 263u;
    inline constexpr BoneID LeftMiddleDistal = 264u;
    inline constexpr BoneID LeftRingProximal = 265u;
    inline constexpr BoneID LeftRingIntermediate = 266u;
    inline constexpr BoneID LeftRingDistal = 267u;
    inline constexpr BoneID LeftLittleProximal = 268u;
    inline constexpr BoneID LeftLittleIntermediate = 269u;
    inline constexpr BoneID LeftLittleDistal = 270u;
    inline constexpr BoneID RightThumbProximal = 271u;
    inline constexpr BoneID RightThumbIntermediate = 272u;
    inline constexpr BoneID RightThumbDistal = 273u;
    inline constexpr BoneID RightIndexProximal = 274u;
    inline constexpr BoneID RightIndexIntermediate = 275u;
    inline constexpr BoneID RightIndexDistal = 276u;
    inline constexpr BoneID RightMiddleProximal = 277u;
    inline constexpr BoneID RightMiddleIntermediate = 278u;
    inline constexpr BoneID RightMiddleDistal = 279u;
    inline constexpr BoneID RightRingProximal = 280u;
    inline constexpr BoneID RightRingIntermediate = 281u;
    inline constexpr BoneID RightRingDistal = 282u;
    inline constexpr BoneID RightLittleProximal = 283u;
    inline constexpr BoneID RightLittleIntermediate = 284u;
    inline constexpr BoneID RightLittleDistal = 285u;
    inline constexpr BoneID LeftEye = 512u;
    inline constexpr BoneID RightEye = 513u;
    inline constexpr BoneID Jaw = 514u;
    inline constexpr BoneID Tongue = 515u;
    inline constexpr BoneID LeftUpperArmTwist = 576u;
    inline constexpr BoneID LeftLowerArmTwist = 577u;
    inline constexpr BoneID RightUpperArmTwist = 578u;
    inline constexpr BoneID RightLowerArmTwist = 579u;
    inline constexpr BoneID LeftUpperLegTwist = 580u;
    inline constexpr BoneID LeftLowerLegTwist = 581u;
    inline constexpr BoneID RightUpperLegTwist = 582u;
    inline constexpr BoneID RightLowerLegTwist = 583u;
} // namespace CanonicalBones

inline constexpr std::array<BoneDefinition, 64> kCanonicalBoneTable{{
    BoneDefinition{1u, "Hips", BoneTier::Core, true, 0u, 0u, glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 1.0f, 0.0f}},
    BoneDefinition{2u, "Spine", BoneTier::Core, true, 1u, 0u, glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 0.15f, 0.0f}},
    BoneDefinition{3u, "Chest", BoneTier::Core, false, 2u, 0u, glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 0.15f, 0.0f}},
    BoneDefinition{4u, "UpperChest", BoneTier::Core, false, 3u, 0u, glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 0.12f, 0.0f}},
    BoneDefinition{5u, "Neck", BoneTier::Core, false, 4u, 0u, glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 0.1f, 0.0f}},
    BoneDefinition{6u, "Head", BoneTier::Core, true, 5u, 0u, glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 0.1f, 0.0f}},
    BoneDefinition{9u, "LeftShoulder", BoneTier::Core, false, 4u, 13u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.06f, 0.08f, 0.0f}},
    BoneDefinition{10u, "LeftUpperArm", BoneTier::Core, true, 9u, 14u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.12f, 0.0f, 0.0f}},
    BoneDefinition{11u, "LeftLowerArm", BoneTier::Core, true, 10u, 15u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.28f, 0.0f, 0.0f}},
    BoneDefinition{12u, "LeftHand", BoneTier::Core, true, 11u, 16u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.25f, 0.0f, 0.0f}},
    BoneDefinition{13u, "RightShoulder", BoneTier::Core, false, 4u, 9u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.06f, 0.08f, 0.0f}},
    BoneDefinition{14u, "RightUpperArm", BoneTier::Core, true, 13u, 10u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.12f, 0.0f, 0.0f}},
    BoneDefinition{15u, "RightLowerArm", BoneTier::Core, true, 14u, 11u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.28f, 0.0f, 0.0f}},
    BoneDefinition{16u, "RightHand", BoneTier::Core, true, 15u, 12u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.25f, 0.0f, 0.0f}},
    BoneDefinition{18u, "LeftUpperLeg", BoneTier::Core, true, 1u, 22u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.1f, -0.05f, 0.0f}},
    BoneDefinition{19u, "LeftLowerLeg", BoneTier::Core, true, 18u, 23u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.0f, -0.45f, 0.0f}},
    BoneDefinition{20u, "LeftFoot", BoneTier::Core, true, 19u, 24u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f, -0.45f, 0.0f}},
    BoneDefinition{21u, "LeftToes", BoneTier::Core, false, 20u, 25u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f, -0.05f, 0.12f}},
    BoneDefinition{22u, "RightUpperLeg", BoneTier::Core, true, 1u, 18u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{-0.1f, -0.05f, 0.0f}},
    BoneDefinition{23u, "RightLowerLeg", BoneTier::Core, true, 22u, 19u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.0f, -0.45f, 0.0f}},
    BoneDefinition{24u, "RightFoot", BoneTier::Core, true, 23u, 20u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f, -0.45f, 0.0f}},
    BoneDefinition{25u, "RightToes", BoneTier::Core, false, 24u, 21u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f, -0.05f, 0.12f}},
    BoneDefinition{256u, "LeftThumbProximal", BoneTier::Extended, false, 12u, 271u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.03f, 0.0f, 0.02f}},
    BoneDefinition{257u, "LeftThumbIntermediate", BoneTier::Extended, false, 256u, 272u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.03f, 0.0f, 0.0f}},
    BoneDefinition{258u, "LeftThumbDistal", BoneTier::Extended, false, 257u, 273u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.02f, 0.0f, 0.0f}},
    BoneDefinition{259u, "LeftIndexProximal", BoneTier::Extended, false, 12u, 274u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.08f, 0.0f, 0.02f}},
    BoneDefinition{260u, "LeftIndexIntermediate", BoneTier::Extended, false, 259u, 275u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.03f, 0.0f, 0.0f}},
    BoneDefinition{261u, "LeftIndexDistal", BoneTier::Extended, false, 260u, 276u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.02f, 0.0f, 0.0f}},
    BoneDefinition{262u, "LeftMiddleProximal", BoneTier::Extended, false, 12u, 277u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.08f, 0.0f, 0.0f}},
    BoneDefinition{263u, "LeftMiddleIntermediate", BoneTier::Extended, false, 262u, 278u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.03f, 0.0f, 0.0f}},
    BoneDefinition{264u, "LeftMiddleDistal", BoneTier::Extended, false, 263u, 279u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.02f, 0.0f, 0.0f}},
    BoneDefinition{265u, "LeftRingProximal", BoneTier::Extended, false, 12u, 280u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.08f, 0.0f, -0.02f}},
    BoneDefinition{266u, "LeftRingIntermediate", BoneTier::Extended, false, 265u, 281u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.03f, 0.0f, 0.0f}},
    BoneDefinition{267u, "LeftRingDistal", BoneTier::Extended, false, 266u, 282u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.02f, 0.0f, 0.0f}},
    BoneDefinition{268u, "LeftLittleProximal", BoneTier::Extended, false, 12u, 283u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.07f, 0.0f, -0.03f}},
    BoneDefinition{269u, "LeftLittleIntermediate", BoneTier::Extended, false, 268u, 284u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.02f, 0.0f, 0.0f}},
    BoneDefinition{270u, "LeftLittleDistal", BoneTier::Extended, false, 269u, 285u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.02f, 0.0f, 0.0f}},
    BoneDefinition{271u, "RightThumbProximal", BoneTier::Extended, false, 16u, 256u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.03f, 0.0f, 0.02f}},
    BoneDefinition{272u, "RightThumbIntermediate", BoneTier::Extended, false, 271u, 257u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.03f, 0.0f, 0.0f}},
    BoneDefinition{273u, "RightThumbDistal", BoneTier::Extended, false, 272u, 258u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.02f, 0.0f, 0.0f}},
    BoneDefinition{274u, "RightIndexProximal", BoneTier::Extended, false, 16u, 259u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.08f, 0.0f, 0.02f}},
    BoneDefinition{275u, "RightIndexIntermediate", BoneTier::Extended, false, 274u, 260u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.03f, 0.0f, 0.0f}},
    BoneDefinition{276u, "RightIndexDistal", BoneTier::Extended, false, 275u, 261u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.02f, 0.0f, 0.0f}},
    BoneDefinition{277u, "RightMiddleProximal", BoneTier::Extended, false, 16u, 262u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.08f, 0.0f, 0.0f}},
    BoneDefinition{278u, "RightMiddleIntermediate", BoneTier::Extended, false, 277u, 263u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.03f, 0.0f, 0.0f}},
    BoneDefinition{279u, "RightMiddleDistal", BoneTier::Extended, false, 278u, 264u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.02f, 0.0f, 0.0f}},
    BoneDefinition{280u, "RightRingProximal", BoneTier::Extended, false, 16u, 265u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.08f, 0.0f, -0.02f}},
    BoneDefinition{281u, "RightRingIntermediate", BoneTier::Extended, false, 280u, 266u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.03f, 0.0f, 0.0f}},
    BoneDefinition{282u, "RightRingDistal", BoneTier::Extended, false, 281u, 267u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.02f, 0.0f, 0.0f}},
    BoneDefinition{283u, "RightLittleProximal", BoneTier::Extended, false, 16u, 268u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.07f, 0.0f, -0.03f}},
    BoneDefinition{284u, "RightLittleIntermediate", BoneTier::Extended, false, 283u, 269u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.02f, 0.0f, 0.0f}},
    BoneDefinition{285u, "RightLittleDistal", BoneTier::Extended, false, 284u, 270u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.02f, 0.0f, 0.0f}},
    BoneDefinition{512u, "LeftEye", BoneTier::Extended, false, 6u, 513u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.03f, 0.08f, 0.08f}},
    BoneDefinition{513u, "RightEye", BoneTier::Extended, false, 6u, 512u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{-0.03f, 0.08f, 0.08f}},
    BoneDefinition{514u, "Jaw", BoneTier::Extended, false, 6u, 0u, glm::vec3{0.0f, -0.5f, 1.0f}, glm::vec3{0.0f, 0.02f, 0.04f}},
    BoneDefinition{515u, "Tongue", BoneTier::Extended, false, 514u, 0u, glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f, 0.0f, 0.04f}},
    BoneDefinition{576u, "LeftUpperArmTwist", BoneTier::Extended, false, 10u, 578u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.14f, 0.0f, 0.0f}},
    BoneDefinition{577u, "LeftLowerArmTwist", BoneTier::Extended, false, 11u, 579u, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.125f, 0.0f, 0.0f}},
    BoneDefinition{578u, "RightUpperArmTwist", BoneTier::Extended, false, 14u, 576u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.14f, 0.0f, 0.0f}},
    BoneDefinition{579u, "RightLowerArmTwist", BoneTier::Extended, false, 15u, 577u, glm::vec3{-1.0f, 0.0f, 0.0f}, glm::vec3{-0.125f, 0.0f, 0.0f}},
    BoneDefinition{580u, "LeftUpperLegTwist", BoneTier::Extended, false, 18u, 582u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.0f, -0.225f, 0.0f}},
    BoneDefinition{581u, "LeftLowerLegTwist", BoneTier::Extended, false, 19u, 583u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.0f, -0.225f, 0.0f}},
    BoneDefinition{582u, "RightUpperLegTwist", BoneTier::Extended, false, 22u, 580u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.0f, -0.225f, 0.0f}},
    BoneDefinition{583u, "RightLowerLegTwist", BoneTier::Extended, false, 23u, 581u, glm::vec3{0.0f, -1.0f, 0.0f}, glm::vec3{0.0f, -0.225f, 0.0f}},
}};

} // namespace uvw::avatar
