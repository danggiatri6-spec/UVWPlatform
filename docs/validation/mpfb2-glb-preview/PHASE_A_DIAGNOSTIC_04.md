# UVW 阶段 A — 第四轮定点修复与验证报告 (`PHASE_A_DIAGNOSTIC_04.md`)

- **验证时间**：2026-12-05 (UTC+8)
- **目标分支**：`feature/mpfb2-glb-morph-import`
- **修复前基线 Commit**：`8e19c21c37f718707527ce3678a7729ee4ff36c5`
- **Worktree**：`K:\UVW_worktrees\mpfb2-glb-preview`

---

## 1. 修改文件与原因

- **修改文件**：`source/avatar_import/tests/AvatarImportTests.cpp`（第 399 行，+1/-1 行，仅测试夹具，未修改生产导入器）
- **修改内容**：将 `"skins"` 中的 `"inverseBindMatrices": 11` 修正为 `"inverseBindMatrices": 10`。
- **原因**：该合成 GLB fixture 的 `accessors[10]` 才是 `MAT4`（15 个 `inverseBindMatrices`），`accessors[11]` 为 `VEC2`（`uv1`），此前错位导致 IBM 未被导入。

---

## 2. GLB 专项测试结果（合成 Fixture）

- **构建命令**：`cmake --build J:/uvw_build/mpfb2_preview_rel --target uvw_avatar_import_tests`（退出码 **`0`**）
- **测试命令**：`J:\uvw_build\mpfb2_preview_rel\avatar_import\uvw_avatar_import_tests.exe "[glb]"`
- **实际退出码**：**`0`**（`All tests passed (55 assertions in 1 test case)`）

| 专项检查项 | 对应断言位置 | 结果 |
| :--- | :--- | :--- |
| `JOINTS_0`/`WEIGHTS_0` & `JOINTS_1`/`WEIGHTS_1` | `AvatarImportTests.cpp:435-437` | **PASS**（每顶点 2 个影响权重：`0.7493 ± 0.002`、`0.2507 ± 0.002`） |
| `15` 个 `inverseBindMatrices` | `AvatarImportTests.cpp:438-441` | **PASS**（`skinning[0].inverseBindMatrices.size() == 15`，`bindPose.inverseBindMatrix(0)[3][0] == -0.25f`） |
| `TEXCOORD_1` / `TEXCOORD_2` | `AvatarImportTests.cpp:452-458` | **PASS**（`texCoords1.size() == 3`，`texCoords2.size() == 3`，数值精确匹配） |
| Base `NORMAL` / `TANGENT` | `AvatarImportTests.cpp:448-451` | **PASS**（`normals[0].z == 1.0f`，`tangents[0].x == 1.0f`） |
| Morph `POSITION` / `NORMAL` / `TANGENT` | `AvatarImportTests.cpp:459-468` | **PASS**（`morphId == "Body::TestSmile::0"`，位置/法线/切线增量及 `node.weights` 覆盖 `0.75f` 均通过） |
| `AvatarAssetValidator` & `AvatarInstance` | `AvatarImportTests.cpp:482-485` | **PASS**（`validate().valid == true`，`inst.isReady() == true`） |

---

## 3. 真实 MPFB2 GLB 检查结果（独立实测，不与合成 Fixture 相互替代）

测试资产：`K:\UVW\experiments\makehuman_uv_poc\glb\uvw_female_head_body_mat.glb`

- **Mesh / Material / Texture 导入**：
  - `Resources = 7`（`glb.image.0`–`glb.image.6`，均为 `image/png`，大小 `15,953`–`5,744,103` 字节）
  - `Materials = 3`：
    - `Material[0]`：`MPFB_Female_Base.female_casualsuit01`（`Clothing`，`texId=glb.image.1`，`uvSet=0`）
    - `Material[1]`：`HeadMat`（`HeadSkin`，`texId=glb.image.3`，`uvSet=1`）
    - `Material[2]`：`BodyMat`（`BodySkin`，`texId=glb.image.6`，`uvSet=2`）
  - `Meshes = 3`（`Mesh[0]` `female_casualsuit01` `2,377` 顶点、`Mesh[1]` `base` `6,121` 顶点、`Mesh[2]` `base` `15,991` 顶点）
- **IBM 与 Joint 映射**：
  - `deformSkeleton.jointCount() = 53`，`bindPose.inverseBindMatrices().size() = 53`；`Skinning[0..2]` 各自包含 `53` 个 IBM。
  - `MappedJoints = 52 / 53`（仅 `Joint[0] Root` 未映射，其余 52 根解剖骨骼全部绑定到 Canonical BoneID）。
- **Head/Body UV 通道**：
  - `Mesh[1]`（`HeadMat`）与 `Mesh[2]`（`BodyMat`）均完整保留 `TEXCOORD_0/1/2`（数量与顶点数一致）；`HeadMat` 使用 `uvSet=1`、`BodyMat` 使用 `uvSet=2`。
- **Morph Targets**：
  - 共导入 `12` 个 Morph Targets（`Mesh[1]` 6 个、`Mesh[2]` 6 个、`Mesh[0]` 0 个；`defaultWeight = 0.1650`；另 2 个无 `POSITION` 增量的 `$md-universal-*` 被过滤）。
- **多组权重**：
  - `Skinning[0..2]` 全部存在 `infRange = [1..4]` 影响权重（真实资产中每顶点最多 4 骨骼，本次未另行构造双 `JOINTS_0`+`JOINTS_1` 8 权重真实 GLB）。
- **`AvatarAssetValidator`**：`valid = 1`，`Errors = 0`。

---

## 4. 尚未验证的项目

1. 本轮未运行 Debug/Release 全量构建及全部 7 个 CTest 目标（按定点任务范围仅构建并运行了 `uvw_avatar_import_tests [glb]`）。
2. `uvw_v0_viewer` 尚未针对 `SkinPackage` 自定义 `texCoordSet` 或服装 `Body Mask` 进行端到端视觉渲染回归。

---

## 5. 下一阶段设计建议（只设计，不实现）

1. **`SkinPackage` `texCoordSet` JSON 兼容策略**：
   - 在 `uvw-skin-override-v1` 每个 Zone 中增加可选字段 `"texCoordSet": 0 | 1 | 2`；省略时按 `layout` 兼容（`makehuman-uv0` 回退 `0`，或继承目标材质原始 `material->baseColorTexture.texCoordSet`）。
   - `RuntimeSkinOverride` 增加 `std::optional<std::uint32_t> texCoordSet;`，渲染器优先读取该字段而非硬编码 `0`。
2. **`GarmentBindingData` 数据结构**：
   - 在 `avatar_asset` 预留只读绑定结构：按服装顶点顺序存储 `(bodyMeshIndex, bodyVert0, bodyVert1, bodyVert2, weight0, weight1, weight2, offsetVec3)`，不污染 `MeshData` 与 `SkinningData`。
3. **`.mhclo` 局部偏移与 Morph Refit 规则**：
   - 当身体 `RuntimeMorphState` 变化时，由 `AvatarInstance`（或离线预烘焙）按身体三角形新顶点位置通过重心插值加局部缩放偏移重算服装顶点 `P_cloth'`，使服装与身体共享同一组体型参数。
4. **Body Mask 与身体拓扑版本的关联**：
   - Body Mask（被遮挡身体三角形/顶点位图）必须绑定 `targetTopologyId`（如 `uvw.mpfb2.base.v1`）与拓扑校验和/顶点数；拓扑版本不匹配时拒绝应用该 Mask，避免误隐藏错误身体面片。
5. **多件服装同时穿着时 Mask 的合并与撤销规则**：
   - Mask 归属服装资产元数据；`RuntimeAppearanceState` 维护每件已穿戴服装的独立 Mask，最终生效的身体隐藏掩码为所有可见服装 Mask 的**按位或（Bitwise OR）**；脱下其中一件服装时仅移除该件贡献并重新 OR 其余可见服装的 Mask，绝不修改共享 `AvatarAsset`。
