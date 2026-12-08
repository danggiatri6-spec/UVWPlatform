#include <cstdint>
#include <type_traits>

#include "uvw/avatar/BindPose.hpp"
#include "uvw/avatar/CanonicalBoneRegistry.hpp"
#include "uvw/avatar/CanonicalBoneTable.generated.hpp"
#include "uvw/avatar/CanonicalReferencePose.hpp"
#include "uvw/avatar/HumanoidBone.hpp"
#include "uvw/avatar/HumanoidMapping.hpp"
#include "uvw/avatar/JointDefinition.hpp"
#include "uvw/avatar/MathTypes.hpp"
#include "uvw/avatar/PoseBuffer.hpp"
#include "uvw/avatar/SkeletonDefinition.hpp"
#include "uvw/avatar/SkeletonValidator.hpp"

using namespace uvw::avatar;

// These assertions intentionally pin the source-level identifier contract.
// JointIndex, BoneID, and the legacy HumanoidBone enum are distinct ID spaces.
static_assert(std::is_same_v<JointIndex, std::int32_t>);
static_assert(std::is_signed_v<JointIndex>);
static_assert(kInvalidJointIndex == -1);

static_assert(std::is_same_v<BoneID, std::uint32_t>);
static_assert(kInvalidBoneID == 0u);
static_assert(kCustomBoneIDMin == 4096u);
static_assert(std::is_same_v<std::underlying_type_t<HumanoidBone>, std::uint16_t>);

static_assert(CanonicalBones::Hips == 1u);
static_assert(CanonicalBones::Head == 6u);
static_assert(CanonicalBones::LeftThumbProximal == 0x0100u);
static_assert(CanonicalBones::RightLittleDistal == 0x011Du);
static_assert(kCanonicalBoneTable.size() == 64u);

int main() {
    // Preserve the legacy Avatar API's default normalization behavior.
    const QuatXYZW serialized{0.0f, 0.0f, 0.0f, 2.0f};
    const glm::quat normalized = fromQuatXYZW(serialized);
    const glm::quat raw = fromQuatXYZW(serialized, false);

    if (normalized.w != 1.0f || raw.w != 2.0f) {
        return 1;
    }

    const QuatXYZW roundTrip = toQuatXYZW(raw);
    if (roundTrip.w != 2.0f) {
        return 2;
    }

    return 0;
}
