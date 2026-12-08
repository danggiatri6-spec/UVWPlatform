#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace uvw::import::test {

struct SkinBindingFixture {
    std::vector<std::uint8_t> glb;
    std::size_t jsonChunkLength = 0;
    std::size_t bufferByteLength = 0;
    std::size_t binChunkDataOffset = 0;
    std::size_t positionsOffset = 0;
    std::size_t jointsOffset = 0;
    std::size_t weightsOffset = 0;
    std::size_t inverseBindMatricesOffset = 0;
    std::array<glm::dvec3, 3> positions{};
    std::array<glm::dmat4, 2> jointGlobals{}; // source nodes 3 then 1
    std::array<glm::dmat4, 2> meshGlobals{};  // source nodes 4 and 5
    std::array<std::uint32_t, 2> skinJointSourceNodes{3, 1};
    std::array<std::uint32_t, 2> sourceOrdinalToInternalJoint{1, 0};
};

inline void appendU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xffu));
    out.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
    out.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xffu));
    out.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xffu));
}

inline void appendFloatLE(std::vector<std::uint8_t>& out, float value) {
    appendU32(out, std::bit_cast<std::uint32_t>(value));
}

inline void appendMatrixLE(std::vector<std::uint8_t>& out, const glm::dmat4& matrix) {
    // glTF MAT4 accessors serialize column-major FLOAT values.
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            appendFloatLE(out, static_cast<float>(matrix[column][row]));
        }
    }
}

inline glm::dmat4 trs(const glm::dvec3& translation,
                      double rotationRadians,
                      const glm::dvec3& rotationAxis,
                      const glm::dvec3& scale) {
    glm::dmat4 result(1.0);
    result = glm::translate(result, translation);
    result = glm::rotate(result, rotationRadians, glm::normalize(rotationAxis));
    result = glm::scale(result, scale);
    return result;
}

inline SkinBindingFixture buildSkinBindingFixture() {
    SkinBindingFixture fixture;
    fixture.positions = {
        glm::dvec3(0.17, 0.23, -0.31),
        glm::dvec3(0.83, -0.14, 0.27),
        glm::dvec3(-0.22, 0.91, 0.46)
    };

    // Scene graph:
    // 0 SceneRoot
    //   1 JointRoot -> 2 HelperTransform (ordinary non-joint) -> 3 JointTip
    //   4 MeshNodeReference and 5 MeshNodeReuse both reference Mesh0 + Skin0.
    const glm::dmat4 jointRoot = trs({1.0, 0.0, 0.0}, 0.0, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0});
    const glm::dmat4 helper = trs({0.0, 1.0, 0.0}, glm::radians(30.0), {0.0, 0.0, 1.0}, {1.0, 2.0, 1.0});
    const glm::dmat4 jointTipLocal = trs({0.0, 0.0, 1.0}, 0.0, {0.0, 0.0, 1.0}, {1.0, 1.0, 1.0});
    fixture.jointGlobals[1] = jointRoot;
    fixture.jointGlobals[0] = jointRoot * helper * jointTipLocal;
    fixture.meshGlobals[0] = trs({2.0, 0.0, 0.0}, glm::radians(90.0), {0.0, 1.0, 0.0}, {2.0, 1.0, 0.5});
    fixture.meshGlobals[1] = trs({-3.0, 0.0, 1.0}, glm::radians(20.0), {0.0, 0.0, 1.0}, {1.0, 1.5, 1.0});

    std::vector<std::uint8_t> bin;
    fixture.positionsOffset = bin.size();
    const std::size_t positionsOffset = fixture.positionsOffset;
    for (const auto& position : fixture.positions) {
        appendFloatLE(bin, static_cast<float>(position.x));
        appendFloatLE(bin, static_cast<float>(position.y));
        appendFloatLE(bin, static_cast<float>(position.z));
    }

    while (bin.size() % 4 != 0) bin.push_back(0);
    const std::size_t indicesOffset = bin.size();
    for (std::uint16_t index : {0, 1, 2}) {
        bin.push_back(static_cast<std::uint8_t>(index & 0xffu));
        bin.push_back(static_cast<std::uint8_t>((index >> 8u) & 0xffu));
    }

    while (bin.size() % 4 != 0) bin.push_back(0);
    fixture.jointsOffset = bin.size();
    const std::size_t jointsOffset = fixture.jointsOffset;
    const std::array<std::uint8_t, 12> joints = {
        0, 1, 0, 0,  0, 1, 0, 0,  1, 0, 0, 0
    };
    bin.insert(bin.end(), joints.begin(), joints.end());

    while (bin.size() % 4 != 0) bin.push_back(0);
    fixture.weightsOffset = bin.size();
    const std::size_t weightsOffset = fixture.weightsOffset;
    const std::array<float, 12> weights = {
        0.25f, 0.75f, 0.0f, 0.0f,
        0.60f, 0.40f, 0.0f, 0.0f,
        0.35f, 0.65f, 0.0f, 0.0f
    };
    for (float weight : weights) appendFloatLE(bin, weight);

    while (bin.size() % 4 != 0) bin.push_back(0);
    fixture.inverseBindMatricesOffset = bin.size();
    // glTF skin.joints order is [node 3, node 1], not the internal skeleton order [1, 3].
    appendMatrixLE(bin, glm::inverse(fixture.jointGlobals[0]) * fixture.meshGlobals[0]);
    appendMatrixLE(bin, glm::inverse(fixture.jointGlobals[1]) * fixture.meshGlobals[0]);

    fixture.bufferByteLength = bin.size();
    while (bin.size() % 4 != 0) bin.push_back(0);

    std::string json = R"({
      "asset":{"version":"2.0"},
      "buffers":[{"byteLength":)" + std::to_string(bufferByteLength) + R"(}],
      "bufferViews":[
        {"buffer":0,"byteOffset":)" + std::to_string(positionsOffset) + R"(,"byteLength":36},
        {"buffer":0,"byteOffset":)" + std::to_string(indicesOffset) + R"(,"byteLength":6},
        {"buffer":0,"byteOffset":)" + std::to_string(jointsOffset) + R"(,"byteLength":12},
        {"buffer":0,"byteOffset":)" + std::to_string(weightsOffset) + R"(,"byteLength":48},
        {"buffer":0,"byteOffset":)" + std::to_string(fixture.inverseBindMatricesOffset) + R"(,"byteLength":128}
      ],
      "accessors":[
        {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
        {"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"},
        {"bufferView":2,"componentType":5121,"count":3,"type":"VEC4"},
        {"bufferView":3,"componentType":5126,"count":3,"type":"VEC4"},
        {"bufferView":4,"componentType":5126,"count":2,"type":"MAT4"}
      ],
      "meshes":[{"name":"SharedMesh","primitives":[{"attributes":{"POSITION":0,"JOINTS_0":2,"WEIGHTS_0":3},"indices":1}]}],
      "nodes":[
        {"name":"SceneRoot","children":[1,4,5]},
        {"name":"JointRoot","translation":[1,0,0],"children":[2]},
        {"name":"HelperTransform","translation":[0,1,0],"rotation":[0,0,0.2588190451,0.9659258263],"scale":[1,2,1],"children":[3]},
        {"name":"JointTip","translation":[0,0,1]},
        {"name":"MeshNodeReference","translation":[2,0,0],"rotation":[0,0.7071067812,0,0.7071067812],"scale":[2,1,0.5],"mesh":0,"skin":0},
        {"name":"MeshNodeReuse","translation":[-3,0,1],"rotation":[0,0,0.1736481777,0.9848077530],"scale":[1,1.5,1],"mesh":0,"skin":0}
      ],
      "skins":[{"joints":[3,1],"inverseBindMatrices":4}],
      "scenes":[{"nodes":[0]}],
      "scene":0
    })";
    while (json.size() % 4 != 0) json.push_back(' ');

    fixture.jsonChunkLength = json.size();
    fixture.binChunkDataOffset = 12u + 8u + json.size() + 8u;
    const std::uint32_t totalLength = static_cast<std::uint32_t>(
        12u + 8u + json.size() + 8u + bin.size());

    appendU32(fixture.glb, 0x46546c67u);
    appendU32(fixture.glb, 2u);
    appendU32(fixture.glb, totalLength);
    appendU32(fixture.glb, static_cast<std::uint32_t>(json.size()));
    appendU32(fixture.glb, 0x4e4f534au);
    fixture.glb.insert(fixture.glb.end(), json.begin(), json.end());
    appendU32(fixture.glb, static_cast<std::uint32_t>(bin.size()));
    appendU32(fixture.glb, 0x004e4942u);
    fixture.glb.insert(fixture.glb.end(), bin.begin(), bin.end());
    return fixture;
}

inline std::string compactJsonWhitespace(const std::string& json) {
    std::string compact;
    compact.reserve(json.size());
    bool inString = false;
    bool escaped = false;
    for (char ch : json) {
        if (inString) {
            compact.push_back(ch);
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                inString = false;
            }
        } else if (ch == '"') {
            inString = true;
            compact.push_back(ch);
        } else if (ch != ' ' && ch != '\n' && ch != '\r' && ch != '\t') {
            compact.push_back(ch);
        }
    }
    return compact;
}

inline bool validateSerializedAccessorMetadata(const SkinBindingFixture& fixture) {
    constexpr std::size_t jsonStart = 20u;
    if (fixture.glb.size() < jsonStart ||
        fixture.jsonChunkLength > fixture.glb.size() - jsonStart ||
        fixture.binChunkDataOffset > fixture.glb.size() ||
        fixture.binChunkDataOffset < 8u ||
        fixture.binChunkDataOffset != jsonStart + fixture.jsonChunkLength + 8u) {
        return false;
    }

    const auto readU32At = [&fixture](std::size_t offset) {
        return static_cast<std::uint32_t>(fixture.glb[offset]) |
            (static_cast<std::uint32_t>(fixture.glb[offset + 1u]) << 8u) |
            (static_cast<std::uint32_t>(fixture.glb[offset + 2u]) << 16u) |
            (static_cast<std::uint32_t>(fixture.glb[offset + 3u]) << 24u);
    };
    const std::size_t binChunkLength = fixture.glb.size() - fixture.binChunkDataOffset;
    if (readU32At(8u) != fixture.glb.size() ||
        readU32At(12u) != fixture.jsonChunkLength ||
        readU32At(16u) != 0x4e4f534au ||
        readU32At(fixture.binChunkDataOffset - 8u) != binChunkLength ||
        readU32At(fixture.binChunkDataOffset - 4u) != 0x004e4942u ||
        fixture.bufferByteLength > binChunkLength ||
        binChunkLength - fixture.bufferByteLength > 3u) {
        return false;
    }

    const std::string json(
        reinterpret_cast<const char*>(fixture.glb.data() + jsonStart),
        fixture.jsonChunkLength);
    const std::string compact = compactJsonWhitespace(json);

    const std::string expectedBufferViews =
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(fixture.jointsOffset) +
        ",\"byteLength\":12},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(fixture.weightsOffset) +
        ",\"byteLength\":48},"
        "{\"buffer\":0,\"byteOffset\":" +
        std::to_string(fixture.inverseBindMatricesOffset) + ",\"byteLength\":128}]";

    const std::string expectedAccessors =
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"},"
        "{\"bufferView\":2,\"componentType\":5121,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":4,\"componentType\":5126,\"count\":2,\"type\":\"MAT4\"}]";

    const std::string expectedPrimitive =
        "\"attributes\":{\"POSITION\":0,\"JOINTS_0\":2,\"WEIGHTS_0\":3},\"indices\":1";
    const std::string expectedBufferLength =
        "\"buffers\":[{\"byteLength\":" +
        std::to_string(fixture.bufferByteLength) + "}]";

    return compact.find(expectedBufferViews) != std::string::npos &&
        compact.find(expectedAccessors) != std::string::npos &&
        compact.find(expectedPrimitive) != std::string::npos &&
        compact.find(expectedBufferLength) != std::string::npos;
}

inline std::uint32_t readU32LE(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1]) << 8u) |
        (static_cast<std::uint32_t>(bytes[offset + 2]) << 16u) |
        (static_cast<std::uint32_t>(bytes[offset + 3]) << 24u);
}

inline float readFloatLE(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return std::bit_cast<float>(readU32LE(bytes, offset));
}

inline glm::dvec3 readSerializedPosition(const SkinBindingFixture& fixture, std::size_t vertexIndex) {
    const std::size_t offset = fixture.binChunkDataOffset + fixture.positionsOffset +
        vertexIndex * 3u * sizeof(float);
    return glm::dvec3(
        readFloatLE(fixture.glb, offset),
        readFloatLE(fixture.glb, offset + sizeof(float)),
        readFloatLE(fixture.glb, offset + 2u * sizeof(float)));
}

inline std::array<std::uint8_t, 4> readSerializedJointIndices(
    const SkinBindingFixture& fixture, std::size_t vertexIndex) {
    const std::size_t offset = fixture.binChunkDataOffset + fixture.jointsOffset +
        vertexIndex * 4u;
    return {fixture.glb[offset], fixture.glb[offset + 1],
            fixture.glb[offset + 2], fixture.glb[offset + 3]};
}

inline std::array<double, 4> readSerializedWeights(
    const SkinBindingFixture& fixture, std::size_t vertexIndex) {
    const std::size_t offset = fixture.binChunkDataOffset + fixture.weightsOffset +
        vertexIndex * 4u * sizeof(float);
    return {
        static_cast<double>(readFloatLE(fixture.glb, offset)),
        static_cast<double>(readFloatLE(fixture.glb, offset + sizeof(float))),
        static_cast<double>(readFloatLE(fixture.glb, offset + 2u * sizeof(float))),
        static_cast<double>(readFloatLE(fixture.glb, offset + 3u * sizeof(float)))
    };
}

inline glm::dmat4 readSerializedInverseBindMatrix(const SkinBindingFixture& fixture,
                                                   std::size_t matrixIndex) {
    glm::dmat4 result(1.0);
    const std::size_t matrixOffset = fixture.binChunkDataOffset +
        fixture.inverseBindMatricesOffset + matrixIndex * 16u * sizeof(float);
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            const std::size_t offset = matrixOffset +
                (static_cast<std::size_t>(column) * 4u + static_cast<std::size_t>(row)) * sizeof(float);
            result[column][row] = static_cast<double>(readFloatLE(fixture.glb, offset));
        }
    }
    return result;
}

inline glm::dvec3 evaluateWorldSpaceLbs(const SkinBindingFixture& fixture,
                                         const std::array<glm::dmat4, 2>& internalJointGlobals,
                                         const std::array<std::uint32_t, 2>& sourceOrdinalToInternalJoint,
                                         const glm::dvec3& position,
                                         const std::array<double, 2>& sourceOrdinalWeights) {
    glm::dvec4 result(0.0);
    for (std::size_t sourceOrdinal = 0; sourceOrdinal < 2; ++sourceOrdinal) {
        const std::uint32_t internalJoint = sourceOrdinalToInternalJoint[sourceOrdinal];
        const glm::dmat4 inverseBind = readSerializedInverseBindMatrix(fixture, sourceOrdinal);
        const glm::dmat4 palette = internalJointGlobals[internalJoint] * inverseBind;
        result += sourceOrdinalWeights[sourceOrdinal] * (palette * glm::dvec4(position, 1.0));
    }
    return glm::dvec3(result);
}

inline glm::dvec3 evaluateMeshLocalThenWorldLbs(const SkinBindingFixture& fixture,
                                                const std::array<glm::dmat4, 2>& internalJointGlobals,
                                                const std::array<std::uint32_t, 2>& sourceOrdinalToInternalJoint,
                                                const glm::dmat4& meshGlobal,
                                                const glm::dvec3& position,
                                                const std::array<double, 2>& sourceOrdinalWeights) {
    glm::dvec4 meshLocalResult(0.0);
    for (std::size_t sourceOrdinal = 0; sourceOrdinal < 2; ++sourceOrdinal) {
        const std::uint32_t internalJoint = sourceOrdinalToInternalJoint[sourceOrdinal];
        const glm::dmat4 inverseBind = readSerializedInverseBindMatrix(fixture, sourceOrdinal);
        const glm::dmat4 meshLocalPalette =
            glm::inverse(meshGlobal) * internalJointGlobals[internalJoint] * inverseBind;
        meshLocalResult += sourceOrdinalWeights[sourceOrdinal] *
            (meshLocalPalette * glm::dvec4(position, 1.0));
    }
    return glm::dvec3(meshGlobal * meshLocalResult);
}

} // namespace uvw::import::test
