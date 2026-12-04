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
            {"spine01",Spine,SourceRigProfile::MPFB2},{"spine02",Chest,SourceRigProfile::MPFB2},
            {"spine03",UpperChest,SourceRigProfile::MPFB2},{"neck01",Neck,SourceRigProfile::MPFB2},
            {"claviclel",LeftShoulder,SourceRigProfile::MPFB2},{"clavicler",RightShoulder,SourceRigProfile::MPFB2},
            {"shoulderl",LeftShoulder,SourceRigProfile::MPFB2},{"shoulderr",RightShoulder,SourceRigProfile::MPFB2},
            {"upperarml",LeftUpperArm,SourceRigProfile::MPFB2},{"upperarmr",RightUpperArm,SourceRigProfile::MPFB2},
            {"lowerarml",LeftLowerArm,SourceRigProfile::MPFB2},{"lowerarmr",RightLowerArm,SourceRigProfile::MPFB2},
            {"wristl",LeftHand,SourceRigProfile::MPFB2},{"wristr",RightHand,SourceRigProfile::MPFB2},
            {"handl",LeftHand,SourceRigProfile::MPFB2},{"handr",RightHand,SourceRigProfile::MPFB2},
            {"thighl",LeftUpperLeg,SourceRigProfile::MPFB2},{"thighr",RightUpperLeg,SourceRigProfile::MPFB2},
            {"calfl",LeftLowerLeg,SourceRigProfile::MPFB2},{"calfr",RightLowerLeg,SourceRigProfile::MPFB2},
            {"footl",LeftFoot,SourceRigProfile::MPFB2},{"footr",RightFoot,SourceRigProfile::MPFB2},
            {"toel",LeftToes,SourceRigProfile::MPFB2},{"toer",RightToes,SourceRigProfile::MPFB2},
            {"balll",LeftToes,SourceRigProfile::MPFB2},{"ballr",RightToes,SourceRigProfile::MPFB2},
            {"thumb1l",LeftThumbProximal,SourceRigProfile::MPFB2},{"thumb01l",LeftThumbProximal,SourceRigProfile::MPFB2},
            {"thumb2l",LeftThumbIntermediate,SourceRigProfile::MPFB2},{"thumb02l",LeftThumbIntermediate,SourceRigProfile::MPFB2},
            {"thumb3l",LeftThumbDistal,SourceRigProfile::MPFB2},{"thumb03l",LeftThumbDistal,SourceRigProfile::MPFB2},
            {"index1l",LeftIndexProximal,SourceRigProfile::MPFB2},{"index01l",LeftIndexProximal,SourceRigProfile::MPFB2},
            {"index2l",LeftIndexIntermediate,SourceRigProfile::MPFB2},{"index02l",LeftIndexIntermediate,SourceRigProfile::MPFB2},
            {"index3l",LeftIndexDistal,SourceRigProfile::MPFB2},{"index03l",LeftIndexDistal,SourceRigProfile::MPFB2},
            {"middle1l",LeftMiddleProximal,SourceRigProfile::MPFB2},{"middle01l",LeftMiddleProximal,SourceRigProfile::MPFB2},
            {"middle2l",LeftMiddleIntermediate,SourceRigProfile::MPFB2},{"middle02l",LeftMiddleIntermediate,SourceRigProfile::MPFB2},
            {"middle3l",LeftMiddleDistal,SourceRigProfile::MPFB2},{"middle03l",LeftMiddleDistal,SourceRigProfile::MPFB2},
            {"ring1l",LeftRingProximal,SourceRigProfile::MPFB2},{"ring01l",LeftRingProximal,SourceRigProfile::MPFB2},
            {"ring2l",LeftRingIntermediate,SourceRigProfile::MPFB2},{"ring02l",LeftRingIntermediate,SourceRigProfile::MPFB2},
            {"ring3l",LeftRingDistal,SourceRigProfile::MPFB2},{"ring03l",LeftRingDistal,SourceRigProfile::MPFB2},
            {"little1l",LeftLittleProximal,SourceRigProfile::MPFB2},{"little01l",LeftLittleProximal,SourceRigProfile::MPFB2},{"pinky1l",LeftLittleProximal,SourceRigProfile::MPFB2},{"pinky01l",LeftLittleProximal,SourceRigProfile::MPFB2},
            {"little2l",LeftLittleIntermediate,SourceRigProfile::MPFB2},{"little02l",LeftLittleIntermediate,SourceRigProfile::MPFB2},{"pinky2l",LeftLittleIntermediate,SourceRigProfile::MPFB2},{"pinky02l",LeftLittleIntermediate,SourceRigProfile::MPFB2},
            {"little3l",LeftLittleDistal,SourceRigProfile::MPFB2},{"little03l",LeftLittleDistal,SourceRigProfile::MPFB2},{"pinky3l",LeftLittleDistal,SourceRigProfile::MPFB2},{"pinky03l",LeftLittleDistal,SourceRigProfile::MPFB2},
            {"thumb1r",RightThumbProximal,SourceRigProfile::MPFB2},{"thumb01r",RightThumbProximal,SourceRigProfile::MPFB2},
            {"thumb2r",RightThumbIntermediate,SourceRigProfile::MPFB2},{"thumb02r",RightThumbIntermediate,SourceRigProfile::MPFB2},
            {"thumb3r",RightThumbDistal,SourceRigProfile::MPFB2},{"thumb03r",RightThumbDistal,SourceRigProfile::MPFB2},
            {"index1r",RightIndexProximal,SourceRigProfile::MPFB2},{"index01r",RightIndexProximal,SourceRigProfile::MPFB2},
            {"index2r",RightIndexIntermediate,SourceRigProfile::MPFB2},{"index02r",RightIndexIntermediate,SourceRigProfile::MPFB2},
            {"index3r",RightIndexDistal,SourceRigProfile::MPFB2},{"index03r",RightIndexDistal,SourceRigProfile::MPFB2},
            {"middle1r",RightMiddleProximal,SourceRigProfile::MPFB2},{"middle01r",RightMiddleProximal,SourceRigProfile::MPFB2},
            {"middle2r",RightMiddleIntermediate,SourceRigProfile::MPFB2},{"middle02r",RightMiddleIntermediate,SourceRigProfile::MPFB2},
            {"middle3r",RightMiddleDistal,SourceRigProfile::MPFB2},{"middle03r",RightMiddleDistal,SourceRigProfile::MPFB2},
            {"ring1r",RightRingProximal,SourceRigProfile::MPFB2},{"ring01r",RightRingProximal,SourceRigProfile::MPFB2},
            {"ring2r",RightRingIntermediate,SourceRigProfile::MPFB2},{"ring02r",RightRingIntermediate,SourceRigProfile::MPFB2},
            {"ring3r",RightRingDistal,SourceRigProfile::MPFB2},{"ring03r",RightRingDistal,SourceRigProfile::MPFB2},
            {"little1r",RightLittleProximal,SourceRigProfile::MPFB2},{"little01r",RightLittleProximal,SourceRigProfile::MPFB2},{"pinky1r",RightLittleProximal,SourceRigProfile::MPFB2},{"pinky01r",RightLittleProximal,SourceRigProfile::MPFB2},
            {"little2r",RightLittleIntermediate,SourceRigProfile::MPFB2},{"little02r",RightLittleIntermediate,SourceRigProfile::MPFB2},{"pinky2r",RightLittleIntermediate,SourceRigProfile::MPFB2},{"pinky02r",RightLittleIntermediate,SourceRigProfile::MPFB2},
            {"little3r",RightLittleDistal,SourceRigProfile::MPFB2},{"little03r",RightLittleDistal,SourceRigProfile::MPFB2},{"pinky3r",RightLittleDistal,SourceRigProfile::MPFB2},{"pinky03r",RightLittleDistal,SourceRigProfile::MPFB2},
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
