# UVW 阶段 A — 第三轮定点验证报告 (`PHASE_A_DIAGNOSTIC_03.md`)

- **验证时间**：2026-12-05 (UTC+8)
- **目标分支**：`feature/mpfb2-glb-morph-import`
- **基线 Commit SHA**：`8e19c21c37f718707527ce3678a7729ee4ff36c5`（`Correct remaining GLB fixture accessor mappings`）
- **Worktree**：`K:\UVW_worktrees\mpfb2-glb-preview`（干净 fast-forward 更新，未修改任何源码）

---

## 一、GLB 测试夹具验证（`uvw_avatar_import_tests.exe "[glb]"`）

- **构建命令**：`cmake --build J:/uvw_build/mpfb2_preview_rel --target uvw_avatar_import_tests`（退出码 `0`）
- **运行命令**：`J:\uvw_build\mpfb2_preview_rel\avatar_import\uvw_avatar_import_tests.exe "[glb]" -s`
- **实际退出码**：**`42`**（`10 assertions`: **`9 passed`**, **`1 failed`**）

### 逐项检查结果
| 检查项 | 状态 | 实测详情 |
| :--- | :--- | :--- |
| `JOINTS_0`/`WEIGHTS_0` & `JOINTS_1`/`WEIGHTS_1` | **PASS** | 第 435–437 行全部通过：`vertexInfluences(0).size() == 2`，归一化权重 `0.749265432f` 与 `0.250734597f`（均在 `0.7493 ± 0.002`、`0.2507 ± 0.002` 容差内）。 |
| `inverseBindMatrices` (15 个矩阵) | **FAIL** | 第 438 行失败：`REQUIRE( res.asset->skinning[0].inverseBindMatrices.size() == 15 )` 展开为 `0 == 15`。 |
| `TEXCOORD_1` / `TEXCOORD_2` | **未到达** | 因第 438 行失败提前中止，第 452–458 行断言未执行。 |
| Base `NORMAL` / `TANGENT` | **未到达** | 第 448–451 行断言未执行（但 `res.success == true` 表明已导入基础属性）。 |
| Morph `POSITION` / `NORMAL` / `TANGENT` | **未到达** | 第 459–466 行断言未执行。 |
| `AvatarAssetValidator` | **未到达** | 第 482 行断言未执行。 |

- **第 438 行失败精确定位**（`source/avatar_import/tests/AvatarImportTests.cpp:368, 399`）：
  - 第 368 行定义了 IBM accessor：`{"bufferView": 11, "componentType": 5126, "count": 15, "type": "MAT4"}`，该项在 `accessors` 数组中的实际索引为 **`10`**。
  - 第 399 行 `"skins"` 仍写了 `"inverseBindMatrices": 11`，指向了 `accessors[11]`（`VEC2` 的 `uv1`），因类型不是 `MAT4` 被 `GlbVrmImporter` 忽略，导致 `inverseBindMatrices.size() == 0`。

---

## 二、SkinPackage UV 设计核查（只审查，未修改源码）

### 2.1 现有代码结构核查
- `SkinZoneSpec`（`source/avatar_runtime/include/uvw/runtime/avatar/SkinPackage.hpp:12-19`）仅包含 `baseColorUri`、`normalUri`、`metallicRoughnessUri` 及对应 `sha256`，**无 `texCoordSet` 字段**。
- `RuntimeSkinOverride`（`source/avatar_runtime/include/uvw/runtime/avatar/RuntimeAppearanceState.hpp:24-37`）直接持有 `std::optional<uvw::asset::ResourceRef> baseColorTexture`（`ResourceRef` 不含 `texCoordSet`，与 `MaterialData::baseColorTexture` 使用的 `TextureBinding` 不同）。
- `MpFb2Preview.cpp:186` 在命中 `SkinOverride` 时硬编码 `texCoordSet = 0;`。

### 2.2 建议的 JSON 结构与兼容升级策略
1. **向后兼容 `uvw-skin-override-v1` 的 JSON 扩展**：在每个 Zone（`HeadSkin` / `BodySkin`）内增加**可选字段** `"texCoordSet"`（整数 `0 | 1 | 2`）：
   ```json
   {
     "format": "uvw-skin-override-v1",
     "layout": "head-body-split",
     "skinId": "uvw-female-photo-v1",
     "targetTopology": "uvw.mpfb2.base.v1",
     "zones": {
       "HeadSkin": {
         "baseColorUri": "head_albedo.png",
         "texCoordSet": 1
       },
       "BodySkin": {
         "baseColorUri": "body_albedo.png",
         "texCoordSet": 2
       }
     }
   }
   ```
2. **兼容策略**：
   - **MakeHuman 原始 UV0 皮肤**：将 `"layout": "makehuman-uv0"` 与 `"texCoordSet": 0` 写入 Zone；或对于未写 `"texCoordSet"` 的旧版 `uvw-skin-override-v1` 文件，当 `layout` 为旧版/未指定时回退为 `0`（或继承材质自身的 `material->baseColorTexture.texCoordSet`）。
   - **UVW HeadSkin UV1 / BodySkin UV2**：在 Zone 中显式声明 `"texCoordSet": 1` 与 `"texCoordSet": 2`。
3. **Runtime 与 Viewer 边界**：
   - 在 `SkinZoneSpec` 与 `RuntimeSkinOverride` 中新增 `std::optional<std::uint32_t> texCoordSet;`（`applySkinPackage` 透传，`exportSkinPackageFromInstance` 写回）。
   - `MpFb2Preview.cpp:186` 不再硬编码 `0`，改为：
     `texCoordSet = skinOverride->texCoordSet.value_or(material ? material->baseColorTexture.texCoordSet : 0);`
4. **消除歧义规则**：
   - `applySkinPackage()` 与 Viewer 渲染前校验目标 `MeshData` 是否确实存在对应长度的 `TEXCOORD_<texCoordSet>`；同一材质槽在同一 `AvatarInstance` 上同一时刻仅允许一条 `RuntimeSkinOverride` 生效（后者替换前者并自带明确 `texCoordSet`），从而避免不同 SkinPackage 的 UV 规则冲突。

---

## 三、服装穿插问题研究（MakeHuman `.mhclo` 与 Body Mask）

1. **`.mhclo` 顶点绑定与 Refit 机制**：
   - MakeHuman `.mhclo` 为每个服装顶点记录身体网格上的 **3 个顶点索引 `(v0, v1, v2)`**、对应的**重心权重 `(w0, w1, w2)`**（`w0 + w1 + w2 = 1`），以及相对身体三角形平面的**偏移向量 `(dx, dy, dz)`**。
   - **Garment Refit 计算**：当身体发生 Morph 变形后，身体三角形三顶点更新为 `P_b0', P_b1', P_b2'`，服装顶点直接按重心插值加偏移重算：`P_cloth' = w0*P_b0' + w1*P_b1' + w2*P_b2' + offset`（配合局部尺度/法线缩放）。
2. **导入阶段生成 UVW 原生服装绑定数据**：
   - 可行。可在 `avatar_asset` / `avatar_import` 规划轻量 `GarmentBindingData`（存每个服装顶点的身体三角面索引/三顶点索引、重心权重及偏移），或利用该绑定在导入/加载阶段将身体 `MorphTargets`（同源 `morphId` 参数）自动重投影烘焙到服装顶点增量上，使服装与身体共享同一组 `RuntimeMorphState` 参数。
3. **Body Mask 机制与生命周期**：
   - Body Mask 可表达为“被服装遮挡的身体三角形位图（Triangle Bitmask）”或“按服装材质/UV 区域索引的遮罩贴图”。
   - **归属与切换**：Body Mask 应作为**服装资产（Clothing Item）的元数据**随服装定义，而在穿脱/换装时由 `AvatarInstance::appearanceState()` 动态合并激活服装的 Mask 并应用于渲染期身体网格剔除，不得写死或污染共享基础人体 `AvatarAsset`。
4. **第二轮有符号距离测量可靠性警示**：
   - 第二轮测量中 `Mesh[0]` 存在 `506` 条开放边界边与 `716/4,236`（`16.9%`）个内向/双层折边面，导致无袖袖笼和底摆附近出现 `maxOut ≈ 0.17m` 的边界极值。
   - **结论**：必须先修正符号距离算法的边界处理与双层折面过滤，**不得将第二轮报告中的 `41.9%` 直接固化为服装穿模验收指标**。
