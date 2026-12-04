# UVW V0.3 — Renderer Architecture Review & Design Recommendations

- **基线分支**：`feature/v0-viewer`（`4af50bd`）
- **日期**：2026-12-05
- **性质**：架构审查与设计建议（不执行大规模 Renderer 重构、不引入外部渲染框架、不修改 `AvatarRuntime` 与 `CanonicalRig` 架构）。

---

## 1. 现有正式渲染边界审查

### 1.1 `AvatarRenderBridge`（`source/avatar_render_bridge/`）
- **职责定位**：连接引擎无关的 `uvw::runtime::avatar::AvatarInstance` 与具体后端 `IAvatarRenderBackend`。
- **生命周期管理**：
  - `attach(instance)`：校验 `instance.isReady()`，转换 `AvatarRuntimeCapabilities` 为 `RenderAvatarCapabilities`，调用 `_backend.createAvatar(*instance.asset(), capabilities, handle, error)` 并记录 `AvatarInstanceId -> RenderAvatarHandle` 映射。
  - `synchronize(instance)`：若 `poseState.isInitialized()`，调用 `poseState.evaluateModelPose()` 与 `poseState.computeSkinMatrices()` 获取 `skinMatrices()`，通过 `_backend.updatePose(handle, skinMatrices, error)` 同步；随后构建并同步 `RenderMorphWeight` 与 `RenderExpressionWeight`。
  - `detach(instanceId)` / `detachAll()`：调用 `_backend.destroyAvatar(handle)` 释放后端资源。
- **优点**：完全不依赖 Win32、OpenGL、Vulkan 或 Overte；单向依赖 `uvw::avatar_runtime`。

### 1.2 `IAvatarRenderBackend`（`source/avatar_render_bridge/include/uvw/render/AvatarRenderBackend.hpp`）
- **契约约束**：
  - `createAvatar` 必须同步拷贝或上传 `AvatarAsset` 所需数据，不得长期持有调用方 `AvatarAsset` 引用/指针。
  - `updatePose` 接收按 `deformSkeleton` 关节顺序排列的 `std::span<const glm::mat4> skinMatrices`。
  - `updateMorphWeights` 与 `updateExpressionWeights` 分离直接 Morph 权重与逻辑表情权重，由后端结合 `AvatarAsset::expressions` 解析。
- **V0 当前缺口**：`source/v0_viewer/main.cpp` 尚未实现 `IAvatarRenderBackend`，而是直接读取 `PoseBuffer::skinMatrices()` 并用固定管线 `glBegin(GL_TRIANGLES)` 绘制。

---

## 2. CPU Skinning 与 GPU Skinning 边界设计

### 2.1 CPU Skinning 的定位（参考实现与回退路径）
- 现有 `uvw::v0::computeCpuSkinning()`（`source/v0_viewer/V0ProxyAvatar.hpp`）已证明其可完全脱离 OpenGL 与 Win32 独立运行与测试（`uvw_v0_viewer_audit_tests`）。
- **建议定位**：
  1. 保留 CPU Skinning 作为 **Software Golden Reference**（用于单元测试、Headless 回归、以及未来对比 GPU Skinning 输出一致性）。
  2. 在低端/无现代 Shader 环境下作为可选回退路径（通过上传动态 VBO 替代立即模式 `glBegin`）。

### 2.2 GPU Skinning 扩展边界
- **不变边界**：`AvatarRuntime` 与 `AvatarRenderBridge` **无需改动**；`IAvatarRenderBackend::updatePose(handle, skinMatrices)` 已按变形骨架顺序提供标准 `glm::mat4` 蒙皮矩阵调色板（Matrix Palette）。
- **后端内部扩展**：
  - `createAvatar` 时为每个 `MeshData` 创建静态 GPU 缓冲：顶点位置、法线、切线、`TEXCOORD_0..2`、以及来自 `SkinningData` 的每顶点 `uvec4 jointIndices` + `vec4 jointWeights`（4 权重归一化），并创建索引缓冲（IBO）。
  - `updatePose` 时仅将 `skinMatrices` 上传到 UBO 或 SSBO（`std::span<const glm::mat4>` 直接 `glBufferSubData` / Vulkan Staging Buffer）。
  - Vertex Shader 完成 `skinMat = sum(weight_i * uSkinMatrices[joint_i])`，同步变换位置与法线（用于 GPU 蒙皮）。

---

## 3. Mesh / Material / Morph 边界建议

1. **Mesh 与多 UV 集（对接 MakeHuman UV PoC）**：
   - 保持 `MeshData` 静态拓扑不变，后端按 `SubmeshRange`（`indexOffset`, `indexCount`, `materialIndex`）绑定材质绘制，确保 `HeadMat`（`TEXCOORD_1`）与 `BodyMat`（`TEXCOORD_2`）及兼容服装（`TEXCOORD_0`）可独立绑定纹理。
2. **Material 边界**：
   - `IAvatarRenderBackend` 后端应将 `MaterialData`（`baseColorFactor`、纹理引用、粗糙度/金属度、Alpha 模式）缓存为后端材质句柄，避免在每帧绘制循环中硬编码单一材质颜色。
3. **Morph 与 Expression 边界**：
   - `AvatarAsset::morphTargets` 中的增量顶点数据（`positionDeltas`）保持只读。
   - **V0.3 推荐顺序**：先由后端在 CPU 侧或 Compute/Vertex Shader 侧叠加激活的 Morph Delta（权重 `> 1e-4` 的目标），再执行骨骼 Skinning（Morph-before-Skinning 标准管线），并由后端解析 `RenderExpressionWeight` 到 `RenderMorphWeight` 的线性组合。

---

## 4. OpenGL / Vulkan 后端边界建议

| 维度 | `OpenGLAvatarRenderBackend`（近期 V0.3） | `VulkanAvatarRenderBackend` / Overte 宿主（远期） |
| :--- | :--- | :--- |
| **共同接口** | 实现 `uvw::render::IAvatarRenderBackend` | 实现 `uvw::render::IAvatarRenderBackend` |
| **线程模型** | 遵循契约在 Render Thread 调用 | 遵循契约在 Render Thread 录制 Command Buffer |
| **V0.3 迁移步骤** | 1. 新建 `OpenGLAvatarRenderBackend` 替换 `glBegin/glEnd` 为 VAO/VBO/IBO<br>2. V0 Viewer 改由 `AvatarRenderBridge` 驱动<br>3. 先走 VBO+CPU Skinning 验证一致，再切 GLSL GPU Skinning | 复用同一 `AvatarRenderBridge` 调用序列，无需改动 `AvatarRuntime` 或 `Viewer` 状态同步逻辑 |
| **资源所有权** | 后端通过 `RenderAvatarHandle` 管理 VAO/VBO/Texture/UBO，在 `destroyAvatar` 释放 | 后端通过 `RenderAvatarHandle` 管理 VkBuffer/VkImage/DescriptorSet，在 `destroyAvatar` 延迟/安全释放 |

---

## 5. V0.3 实施前置条件（待 ChatGPT 决策）

1. 是否保留 `v0_viewer` 独立轻量 OpenGL 调试器定位，仅将内部绘制重构为 `OpenGLAvatarRenderBackend` + `AvatarRenderBridge`。
2. `OpenGLAvatarRenderBackend` 目标最低 OpenGL 版本（如 OpenGL 3.3 Core Profile vs 4.3 SSBO）。
3. 多权重 `SkinningData` 与 `TEXCOORD_1/2` 在 `GlbImporter` 中的导入优先级是否排在 GPU Skinning 之前。
