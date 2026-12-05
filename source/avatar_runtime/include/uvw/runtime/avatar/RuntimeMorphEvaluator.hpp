#pragma once

#include <cstddef>
#include <vector>

#include <glm/glm.hpp>

#include <uvw/asset/AvatarAsset.hpp>

#include "AvatarRuntimeCapabilities.hpp"
#include "RuntimeMorphState.hpp"

namespace uvw::runtime::avatar {

/// Per-mesh accumulated morph delta buffers ready for CPU skinning or GPU upload.
struct MeshMorphDeltaBuffer {
    std::vector<glm::vec3> positionDeltas;
    std::vector<glm::vec3> normalDeltas;
    std::vector<glm::vec3> tangentDeltas;
    /// Optional per-vertex tangent handedness override; empty means preserve source W.
    std::vector<float> tangentHandedness;

    void resize(std::size_t vertexCount) {
        positionDeltas.assign(vertexCount, glm::vec3{0.0f});
        normalDeltas.assign(vertexCount, glm::vec3{0.0f});
        tangentDeltas.assign(vertexCount, glm::vec3{0.0f});
        tangentHandedness.clear();
    }
};

/// Evaluates RuntimeMorphState + LogicalExpression weights into per-mesh delta buffers
/// while enforcing AvatarCapabilities (NativeMakeHuman vs ImportedExternal).
class RuntimeMorphEvaluator {
public:
    [[nodiscard]] static bool evaluateMeshDeltas(
        const uvw::asset::AvatarAsset& asset,
        const RuntimeMorphState& morphState,
        const AvatarCapabilities& capabilities,
        std::size_t meshIndex,
        MeshMorphDeltaBuffer& outDeltas);
};

} // namespace uvw::runtime::avatar
