#include "uvw/asset/SkinningData.hpp"

namespace uvw::asset {

void SkinningData::addVertexInfluences(std::span<const SkinInfluence> vertexInfs) {
    if (vertexInfluenceOffsets.empty()) {
        vertexInfluenceOffsets.push_back(0);
    }
    influences.insert(influences.end(), vertexInfs.begin(), vertexInfs.end());
    vertexInfluenceOffsets.push_back(static_cast<std::uint32_t>(influences.size()));
}

} // namespace uvw::asset
