#include "uvw/asset/MeshData.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace uvw::asset {

bool BoundingBox::isValid() const noexcept {
    auto finite3 = [](const glm::vec3& v) {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    };
    return finite3(min) && finite3(max) &&
           min.x <= max.x && min.y <= max.y && min.z <= max.z;
}

VertexAttributeLayout MeshData::computeAttributeLayout() const noexcept {
    VertexAttributeLayout layout;
    layout.layoutVersion = 1;
    if (!positions.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::Position, "", VertexAttributeFormat::Float32x3, 3, 0, 12});
    }
    if (!normals.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::Normal, "", VertexAttributeFormat::Float32x3, 3, 0, 12});
    }
    if (!tangents.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::Tangent, "", VertexAttributeFormat::Float32x4, 4, 0, 16});
    }
    if (!texCoords0.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::TexCoord0, "", VertexAttributeFormat::Float32x2, 2, 0, 8});
    }
    if (!texCoords1.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::TexCoord1, "", VertexAttributeFormat::Float32x2, 2, 0, 8});
    }
    if (!texCoords2.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::TexCoord2, "", VertexAttributeFormat::Float32x2, 2, 0, 8});
    }
    if (!vertexColors.empty()) {
        layout.attributes.push_back(VertexAttributeDesc{
            VertexAttributeSemantic::Color0, "", VertexAttributeFormat::Float32x4, 4, 0, 16});
    }
    return layout;
}

void MeshData::recomputeBoundingBox() noexcept {
    if (positions.empty()) {
        boundingBox = BoundingBox{};
        return;
    }
    glm::vec3 mn{std::numeric_limits<float>::max()};
    glm::vec3 mx{std::numeric_limits<float>::lowest()};
    for (const auto& p : positions) {
        mn = glm::min(mn, p);
        mx = glm::max(mx, p);
    }
    boundingBox.min = mn;
    boundingBox.max = mx;
}

} // namespace uvw::asset
