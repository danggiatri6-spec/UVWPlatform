    const std::size_t jntOffset = bin.size();
    appendBytes(joints, sizeof(joints));

    const std::uint16_t weights[12] = {32768,32767,0,0, 65535,0,0,0, 65535,0,0,0};
    const std::size_t wgtOffset = bin.size();
    appendBytes(weights, sizeof(weights));

    const std::uint8_t texCoords[6] = {0,255, 128,64, 255,0};
    const std::size_t uvOffset = bin.size();
    appendBytes(texCoords, sizeof(texCoords));

    // Valid FLOAT MAT4 inverse-bind matrices for the 15-node translation-only
    // skeleton. The reference Mesh Node is identity, so IBM = inverse(G_joint).
    while (bin.size() % 4 != 0) bin.push_back(0);
    const std::size_t ibmOffset = bin.size();
    const float jointGlobalTranslations[15][3] = {
        { 0.0f, 1.0f, 0.0f}, { 0.0f, 1.2f, 0.0f}, { 0.0f, 1.6f, 0.0f},
        { 0.2f, 1.5f, 0.0f}, { 0.5f, 1.5f, 0.0f}, { 0.75f, 1.5f, 0.0f},
        {-0.2f, 1.5f, 0.0f}, {-0.5f, 1.5f, 0.0f}, {-0.75f, 1.5f, 0.0f},
        { 0.1f, 0.95f, 0.0f}, { 0.1f, 0.5f, 0.0f}, { 0.1f, 0.05f, 0.0f},
        {-0.1f, 0.95f, 0.0f}, {-0.1f, 0.5f, 0.0f}, {-0.1f, 0.05f, 0.0f}
    };
    float inverseBindMatrices[15][16]{};
    for (std::size_t joint = 0; joint < 15; ++joint) {
        float* matrix = inverseBindMatrices[joint];
        matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
        matrix[12] = -jointGlobalTranslations[joint][0];
        matrix[13] = -jointGlobalTranslations[joint][1];
        matrix[14] = -jointGlobalTranslations[joint][2];
    }
    appendBytes(inverseBindMatrices, sizeof(inverseBindMatrices));

    const std::size_t bufferByteLength = bin.size();
    while (bin.size() % 4 != 0) bin.push_back(0); // GLB BIN chunk padding is not part of buffer.byteLength.

    std::string json = R"({
      "asset": {"version": "2.0"},
      "extensions": {"VRM": {"exporterVersion": "unit-test"}},
      "buffers": [{"byteLength": )" + std::to_string(bufferByteLength) + R"(}],
      "bufferViews": [
        {"buffer": 0, "byteOffset": )" + std::to_string(posOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(idxOffset) + R"(, "byteLength": 6},
        {"buffer": 0, "byteOffset": )" + std::to_string(jntOffset) + R"(, "byteLength": 12},
        {"buffer": 0, "byteOffset": )" + std::to_string(wgtOffset) + R"(, "byteLength": 24},
        {"buffer": 0, "byteOffset": )" + std::to_string(uvOffset) + R"(, "byteLength": 6},
        {"buffer": 0, "byteOffset": )" + std::to_string(ibmOffset) + R"(, "byteLength": 960}
      ],
      "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 1, "componentType": 5123, "count": 3, "type": "SCALAR"},
        {"bufferView": 2, "componentType": 5121, "count": 3, "type": "VEC4"},
        {"bufferView": 3, "componentType": 5123, "normalized": true, "count": 3, "type": "VEC4"},
        {"bufferView": 4, "componentType": 5121, "normalized": true, "count": 3, "type": "VEC2"},
        {"bufferView": 5, "componentType": 5126, "count": 15, "type": "MAT4"}
      ],
      "materials": [{"name": "VrmBody", "pbrMetallicRoughness": {"baseColorFactor": [1,1,1,1]}}],
      "meshes": [{"name": "Body", "primitives": [{"attributes": {"POSITION": 0, "JOINTS_0": 2, "WEIGHTS_0": 3, "TEXCOORD_0": 4}, "indices": 1, "material": 0}]}],
      "nodes": [
        {"name": "Hips", "translation": [0, 1, 0], "children": [1, 9, 12]},
        {"name": "Spine", "translation": [0, 0.2, 0], "children": [2, 3, 6]},
        {"name": "Head", "translation": [0, 0.4, 0]},
        {"name": "LeftUpperArm", "translation": [0.2, 0.3, 0], "children": [4]},
        {"name": "LeftLowerArm", "translation": [0.3, 0, 0], "children": [5]},
        {"name": "LeftHand", "translation": [0.25, 0, 0]},
        {"name": "RightUpperArm", "translation": [-0.2, 0.3, 0], "children": [7]},
        {"name": "RightLowerArm", "translation": [-0.3, 0, 0], "children": [8]},
        {"name": "RightHand", "translation": [-0.25, 0, 0]},
        {"name": "LeftUpperLeg", "translation": [0.1, -0.05, 0], "children": [10]},
        {"name": "LeftLowerLeg", "translation": [0, -0.45, 0], "children": [11]},
        {"name": "LeftFoot", "translation": [0, -0.45, 0]},
        {"name": "RightUpperLeg", "translation": [-0.1, -0.05, 0], "children": [13]},
        {"name": "RightLowerLeg", "translation": [0, -0.45, 0], "children": [14]},
        {"name": "RightFoot", "translation": [0, -0.45, 0]}
      ],
      "skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}]
    })";
    while (json.size() % 4 != 0) json.push_back(' ');

    const std::uint32_t totalLen = 12u + 8u + static_cast<std::uint32_t>(json.size()) + 8u + static_cast<std::uint32_t>(bin.size());
    std::vector<std::uint8_t> glb;
    auto pushU32 = [&](std::uint32_t v) {
        glb.push_back(static_cast<std::uint8_t>(v & 0xFFu));
        glb.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
        glb.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
        glb.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
    };
    pushU32(0x46546C67u); // "glTF"
    pushU32(2u);
    pushU32(totalLen);
    pushU32(static_cast<std::uint32_t>(json.size()));
    pushU32(0x4E4F534Au); // "JSON"
    glb.insert(glb.end(), json.begin(), json.end());
    pushU32(static_cast<std::uint32_t>(bin.size()));
    pushU32(0x004E4942u); // "BIN"
    glb.insert(glb.end(), bin.begin(), bin.end());

    GlbVrmImporter importer(AvatarSourceFormat::VrmBinary);
    const ImportResult res = importer.importFromBytes(glb);
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);
    REQUIRE(res.asset->origin == uvw::asset::AvatarOrigin::ImportedExternal);
    REQUIRE(res.asset->sourceProvenance.sourceFormat == "vrm");
    REQUIRE(res.asset->deformSkeleton.jointCount() == 15);
    REQUIRE(res.asset->skinning.size() == 1);
    REQUIRE(res.asset->meshes[0].texCoords0.size() == 3);
    REQUIRE_THAT(res.asset->meshes[0].texCoords0[0].x, WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords0[0].y, WithinAbs(1.0f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords0[1].x, WithinAbs(128.0f / 255.0f, 1e-5f));
    const auto firstVertexWeights = res.asset->skinning[0].vertexInfluences(0);
    REQUIRE(firstVertexWeights.size() == 2);
    REQUIRE_THAT(firstVertexWeights[0].weight, WithinAbs(32768.0f / 65535.0f, 1e-5f));
    REQUIRE_THAT(firstVertexWeights[1].weight, WithinAbs(32767.0f / 65535.0f, 1e-5f));

    // The accessor must fit inside its own bufferView, even when the BIN chunk
    // contains enough trailing bytes to make the absolute read appear in range.
    auto truncatedBufferViewGlb = glb;
    std::string truncatedJson(
        reinterpret_cast<const char*>(truncatedBufferViewGlb.data() + 20), json.size());
    const std::string firstPositionViewLength = "\"byteLength\": 36";
    const auto lengthPos = truncatedJson.find(firstPositionViewLength);
    REQUIRE(lengthPos != std::string::npos);
    truncatedJson.replace(lengthPos + firstPositionViewLength.size() - 2, 2, " 8");
    std::memcpy(truncatedBufferViewGlb.data() + 20, truncatedJson.data(), truncatedJson.size());
    const ImportResult truncatedViewRes = importer.importFromBytes(truncatedBufferViewGlb);
    REQUIRE_FALSE(truncatedViewRes.success);
    REQUIRE(truncatedViewRes.asset == nullptr);

    // A bufferView must explicitly identify its source buffer.
    auto missingBufferReferenceGlb = glb;
    std::string missingBufferJson(
        reinterpret_cast<const char*>(missingBufferReferenceGlb.data() + 20), json.size());
    const auto bufferReferencePos = missingBufferJson.find("\"buffer\": 0");
    REQUIRE(bufferReferencePos != std::string::npos);
    missingBufferJson.replace(bufferReferencePos, 8, "\"bufxxx\": 0");
    std::memcpy(missingBufferReferenceGlb.data() + 20, missingBufferJson.data(), missingBufferJson.size());
    const ImportResult missingBufferReferenceRes = importer.importFromBytes(missingBufferReferenceGlb);
    REQUIRE_FALSE(missingBufferReferenceRes.success);
    REQUIRE(missingBufferReferenceRes.asset == nullptr);

    // Indices must be within the primitive's vertex range.
    auto outOfRangeIndexGlb = glb;
    const std::size_t binChunkDataOffset = 12 + 8 + json.size() + 8;
    outOfRangeIndexGlb[binChunkDataOffset + idxOffset] = 3;
    outOfRangeIndexGlb[binChunkDataOffset + idxOffset + 1] = 0;
    const ImportResult outOfRangeIndexRes = importer.importFromBytes(outOfRangeIndexGlb);
    REQUIRE_FALSE(outOfRangeIndexRes.success);
    REQUIRE(outOfRangeIndexRes.asset == nullptr);

    // Base attributes not represented by MeshData must fail instead of disappearing.
    auto unsupportedBaseAttributeGlb = glb;
    std::string unsupportedAttributeJson(
        reinterpret_cast<const char*>(unsupportedBaseAttributeGlb.data() + 20), json.size());
    const auto unsupportedUvPos = unsupportedAttributeJson.find("\"TEXCOORD_0\"");
    REQUIRE(unsupportedUvPos != std::string::npos);
    unsupportedAttributeJson.replace(unsupportedUvPos, std::string("\"TEXCOORD_0\"").size(), "\"TANGENT   \"");
    std::memcpy(unsupportedBaseAttributeGlb.data() + 20, unsupportedAttributeJson.data(), unsupportedAttributeJson.size());
    const ImportResult unsupportedBaseAttributeRes = importer.importFromBytes(unsupportedBaseAttributeGlb);
    REQUIRE_FALSE(unsupportedBaseAttributeRes.success);
    REQUIRE(unsupportedBaseAttributeRes.asset == nullptr);

    // Additional numbered influence sets are not silently discarded.
    auto unsupportedAdditionalInfluenceGlb = glb;
    std::string additionalInfluenceJson(
        reinterpret_cast<const char*>(unsupportedAdditionalInfluenceGlb.data() + 20), json.size());
    const std::string texCoordAttribute = "\"TEXCOORD_0\"";
    const auto texCoordAttributePos = additionalInfluenceJson.find(texCoordAttribute);
    REQUIRE(texCoordAttributePos != std::string::npos);
    additionalInfluenceJson.replace(texCoordAttributePos, texCoordAttribute.size(), "\"JOINTS_1  \"");
    std::memcpy(unsupportedAdditionalInfluenceGlb.data() + 20, additionalInfluenceJson.data(), additionalInfluenceJson.size());
    const ImportResult unsupportedAdditionalInfluenceRes = importer.importFromBytes(unsupportedAdditionalInfluenceGlb);
    REQUIRE_FALSE(unsupportedAdditionalInfluenceRes.success);
    REQUIRE(unsupportedAdditionalInfluenceRes.asset == nullptr);

    // A positive-weight JOINTS_0 entry must resolve inside the selected skin.
    auto invalidJointIndexGlb = glb;
    invalidJointIndexGlb[binChunkDataOffset + jntOffset] = 255;
    const ImportResult invalidJointIndexRes = importer.importFromBytes(invalidJointIndexGlb);
    REQUIRE_FALSE(invalidJointIndexRes.success);
    REQUIRE(invalidJointIndexRes.asset == nullptr);

    // POSITION is consumed as three floats per vertex. A different component
    // type must be rejected before any typed read can cross element boundaries.
    auto invalidPositionTypeGlb = glb;
    std::string invalidTypeJson(
        reinterpret_cast<const char*>(invalidPositionTypeGlb.data() + 20), json.size());
    const std::string floatComponentType = "\"componentType\": 5126";
    const auto componentTypePos = invalidTypeJson.find(floatComponentType);
    REQUIRE(componentTypePos != std::string::npos);
    invalidTypeJson.replace(componentTypePos + floatComponentType.size() - 4, 4, "5121");
    std::memcpy(invalidPositionTypeGlb.data() + 20, invalidTypeJson.data(), invalidTypeJson.size());
    const ImportResult invalidPositionTypeRes = importer.importFromBytes(invalidPositionTypeGlb);
    REQUIRE_FALSE(invalidPositionTypeRes.success);
    REQUIRE(invalidPositionTypeRes.asset == nullptr);

    auto rebuildGlbWithJson = [&](std::string modifiedJson) {
        while (modifiedJson.size() % 4 != 0) modifiedJson.push_back(' ');
        std::vector<std::uint8_t> rebuilt;
        const std::uint32_t rebuiltLength = 12u + 8u +
            static_cast<std::uint32_t>(modifiedJson.size()) + 8u +
            static_cast<std::uint32_t>(bin.size());
        auto appendU32 = [&](std::uint32_t value) {
            rebuilt.push_back(static_cast<std::uint8_t>(value & 0xFFu));
            rebuilt.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xFFu));
            rebuilt.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xFFu));
            rebuilt.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xFFu));
        };
        appendU32(0x46546C67u);
        appendU32(2u);
        appendU32(rebuiltLength);
        appendU32(static_cast<std::uint32_t>(modifiedJson.size()));
        appendU32(0x4E4F534Au);
        rebuilt.insert(rebuilt.end(), modifiedJson.begin(), modifiedJson.end());
        appendU32(static_cast<std::uint32_t>(bin.size()));
        appendU32(0x004E4942u);
        rebuilt.insert(rebuilt.end(), bin.begin(), bin.end());
        return rebuilt;
    };

    // Unsupported multi-skin assets must fail instead of silently using skins[0].
    std::string multipleSkinsJson = json;
    const std::string singleSkin = R"("skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}])";
    const auto singleSkinPos = multipleSkinsJson.find(singleSkin);
    REQUIRE(singleSkinPos != std::string::npos);
    multipleSkinsJson.replace(singleSkinPos, singleSkin.size(),
        R"("skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}, {"joints": [0,1,2]}])");
    const auto multipleSkinsGlb = rebuildGlbWithJson(multipleSkinsJson);
    const ImportResult multipleSkinsRes = importer.importFromBytes(multipleSkinsGlb);
    REQUIRE_FALSE(multipleSkinsRes.success);
    REQUIRE(multipleSkinsRes.asset == nullptr);
    REQUIRE(hasDiagnosticCode(multipleSkinsRes, "GLB-SKIN-09"));

    // Duplicate skin joint node indices must be rejected before skeleton construction.
    std::string duplicateJointJson = json;
    const auto jointArrayPos = duplicateJointJson.find(R"("joints": [0,1,2)");
    REQUIRE(jointArrayPos != std::string::npos);
    duplicateJointJson.replace(jointArrayPos, std::string(R"("joints": [0,1,2)").size(),
        R"("joints": [0,0,2)");
    const auto duplicateJointGlb = rebuildGlbWithJson(duplicateJointJson);
    const ImportResult duplicateJointRes = importer.importFromBytes(duplicateJointGlb);
    REQUIRE_FALSE(duplicateJointRes.success);
    REQUIRE(duplicateJointRes.asset == nullptr);
    REQUIRE(hasDiagnosticCode(duplicateJointRes, "GLB-SKIN-14"));

    // Inverse bind matrices must not be silently discarded.
    std::string inverseBindJson = json;
    const auto skinJointsPos = inverseBindJson.find(R"("joints":)");
    REQUIRE(skinJointsPos != std::string::npos);
    inverseBindJson.insert(skinJointsPos, R"("inverseBindMatrices": 5, )");
    const std::string inverseBindLastJointNode =
        R"({"name": "RightFoot", "translation": [0, -0.45, 0]})";
    const auto inverseBindLastJointPos = inverseBindJson.find(inverseBindLastJointNode);
    REQUIRE(inverseBindLastJointPos != std::string::npos);
    inverseBindJson.insert(inverseBindLastJointPos + inverseBindLastJointNode.size(),
        R"(, {"name": "BodyMeshNode", "mesh": 0, "skin": 0})");
    const auto inverseBindGlb = rebuildGlbWithJson(inverseBindJson);
    const ImportResult inverseBindRes = importer.importFromBytes(inverseBindGlb);
    REQUIRE_FALSE(inverseBindRes.success);
    REQUIRE(inverseBindRes.asset == nullptr);
    REQUIRE(hasDiagnosticCode(inverseBindRes, "GLB-SKIN-10"));

    // A valid mesh-bearing node with a Skin binding must fail specifically at
    // the unsupported Node-to-Skin representation boundary.
    std::string nodeSkinJson = json;
    const std::string lastJointNode = R"({"name": "RightFoot", "translation": [0, -0.45, 0]})";
    const auto lastJointPos = nodeSkinJson.find(lastJointNode);
    REQUIRE(lastJointPos != std::string::npos);
    nodeSkinJson.insert(lastJointPos + lastJointNode.size(),
        R"(, {"name": "BodyMeshNode", "mesh": 0, "skin": 0})");
    const auto nodeSkinGlb = rebuildGlbWithJson(nodeSkinJson);
    const ImportResult nodeSkinRes = importer.importFromBytes(nodeSkinGlb);
    REQUIRE_FALSE(nodeSkinRes.success);
    REQUIRE(nodeSkinRes.asset == nullptr);
    REQUIRE(hasDiagnosticCode(nodeSkinRes, "GLB-SKIN-11"));

    // A non-joint intermediary parent must not be dropped from the joint hierarchy.
    std::string intermediaryJson = json;
    const std::string lastJointNode = R"({"name": "RightFoot", "translation": [0, -0.45, 0]})";
    const auto lastJointPos = intermediaryJson.find(lastJointNode);
    REQUIRE(lastJointPos != std::string::npos);
    intermediaryJson.replace(lastJointPos, lastJointNode.size(),
        lastJointNode + R"(, {"name": "HelperNode", "children": [0]})");
    const auto intermediaryNodeGlb = rebuildGlbWithJson(intermediaryJson);
    const ImportResult intermediaryNodeRes = importer.importFromBytes(intermediaryNodeGlb);
    REQUIRE_FALSE(intermediaryNodeRes.success);
    REQUIRE(intermediaryNodeRes.asset == nullptr);
    REQUIRE(hasDiagnosticCode(intermediaryNodeRes, "GLB-SKIN-13"));
