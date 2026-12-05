#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "CanonicalBoneTable.generated.hpp"
#include "HumanoidMapping.hpp"
#include "JointDefinition.hpp"
#include "SkeletonDefinition.hpp"

namespace uvw::avatar {

/// Distinguishes the three mapping layers (never conflate them into a single 1:1 rule).
enum class MappingRole : std::uint8_t {
    Semantic = 0,         ///< Logical rig identity (1:1, forbids 1:N; missing optional uses virtual anchor)
    AnimationRetarget,    ///< Motion transfer (supports 1:1, N:1 merge, 1:N twist distribution, approximate)
    Deformation,          ///< Vertex skinning weights & IBM (strict 1:1 to Actual Deform Skeleton JointIndex)
};

enum class CustomBoneRole : std::uint8_t {
    Spring = 0,
    Socket,
    CustomAnim,
};

struct CustomBoneEntry {
    BoneID boneId = kInvalidBoneID;
    std::string name;
    JointIndex jointIndex = kInvalidJointIndex;
    BoneID parentBoneId = kInvalidBoneID;
    CustomBoneRole role = CustomBoneRole::CustomAnim;
};

struct RigCapabilities {
    bool hasCoreComplete = false;
    bool hasChest = false;
    bool hasUpperChest = false;
    bool hasNeck = false;
    bool hasShoulders = false;
    bool hasToes = false;
    bool hasLeftFingers = false;
    bool hasRightFingers = false;
    bool hasEyes = false;
    bool hasJaw = false;
    bool hasTwistBones = false;
    std::uint32_t customBoneCount = 0;
};

/// Immutable registry of UVW Canonical Bones generated from canonical_bones.json.
class CanonicalBoneRegistry {
public:
    [[nodiscard]] static std::span<const BoneDefinition> allBones() noexcept {
        return kCanonicalBoneTable;
    }

    [[nodiscard]] static const BoneDefinition* findById(BoneID id) noexcept;
    [[nodiscard]] static const BoneDefinition* findByName(std::string_view name) noexcept;
    [[nodiscard]] static std::size_t requiredCoreCount() noexcept;
    [[nodiscard]] static constexpr bool isValidCustomBoneId(BoneID id) noexcept {
        return id >= kCustomBoneIDMin && id <= 0xFFFFu;
    }
};

/// Decoupled BoneID <-> JointIndex binding supporting Core, Extended, and Custom Rigs.
/// BoneID never depends on array ordering inside SkeletonDefinition.
class CanonicalRigBinding {
public:
    void clear() noexcept;

    bool bind(BoneID boneId, JointIndex jointIndex);
    bool addCustomBone(CustomBoneEntry entry);

    [[nodiscard]] JointIndex findJoint(BoneID boneId) const noexcept;
    [[nodiscard]] BoneID findBone(JointIndex jointIndex) const noexcept;
    [[nodiscard]] bool hasBone(BoneID boneId) const noexcept { return findJoint(boneId) != kInvalidJointIndex; }

    [[nodiscard]] const std::vector<CustomBoneEntry>& customBones() const noexcept { return _customBones; }
    [[nodiscard]] RigCapabilities computeCapabilities() const noexcept;
    [[nodiscard]] bool validate(const SkeletonDefinition& skeleton, std::vector<std::string>* errorsOut = nullptr) const;

    /// Interop helper from Milestone 1A HumanoidMapping.
    [[nodiscard]] static CanonicalRigBinding fromLegacyMapping(const HumanoidMapping& legacy);

private:
    std::unordered_map<BoneID, JointIndex> _boneToJoint;
    std::unordered_map<JointIndex, BoneID> _jointToBone;
    std::vector<CustomBoneEntry> _customBones;
};

} // namespace uvw::avatar
