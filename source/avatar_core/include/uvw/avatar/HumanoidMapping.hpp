#pragma once

#include <array>
#include <optional>
#include <vector>

#include "HumanoidBone.hpp"
#include "JointDefinition.hpp"
#include "SkeletonDefinition.hpp"

namespace uvw::avatar {

/// Bidirectional mapping between Canonical HumanoidBone and SkeletonDefinition JointIndex.
class HumanoidMapping {
public:
    HumanoidMapping();

    void clear() noexcept;
    bool setMapping(HumanoidBone bone, JointIndex jointIndex);

    [[nodiscard]] JointIndex getJoint(HumanoidBone bone) const noexcept;
    [[nodiscard]] std::optional<HumanoidBone> getHumanoidBone(JointIndex jointIndex) const noexcept;
    [[nodiscard]] bool isMapped(HumanoidBone bone) const noexcept;

    [[nodiscard]] std::vector<HumanoidBone> missingRequiredBones() const;
    [[nodiscard]] bool validate(const SkeletonDefinition& skeleton, std::vector<std::string>* errorsOut = nullptr) const;

private:
    std::array<JointIndex, humanoidBoneCount()> _boneToJoint{};
};

} // namespace uvw::avatar
