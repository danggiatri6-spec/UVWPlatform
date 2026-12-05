# Milestone 1D-1.1 — Avatar Asset Data Model 最终边界审查报告 (`MILESTONE_1D_1_1_AUDIT.md`)

**审查范围**：`uvw_avatar_asset`（`MeshData`, `SkinningData`, `MaterialData`, `MorphTargetData`, `LogicalExpression`, `AppearanceData`, `ResourceRef`, `AvatarAssetValidator`）与 `avatar_asset.schema.json`  
**审查结论**：发现并修复了 4 项真实结构缺陷，全部 C++ 与 Python 测试 0 Warning 通过。

---

## 1. 六项审查结论与真实修正

1. **Mesh 与 Skinning 关系**：
   - 每个 Skinned Mesh 拥有独立 `SkinningData`（通过 `meshIndex` 与可选 `resourceId` 绑定），多个 Mesh 共享同一 `DeformSkeleton`；
   - **Static Accessory Mesh** 允许完全不带 `SkinningData`；
   - 顶点数量变化时由 `SkinningData::vertexCount() != MeshData::vertexCount()` 立即拦截失效。
2. **Vertex Attribute Layout（已升级）**：
   - 新增 `texCoords1`（支持 USUV 等第二套 UV）与版本化 `VertexAttributeLayout`（`layoutVersion = 1`，含 `VertexAttributeSemantic`、`VertexAttributeFormat`、`componentCount`、`byteOffset`、`byteStride` 及 `Custom` 扩展槽）；不同 Mesh 可拥有完全不同的顶点属性布局，且不绑定任何 GPU API。
3. **可变数量 Skinning Influence（重大升级）**：
   - **已移除固定 `maxInfluencesPerVertex = 4` 的硬编码打包假设**，重构为 **CSR 变长格式**（`vertexInfluenceOffsets` + `influences`），支持每顶点任意数量骨骼影响（如 6 骨骼/2 骨骼/1 骨骼混用）；
   - 严格校验 `JointIndex`（必须来自 `DeformSkeleton`）、权重非负、`sum == 1.0 ± 1e-3`，并拦截蒙皮网格中的零权重顶点；Runtime CPU/GPU 压缩（如 4-bone uint8）留待未来 Runtime 阶段独立处理。
4. **Morph Target 与 Logical Expression（已解耦）**：
   - `MorphTargetData` 绑定至具体 `meshIndex`（1:1 顶点数与顺序匹配）；
   - 新增 `LogicalExpression`（`expressionId` + `bindings[{morphId, weightMultiplier}]`），支持一个逻辑表情驱动多个 Mesh（如 Head + Teeth）的多个 MorphTarget，不硬编码 ARKit 52。
5. **Material 与 Texture Resource（已补齐校验）**：
   - `MaterialData` 不持有 GPU Texture，仅通过 `TextureRef{resourceId, texCoordSet}` 引用 `AvatarAsset::resources`；支持多 Material 共享同一 Texture、单 Material 引用多张 Texture；
   - **已修复**：`AvatarAssetValidator` 现对 `MeshData::resourceId`、`SkinningData::resourceId` 及 `MaterialData` 5 个纹理槽位执行全量存在性检查，拦截缺失资源引用。
6. **资源所有权与生命周期**：
   - `AvatarAsset` 以值/容器语义独占内部资源数据（无裸指针悬空风险）；`ResourceId` 为稳定逻辑键，支持资产复制与跨引用校验；外部流式/ZIP 读写器留待后续里程碑（Planned）。

---

## 2. 实测验证结果

- **C++20 全量构建**：Clang `23.1.6` `-Wall -Wextra -Wpedantic`，**0 Error, 0 Warning**。
- **`uvw_avatar_core_tests`**：`All tests passed (825 assertions in 11 test cases)`。
- **`uvw_avatar_asset_tests`**：`All tests passed (55 assertions in 9 test cases)`（覆盖全部 11 项审计场景：多 Mesh 共用骨架 + Static Mesh、不同 Attribute Layout、6/2/1 变长 CSR Influences、顶点数不匹配、多 Mesh `LogicalExpression`、共享/缺失纹理资源、失效 `ResourceId`、未知扩展保留、IBM 隔离、`NaN`/`Infinity`）。
- **Python 3.12 Validator**：`Ran 15 tests in 0.220s — OK`。
