#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

using Catch::Matchers::WithinAbs;

namespace {

// Test-only double-precision reference math. Deliberately independent of the
// production BindPose, PoseBuffer, Transform, and skinning helpers.
using Mat4 = glm::dmat4;
using Vec3 = glm::dvec3;
using Vec4 = glm::dvec4;

struct SourceNode {
    int parent = -1;
    Mat4 local{1.0};
};

Mat4 trs(const Vec3& t, const Vec3& axis, double angle, const Vec3& s) {
    Mat4 m(1.0);
    m = glm::translate(m, t);
    if (angle != 0.0) {
        m = glm::rotate(m, angle, glm::normalize(axis));
    }
    return glm::scale(m, s);
}

std::vector<Mat4> evaluateGlobals(const std::vector<SourceNode>& nodes) {
    std::vector<Mat4> globals;
    globals.reserve(nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const int parent = nodes[i].parent;
        REQUIRE(parent < static_cast<int>(i));
        globals.push_back(parent < 0 ? nodes[i].local
                                     : globals[static_cast<std::size_t>(parent)] * nodes[i].local);
    }
    return globals;
}

struct Influence {
    std::array<unsigned, 2> sourceOrdinals{};
    std::array<double, 2> weights{};
};

Vec3 skinWithMeshLocalPalette(
    const Vec3& position,
    const Influence& influence,
    const std::array<Mat4, 2>& sourceJointGlobals,
    const std::array<Mat4, 2>& inverseBindBySourceOrdinal,
    const Mat4& meshNodeGlobal) {
    const Mat4 inverseMesh = glm::inverse(meshNodeGlobal);
    Vec4 result(0.0);
    for (std::size_t i = 0; i < influence.weights.size(); ++i) {
        const unsigned ordinal = influence.sourceOrdinals[i];
        const Mat4 palette = inverseMesh * sourceJointGlobals[ordinal] *
                             inverseBindBySourceOrdinal[ordinal];
        result += influence.weights[i] * (palette * Vec4(position, 1.0));
    }
    return Vec3(meshNodeGlobal * result);
}

Vec3 skinWithWorldPalette(
    const Vec3& position,
    const Influence& influence,
    const std::array<Mat4, 2>& sourceJointGlobals,
    const std::array<Mat4, 2>& inverseBindBySourceOrdinal) {
    Vec4 result(0.0);
    for (std::size_t i = 0; i < influence.weights.size(); ++i) {
        const unsigned ordinal = influence.sourceOrdinals[i];
        const Mat4 worldPalette = sourceJointGlobals[ordinal] *
                                  inverseBindBySourceOrdinal[ordinal];
        result += influence.weights[i] * (worldPalette * Vec4(position, 1.0));
    }
    return Vec3(result);
}

void requireVecNear(const Vec3& actual, const Vec3& expected, double epsilon = 1e-9) {
    REQUIRE_THAT(actual.x, WithinAbs(expected.x, epsilon));
    REQUIRE_THAT(actual.y, WithinAbs(expected.y, epsilon));
    REQUIRE_THAT(actual.z, WithinAbs(expected.z, epsilon));
}

void requireIdentity(const Mat4& matrix, double epsilon = 1e-9) {
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            REQUIRE_THAT(matrix[column][row],
                         WithinAbs(column == row ? 1.0 : 0.0, epsilon));
        }
    }
}

struct Fixture {
    std::vector<SourceNode> nodes{
        {-1, Mat4(1.0)},
        {0, trs(Vec3(1.0, 0.0, 0.0), Vec3(0.0, 0.0, 1.0), 0.0, Vec3(1.0))},
        {1, trs(Vec3(0.0, 1.0, 0.0), Vec3(0.0, 0.0, 1.0),
                glm::radians(30.0), Vec3(1.0, 2.0, 1.0))},
        {2, trs(Vec3(0.0, 0.0, 1.0), Vec3(0.0, 0.0, 1.0), 0.0, Vec3(1.0))},
        {0, trs(Vec3(2.0, 0.0, 0.0), Vec3(0.0, 1.0, 0.0),
                glm::half_pi<double>(), Vec3(2.0, 1.0, 0.5))},
        {0, trs(Vec3(-3.0, 0.0, 1.0), Vec3(0.0, 0.0, 1.0),
                glm::radians(20.0), Vec3(1.0, 1.5, 1.0))}
    };

    // glTF Skin.joints order is [source Node 3, source Node 1].
    // The internal deform-joint order in this fixture is [Node 1, Node 3].
    // Thus source ordinal -> internal record is [1, 0], not identity.
    const std::array<unsigned, 2> sourceJointNodes{3u, 1u};
    const std::array<unsigned, 2> sourceOrdinalToInternal{1u, 0u};

    std::vector<Mat4> bindGlobals = evaluateGlobals(nodes);
    std::array<Mat4, 2> inverseBindBySourceOrdinal{
        glm::inverse(bindGlobals[sourceJointNodes[0]]) * bindGlobals[4],
        glm::inverse(bindGlobals[sourceJointNodes[1]]) * bindGlobals[4]
    };

    std::array<Influence, 3> vertices{{
        Influence{{0u, 1u}, {0.35, 0.65}},
        Influence{{1u, 0u}, {0.20, 0.80}},
        Influence{{0u, 1u}, {0.75, 0.25}}
    }};

    std::array<Mat4, 2> sourceOrderedJointGlobals(const std::vector<Mat4>& nodeGlobals) const {
        // Internal deform-joint records are stored [Node 1, Node 3].
        const std::array<Mat4, 2> internalJointGlobals{nodeGlobals[1], nodeGlobals[3]};
        return {
            internalJointGlobals[sourceOrdinalToInternal[0]],
            internalJointGlobals[sourceOrdinalToInternal[1]]
        };
    }
    std::array<Vec3, 3> positions{{
        Vec3(0.13, -0.27, 0.41),
        Vec3(1.17, 0.23, -0.19),
        Vec3(-0.31, 0.89, 0.57)
    }};
};

} // namespace

TEST_CASE("SkinBinding CPU oracle: non-identity reference Mesh Node has identity bind palette",
          "[skinbinding][oracle][sb01][sb07]") {
    const Fixture fixture;
    const auto& g = fixture.bindGlobals;
    const Mat4 inverseMesh = glm::inverse(g[4]);

    const auto sourceOrderedJoints = fixture.sourceOrderedJointGlobals(g);
    for (std::size_t ordinal = 0; ordinal < fixture.sourceJointNodes.size(); ++ordinal) {
        const Mat4 localPalette =
            inverseMesh * sourceOrderedJoints[ordinal] *
            fixture.inverseBindBySourceOrdinal[ordinal];
        requireIdentity(localPalette);
    }

    for (std::size_t vertex = 0; vertex < fixture.positions.size(); ++vertex) {
        const Vec3 actual = skinWithMeshLocalPalette(
            fixture.positions[vertex], fixture.vertices[vertex],
            sourceOrderedJoints,
            fixture.inverseBindBySourceOrdinal, g[4]);
        requireVecNear(actual, Vec3(g[4] * Vec4(fixture.positions[vertex], 1.0)));
    }
}

TEST_CASE("SkinBinding CPU oracle: shared Skin on distinct Mesh Nodes cancels each Mesh Node transform",
          "[skinbinding][oracle][sb02]") {
    Fixture fixture;
    auto animatedNodes = fixture.nodes;
    // Animate the root joint. The child joint global must retain the ordinary
    // HelperTransform node's translation, rotation, and non-uniform scale.
    animatedNodes[1].local =
        trs(Vec3(1.0, 0.0, 0.0), Vec3(0.0, 1.0, 0.0), 0.43, Vec3(1.0));
    const auto animatedGlobals = evaluateGlobals(animatedNodes);
    const auto jointGlobals = fixture.sourceOrderedJointGlobals(animatedGlobals);

    bool observedDifferentLocalPalettes = false;
    for (std::size_t vertex = 0; vertex < fixture.positions.size(); ++vertex) {
        const Vec3 expected = skinWithWorldPalette(
            fixture.positions[vertex], fixture.vertices[vertex],
            jointGlobals, fixture.inverseBindBySourceOrdinal);
        const Vec3 fromReferenceNode = skinWithMeshLocalPalette(
            fixture.positions[vertex], fixture.vertices[vertex],
            jointGlobals, fixture.inverseBindBySourceOrdinal, animatedGlobals[4]);
        const Vec3 fromReusedNode = skinWithMeshLocalPalette(
            fixture.positions[vertex], fixture.vertices[vertex],
            jointGlobals, fixture.inverseBindBySourceOrdinal, animatedGlobals[5]);

        requireVecNear(fromReferenceNode, expected);
        requireVecNear(fromReusedNode, expected);
        requireVecNear(fromReferenceNode, fromReusedNode);
    }

    const Mat4 referenceLocal =
        glm::inverse(animatedGlobals[4]) * jointGlobals[0] *
        fixture.inverseBindBySourceOrdinal[0];
    const Mat4 reusedLocal =
        glm::inverse(animatedGlobals[5]) * jointGlobals[0] *
        fixture.inverseBindBySourceOrdinal[0];
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            if (std::abs(referenceLocal[column][row] - reusedLocal[column][row]) > 1e-6) {
                observedDifferentLocalPalettes = true;
            }
        }
    }
    REQUIRE(observedDifferentLocalPalettes);
}

TEST_CASE("SkinBinding CPU oracle: source Skin ordinals map explicitly to internal joint records",
          "[skinbinding][oracle][sb03]") {
    const Fixture fixture;
    const auto sourceOrdered = fixture.sourceOrderedJointGlobals(fixture.bindGlobals);
    requireVecNear(Vec3(sourceOrdered[0][3]), Vec3(fixture.bindGlobals[3][3]));
    requireVecNear(Vec3(sourceOrdered[1][3]), Vec3(fixture.bindGlobals[1][3]));
    REQUIRE(fixture.sourceJointNodes[0] == 3u);
    REQUIRE(fixture.sourceJointNodes[1] == 1u);
    REQUIRE(fixture.sourceOrdinalToInternal[0] == 1u);
    REQUIRE(fixture.sourceOrdinalToInternal[1] == 0u);

    // The IBM remains paired with source Skin ordinal, regardless of internal
    // skeleton storage order. Verify the mapping is a permutation, not identity.
    REQUIRE(fixture.sourceOrdinalToInternal[0] != 0u);
    REQUIRE(fixture.sourceOrdinalToInternal[1] != 1u);
    REQUIRE(fixture.inverseBindBySourceOrdinal.size() == 2);
}

TEST_CASE("SkinBinding CPU oracle: non-joint intermediary transform participates in joint globals",
          "[skinbinding][oracle][sb04]") {
    const Fixture fixture;
    const auto& globals = fixture.bindGlobals;

    const Mat4 expectedChildGlobal =
        globals[1] * fixture.nodes[2].local * fixture.nodes[3].local;
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            REQUIRE_THAT(globals[3][column][row],
                         WithinAbs(expectedChildGlobal[column][row], 1e-12));
        }
    }

    const Mat4 incorrectlyDroppedHelper = globals[1] * fixture.nodes[3].local;
    bool helperHasObservableEffect = false;
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            if (std::abs(globals[3][column][row] -
                         incorrectlyDroppedHelper[column][row]) > 1e-6) {
                helperHasObservableEffect = true;
            }
        }
    }
    REQUIRE(helperHasObservableEffect);
}
