#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <uvw/import/MockAvatarImporters.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

using namespace uvw::avatar;
using namespace uvw::asset;
using namespace uvw::import;
using namespace uvw::runtime::avatar;

namespace {

void printSkeletonTree(const SkeletonDefinition& skel, JointIndex parent, int depth) {
    for (std::size_t i = 0; i < skel.jointCount(); ++i) {
        const auto idx = static_cast<JointIndex>(i);
        const JointDefinition& j = skel.joint(idx);
        if (j.parentIndex == parent) {
            std::cout << std::string(static_cast<std::size_t>(depth) * 2, ' ')
                      << "- [" << idx << "] " << j.name
                      << " (pos: " << std::fixed << std::setprecision(2)
                      << j.localBindTransform.translation.x << ", "
                      << j.localBindTransform.translation.y << ", "
                      << j.localBindTransform.translation.z << ")\n";
            printSkeletonTree(skel, idx, depth + 1);
        }
    }
}

float maxIdentityError(const BindPose& bindPose) {
    float maxErr = 0.0f;
    for (std::size_t i = 0; i < bindPose.jointCount(); ++i) {
        const auto idx = static_cast<JointIndex>(i);
        const glm::mat4 prod = bindPose.modelMatrix(idx) * bindPose.inverseBindMatrix(idx);
        const glm::mat4 id(1.0f);
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) {
                maxErr = std::max(maxErr, std::abs(prod[c][r] - id[c][r]));
            }
        }
    }
    return maxErr;
}

} // namespace

int main(int argc, char** argv) {
    std::string mode = "vrm";
    std::string label;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--mock" && i + 1 < argc) {
            mode = argv[++i];
        } else if (arg == "--label" && i + 1 < argc) {
            label = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: avatar-inspector [--mock vrm|gltf|sl] [--label <name>]\n";
            return 0;
        }
    }

    std::unique_ptr<IAvatarImporter> importer;
    if (mode == "vrm") {
        importer = std::make_unique<MockVrmImporter>();
    } else if (mode == "gltf") {
        importer = std::make_unique<MockGltfImporter>();
    } else if (mode == "sl") {
        importer = std::make_unique<MockSlBentoImporter>();
    } else {
        std::cerr << "Unknown mock format: " << mode << "\n";
        return 2;
    }

    const ImportResult res = importer->importFromMemory(label);
    std::cout << "=== UVW Avatar Inspector (" << importer->importerName() << ") ===\n";
    std::cout << "Import Success: " << (res.success ? "YES" : "NO") << "\n";

    std::cout << "\n[Diagnostics (" << res.diagnostics.size() << ")]\n";
    for (const auto& d : res.diagnostics) {
        const char* sev = (d.severity == DiagnosticSeverity::Error) ? "ERROR"
                        : (d.severity == DiagnosticSeverity::Warning) ? "WARN" : "INFO";
        std::cout << "  [" << sev << "] " << d.code << ": " << d.message << "\n";
    }

    if (!res.success || !res.asset) {
        return 1;
    }

    const AvatarAsset& asset = *res.asset;
    std::cout << "\n[AvatarAsset Info]\n";
    std::cout << "  UUID          : " << asset.identity.avatarUuid << "\n";
    std::cout << "  DisplayName   : " << asset.metadata.displayName << "\n";
    std::cout << "  SourceFormat  : " << asset.sourceProvenance.sourceFormat << " (" << asset.sourceProvenance.sourceSpecVersion << ")\n";
    std::cout << "  Joints        : " << asset.deformSkeleton.jointCount() << "\n";
    std::cout << "  Meshes        : " << asset.meshes.size() << ", Materials: " << asset.materials.size()
              << ", Skinning: " << asset.skinning.size() << "\n";

    std::cout << "\n[Skeleton Topology Tree]\n";
    printSkeletonTree(asset.deformSkeleton, kInvalidJointIndex, 1);

    std::cout << "\n[Canonical HumanoidBone Mapping]\n";
    for (const auto& b : CanonicalBoneRegistry::allBones()) {
        if (b.tier == BoneTier::Core) {
            const JointIndex jidx = asset.canonicalRig.findJoint(b.id);
            std::cout << "  " << std::left << std::setw(15) << b.name
                      << " (ID=" << std::setw(2) << b.id << ", " << (b.required ? "REQ" : "OPT") << ") -> ";
            if (jidx != kInvalidJointIndex) {
                std::cout << "[" << jidx << "] " << asset.deformSkeleton.joint(jidx).name << "\n";
            } else {
                std::cout << "<MISSING>\n";
            }
        }
    }

    std::cout << "\n[BindPose & IBM Check]\n";
    std::cout << "  BindPose Valid: " << (asset.bindPose.isValid() ? "YES" : "NO") << "\n";
    std::cout << "  Max |M*IBM-I| : " << std::scientific << maxIdentityError(asset.bindPose) << "\n";

    std::string instErr;
    AvatarInstance inst = AvatarInstance::create(res.asset, &instErr);
    std::cout << "\n[Runtime Instance Check]\n";
    std::cout << "  Instance ID   : " << inst.id() << ", Ready: " << (inst.isReady() ? "YES" : "NO") << "\n";
    std::cout << "  CoreComplete  : " << (inst.capabilities().rig.hasCoreComplete ? "YES" : "NO")
              << ", HasNeck: " << (inst.capabilities().rig.hasNeck ? "YES" : "NO") << "\n";

    std::cout << "\n[Deferred Capabilities]\n";
    std::cout << "  Animation Clip parsing: omitted in Phase 1 (FBX clips and Overte animation graphs are not imported by this inspector).\n";

    return inst.isReady() ? 0 : 1;
}
