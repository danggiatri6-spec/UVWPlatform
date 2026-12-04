# Overte `IAvatarRenderBackend` 实现设计与 Milestone 2A-2 报告 (`OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md`)

> **分支**：`feature/avatar-render-bridge-core`  
> **严格声明**：本报告基于 `source/avatar_render_bridge/` 与 `reference/overte/` 源码实测分析；未修改 `uvw_avatar_core`/`uvw_avatar_asset`/`uvw_avatar_runtime` 公共接口，未大规模重构 Overte Renderer，未提前锁定 Vulkan。

---

## 一、Milestone 2A-2 构建、错误修复与测试结果

1. **发现并修复的编译错误**：
   - `source/avatar_render_bridge/tests/AvatarRenderBridgeTests.cpp:178` 存在多余的闭合花括号 `} // namespace`（第 110 行已闭合匿名命名空间），导致 Clang 报错 `extraneous closing brace ('}')`。已移除该多余行。
2. **CMake Debug 与 Release 构建 + 全量 CTest 结果**：
   - **Debug (`K:\UVW\build\avatar_workspace_dbg`)**：`5/5` 全部通过（`0.59 sec`）：
     - `uvw_avatar_core_tests`、`uvw_avatar_asset_tests`、`uvw_avatar_runtime_tests`、`uvw_avatar_import_tests`、`uvw_avatar_render_bridge_tests`。
   - **Release (`K:\UVW\build\avatar_workspace_rel`)**：`5/5` 全部通过（`0.09 sec`）。
   - **边界说明**：`uvw_avatar_render_bridge_tests` 使用内存 `RecordingBackend`（Mock 后端）验证 `AvatarRenderBridge` 的生命周期与权重派发逻辑，**不代表真实 Overte GPU 渲染已经运行**。

---

## 二、`OverteAvatarRenderBackend`（`IAvatarRenderBackend` 实际实现设计）

基于 [AvatarRenderBackend.hpp](file:///K:/UVW/source/avatar_render_bridge/include/uvw/render/AvatarRenderBackend.hpp) 的 5 个纯虚接口与 `reference/overte/` 源码，映射方案如下：

### 1. `createAvatar(asset, capabilities, outHandle, errorOut)`
- **Mesh 构建**：遍历 `asset.meshes`（及对应 `asset.skinning`），为每个网格构建 `graphics::Mesh`（`reference/overte/libraries/graphics/src/graphics/Geometry.h`）：
  - `setVertexBuffer()` 传入 `positions`；`addAttribute()` 传入 `normals`、`texCoords0`、`tangents` 以及截断/归一化为每顶点 4 骨骼的 `SKIN_CLUSTER_INDEX` / `SKIN_CLUSTER_WEIGHT`；
  - `setIndexBuffer()` 传入 `indices`；按 `submeshes` 生成 `graphics::Mesh::Part`。
- **材质与纹理**：为每个 `MaterialData` 构建 `graphics::Material` 与 `graphics::MaterialLayer`（`Material.h`），映射 `baseColorFactor`、`metallicFactor`、`roughnessFactor`，并通过 Overte `TextureCache` / `gpu::Texture` 异步或同步加载 `TextureRef` 对应的 `ALBEDO_MAP` / `NORMAL_MAP` / `METALLIC_MAP` / `ROUGHNESS_MAP`。
- **场景注册**：为每个 Submesh 创建 `ModelMeshPartPayload`（`render-utils/src/MeshPartPayload.h`），通过 `render::Transaction::resetItem(itemId, payload)`（`render/src/render/Scene.h`）提交至 `render::Scene`；将生成的 `ItemID` 列表保存于内部 `HandleRecord` 中返回 `RenderAvatarHandle`。
- **遵守契约**：同步拷贝所有顶点/拓扑/索引与 `expressions` 绑定关系，不保留 `const AvatarAsset&` 引用；记录 `capabilities` 门禁标志。

### 2. `updatePose(handle, skinMatrices, errorOut)`
- 若 `!capabilities.animationRetargeting` 或 `skinMatrices.empty()`（静态外部模型），保持默认单位变换或跳过蒙皮更新；
- 否则通过 `render::Transaction::updateItem<ModelMeshPartPayload>` 将 `skinMatrices`（`std::span<const glm::mat4>` → `std::vector<glm::mat4>`）写入 `payload.updateClusterBuffer(matrices)`。

### 3. `updateMorphWeights(handle, weights, errorOut)` & `updateExpressionWeights(handle, weights, errorOut)`
- 在 `HandleRecord` 中缓存本帧的直接 `RenderMorphWeight` 与逻辑 `RenderExpressionWeight`：
  - 若 `capabilities.bodyMorphSliders` / `faceMorphSliders` / `muscleMorphSliders` 为 `false`，忽略对应类别的直接 Morph 权重；
  - 若 `capabilities.expressionControls` 为 `true`，通过创建时拷贝的 `expressions` 绑定关系将逻辑表情展开为各 `morphId` 的叠加权重；
  - 合并后，若采用 **CPU 路径**：直接叠加 `MeshData::positions` 与 `MorphTargetData::positionDeltas` 更新动态 `graphics::Mesh` 顶点缓冲；若采用 **GPU 路径**：写入 `ModelMeshPartPayload::setBlendshapeBuffer(...)`。

### 4. `destroyAvatar(handle)`
- 构建 `render::Transaction`，对 `HandleRecord` 中的每个 `render::ItemID` 调用 `transaction.removeItem(itemId)` 并提交到 `render::Scene`，随后释放 `HandleRecord`。

---

## 三、当前未解决的问题与接口缺口

1. **皮肤覆盖与服装遮罩尚未进入 `IAvatarRenderBackend`**：
   - 当前 [AvatarRenderBackend.hpp](file:///K:/UVW/source/avatar_render_bridge/include/uvw/render/AvatarRenderBackend.hpp) 仅包含 `createAvatar`、`updatePose`、`updateMorphWeights`、`updateExpressionWeights`、`destroyAvatar`，**尚未包含 `RuntimeSkinOverride`（`SkinPackage` 实时换肤）与 `HiddenFaceGroup`（服装隐藏面）同步接口**。后续接入真实换肤时需扩展可选方法或新增材质同步接口（本阶段按要求不修改已有接口）。
2. **Overte 宿主工程尚未在本地编译**：
   - `reference/overte/` 为参考源码树，尚未与 `K:\UVW\source\` 联合链接编译，真实渲染仍待后续最小宿主接入验证。
3. **RHI 仍未锁定**：继续遵循 `ADR-003`，不提前锁定 Vulkan。
