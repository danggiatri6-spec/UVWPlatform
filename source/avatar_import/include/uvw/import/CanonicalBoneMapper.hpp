#pragma once
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
namespace uvw::import {
enum class SourceRigProfile : std::uint8_t { Auto, Generic, Mixamo, MPFB2, CMU };
enum class BoneMappingKind : std::uint8_t { None, ManualOverride, CanonicalExact, Alias };
struct CanonicalBoneMappingOptions {
    SourceRigProfile sourceRig = SourceRigProfile::Auto;
    std::unordered_map<std::string, uvw::avatar::BoneID> manualOverrides;
};
struct CanonicalBoneMapping {
    uvw::avatar::BoneID boneId = uvw::avatar::kInvalidBoneID;
    BoneMappingKind kind = BoneMappingKind::None;
    std::string normalizedName;
    explicit operator bool() const noexcept { return boneId != uvw::avatar::kInvalidBoneID; }
};
/// Deterministic mapper: no fuzzy matching, side inference, or substring guessing.
class CanonicalBoneMapper {
public:
    static std::string normalize(std::string_view raw) {
        const auto separator = raw.find_last_of(":|/");
        if (separator != std::string_view::npos) raw.remove_prefix(separator + 1);
        std::string key;
        key.reserve(raw.size());
        for (unsigned char c : raw)
            if (std::isalnum(c)) key.push_back(static_cast<char>(std::tolower(c)));
        return key;
    }
    static CanonicalBoneMapping map(std::string_view name, const CanonicalBoneMappingOptions& options = {}) {
        CanonicalBoneMapping result;
        result.normalizedName = normalize(name);
        if (result.normalizedName.empty()) return result;
        if (const auto it = options.manualOverrides.find(result.normalizedName); it != options.manualOverrides.end()) {
            if (uvw::avatar::CanonicalBoneRegistry::findById(it->second)) {
                result.boneId = it->second;
                result.kind = BoneMappingKind::ManualOverride;
            }
            return result;
        }
        for (const auto& bone : uvw::avatar::CanonicalBoneRegistry::allBones()) {
            if (normalize(bone.name) == result.normalizedName) {
                result.boneId = bone.id;
                result.kind = BoneMappingKind::CanonicalExact;
                return result;
            }
        }
        for (const auto& alias : aliases()) {
            if (alias.name != result.normalizedName) continue;
            if (options.sourceRig == SourceRigProfile::Auto ||
                alias.profile == SourceRigProfile::Generic || alias.profile == options.sourceRig) {
                result.boneId = alias.boneId;
                result.kind = BoneMappingKind::Alias;
                return result;
            }
        }
        return result;
    }
private:
    struct Alias { std::string_view name; uvw::avatar::BoneID boneId; SourceRigProfile profile; };
    static const std::vector<Alias>& aliases() {
        using namespace uvw::avatar::CanonicalBones;
        static const std::vector<Alias> values{
            {"pelvis",Hips,SourceRigProfile::Generic},{"hip",Hips,SourceRigProfile::Generic},
            {"leftarm",LeftUpperArm,SourceRigProfile::Generic},{"leftforearm",LeftLowerArm,SourceRigProfile::Generic},
            {"leftupleg",LeftUpperLeg,SourceRigProfile::Generic},{"leftleg",LeftLowerLeg,SourceRigProfile::Generic},
            {"rightarm",RightUpperArm,SourceRigProfile::Generic},{"rightforearm",RightLowerArm,SourceRigProfile::Generic},
            {"rightupleg",RightUpperLeg,SourceRigProfile::Generic},{"rightleg",RightLowerLeg,SourceRigProfile::Generic},
            {"chest",Chest,SourceRigProfile::Generic},{"upperchest",UpperChest,SourceRigProfile::Generic},
            {"spine1",Spine,SourceRigProfile::Mixamo},{"spine2",Chest,SourceRigProfile::Mixamo},
            {"spine3",UpperChest,SourceRigProfile::Mixamo},
            {"lefttoe",LeftToes,SourceRigProfile::Mixamo},{"lefttoebase",LeftToes,SourceRigProfile::Mixamo},
            {"righttoe",RightToes,SourceRigProfile::Mixamo},{"righttoebase",RightToes,SourceRigProfile::Mixamo},
            {"claviclel",LeftShoulder,SourceRigProfile::MPFB2},{"clavicler",RightShoulder,SourceRigProfile::MPFB2},
            {"upperarml",LeftUpperArm,SourceRigProfile::MPFB2},{"upperarmr",RightUpperArm,SourceRigProfile::MPFB2},
            {"lowerarml",LeftLowerArm,SourceRigProfile::MPFB2},{"lowerarmr",RightLowerArm,SourceRigProfile::MPFB2},
            {"wristl",LeftHand,SourceRigProfile::MPFB2},{"wristr",RightHand,SourceRigProfile::MPFB2},
            {"thighl",LeftUpperLeg,SourceRigProfile::MPFB2},{"thighr",RightUpperLeg,SourceRigProfile::MPFB2},
            {"calfl",LeftLowerLeg,SourceRigProfile::MPFB2},{"calfr",RightLowerLeg,SourceRigProfile::MPFB2},
            {"footl",LeftFoot,SourceRigProfile::MPFB2},{"footr",RightFoot,SourceRigProfile::MPFB2},
            {"toel",LeftToes,SourceRigProfile::MPFB2},{"toer",RightToes,SourceRigProfile::MPFB2},
            {"lowerback",Hips,SourceRigProfile::CMU},{"upperback",Spine,SourceRigProfile::CMU},
            {"thorax",Chest,SourceRigProfile::CMU},{"lclavicle",LeftShoulder,SourceRigProfile::CMU},
            {"rclavicle",RightShoulder,SourceRigProfile::CMU},{"lhumerus",LeftUpperArm,SourceRigProfile::CMU},
            {"rhumerus",RightUpperArm,SourceRigProfile::CMU},{"lradius",LeftLowerArm,SourceRigProfile::CMU},
            {"rradius",RightLowerArm,SourceRigProfile::CMU},{"lwrist",LeftHand,SourceRigProfile::CMU},
            {"rwrist",RightHand,SourceRigProfile::CMU},{"lfemur",LeftUpperLeg,SourceRigProfile::CMU},
            {"rfemur",RightUpperLeg,SourceRigProfile::CMU},{"ltibia",LeftLowerLeg,SourceRigProfile::CMU},
            {"rtibia",RightLowerLeg,SourceRigProfile::CMU},{"lfoot",LeftFoot,SourceRigProfile::CMU},
            {"rfoot",RightFoot,SourceRigProfile::CMU},{"ltoes",LeftToes,SourceRigProfile::CMU},
            {"rtoes",RightToes,SourceRigProfile::CMU}
        };
        return values;
    }
};
} // namespace uvw::import
