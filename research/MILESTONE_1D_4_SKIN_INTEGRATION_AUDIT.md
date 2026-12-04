# Milestone 1D-4 — Runtime Skin Override 真实资源集成审计报告 (`MILESTONE_1D_4_SKIN_INTEGRATION_AUDIT.md`)

**审计对象**：`K:\UVW\source\{avatar_core,avatar_asset,avatar_runtime}`  
**核心结论**：`RuntimeSkinOverride` 数据接口与 `AvatarInstance` 移动语义/状态隔离**已真实实现并通过测试**；但工程中**尚无资源加载器、图片解码器、GPU Texture 接口与 Avatar Renderer**，因此**真实图片解码与 GPU 渲染路径当前明确阻塞（NOT IMPLEMENTED）**，严禁宣称真实渲染通过。

---

## 一、 六阶段真实状态审计

| 阶段 | 状态 | 真实代码证据 |
| :--- | :--- | :--- |
| **1. `ResourceRef` 已保存** | ✅ **VERIFIED（已实现）** | [RuntimeAppearanceState.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/RuntimeAppearanceState.hpp) `RuntimeSkinOverride` 保存外部 `ResourceRef` 与 PBR 因子。 |
| **2. 外部资源 URI 已解析** | ❌ **NOT IMPLEMENTED（阻塞）** | `K:\UVW\source\` 仅含 `avatar_core`、`avatar_asset`、`avatar_runtime`，无 URI 解析与资源加载系统。 |
| **3. 图片文件已读取** | ❌ **NOT IMPLEMENTED（阻塞）** | 无异步/同步文件流读取模块。 |
| **4. 图片已解码** | ❌ **NOT IMPLEMENTED（阻塞）** | 无 KTX2 / PNG / JPEG 解码模块。 |
| **5. GPU Texture 已创建** | ❌ **NOT IMPLEMENTED（阻塞）** | 图形 RHI（Diligent / bgfx / 自研 Vulkan）尚未锁定且未接入工程。 |
| **6. Renderer 已使用新纹理绘制 Avatar** | ❌ **NOT IMPLEMENTED（阻塞）** | 尚无 Avatar Renderer 与材质绑定管线。 |

---

## 二、 Head / Body 语义映射审计（发现接口限制）

- **现状问题**：当前 `RuntimeSkinOverride` 仅通过原始 `uint32_t targetMaterialIndex` 指定覆盖目标，而 `MaterialData`（[MaterialData.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/MaterialData.hpp)）尚无语义分区字段（仅 `name`）。因此**目前仍依赖调用方传入材质数组下标**，无法自动防止 `Head` Skin 误覆盖眼睛/牙齿/头发材质。
- **最小结构扩展建议（待后续里程碑实施）**：
  1. 在 `MaterialData`（或 `AppearanceEntry`）增加可选 `MaterialSemanticRole`（`SkinHead`, `SkinBody`, `Eyes`, `Teeth`, `Hair`, `Clothing`, `Other`）；
  2. 在 `RuntimeAppearanceState` 提供按语义槽位映射（`setSkinOverrideByZone(SkinZone::Head, ...)`），仅允许覆盖标记为 `SkinHead`/`SkinBody` 的材质，从结构上隔离眼睛/牙齿/头发材质。

---

## 三、 资源生命周期与原子切换设计

- **原子切换要求**：未来接入资源加载器后，外部 Skin 替换必须遵循 **“URI 解析 → 文件读取 → 解码 → GPU 上传成功 → 原子替换 `RuntimeSkinOverride` 引用”** 管线；加载/解码任一步骤失败时，**保留实例原有 Skin 状态**，严禁产生“Head 已换、Body 半成品”的中间态。
- **资源缓存与共享**：多实例共享同一 URI 纹理时，应由独立的 `TextureResourceCache`（按 `ResourceId`/规范化 URI + SHA-256 哈希去重，持有 `std::shared_ptr` 或引用计数句柄）管理 GPU 纹理生命周期，并在渲染线程安全销毁队列中释放，不在 `AvatarInstance` 内部直接持有裸 GPU 句柄。

---

## 四、 `AvatarInstance` 移动语义与性能实测

- **移动语义（✅ VERIFIED）**：[AvatarRuntimeTests.cpp](file:///K:/UVW/source/avatar_runtime/tests/AvatarRuntimeTests.cpp) 新增 `TEST_CASE("13. AvatarInstance move construction, move assignment, and shared_ptr release")` 实测验证：
  - `b = std::move(a)` 后，`b.id() == idA`，`b.asset() == asset1`；
  - 目标 `b` 原持有的 `asset2` 引用计数从 `3`（外部 1 + `AvatarInstance` 1 + `RuntimePoseState` 1）降至 `1`（正确全部释放）；
  - 源 `a` 重置为 `kInvalidAvatarInstanceId`、`Uninitialized`、`asset() == nullptr`。
- **性能与内存指标**：
  - 外部纹理加载 / 图片解码 / GPU 上传耗时：**NOT VERIFIED（无真实加载与 GPU 路径，不伪造数据）**；
  - Skin 替换导致的 Mesh / Skeleton 重建次数：**0 次**（设计已验证 `DeformSkeleton`、`CanonicalRigBinding` 与 `MeshData` 完全不重建、不复制）。
