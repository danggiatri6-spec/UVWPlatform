# UVW / OverteNext 架构决策复核 v2 (`architecture-decisions-v2.md`)

- **审计日期**：2026-12-04
- **检查范围**：[ARCHITECTURE_DECISIONS.md](file:///K:/UVW/docs/ARCHITECTURE_DECISIONS.md)、[2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md)、[TECH_STACK.md](file:///K:/UVW/docs/TECH_STACK.md)、[RHI_EVALUATION.md](file:///K:/UVW/docs/RHI_EVALUATION.md)、[OVERTE_RENDERER_API_VERIFICATION.md](file:///K:/UVW/docs/OVERTE_RENDERER_API_VERIFICATION.md)、[OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md](file:///K:/UVW/docs/OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md) 与当前 `K:\UVW\source\` 源码。

---

## 一、源码或测试证据

- 经源码核查，`K:\UVW\source\` 当前仅包含纯 C++20 Avatar 子系统与 `AvatarRenderBridge` 通用接口（含 `RecordingBackend` Mock 单测）；物理（Bullet/Jolt）、图形（Vulkan/OpenGL/Diligent/bgfx）、脚本（Luau/Wasmtime/V8）、服务端与 UI（SDL3/Player UI）均**尚未实现**【源码事实】。
- `OVERTE_RENDERER_API_VERIFICATION.md` 已核验 Overte 渲染链路（`overte-org/overte` commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`）：`ModelMeshPartPayload` 依赖已加载 `ModelPointer`，`GeometryResource::setGeometryDefinition` 为 `protected`（`ModelCache` 为 `friend`），`Model` 无公开内存 Geometry 注入接口，`updateClusterBuffer` 需要 per-mesh cluster palette，`setBlendshapeBuffer` 需要 GPU `BlendshapeOffset` buffers 与顶点数。
- 旧文档间存在 RHI 锁定状态、脚本移除与保留、微服务提前拆分等表述冲突，本文件在文档层统一消歧（对应技术选型均标为【设计完成 / 尚未实现 / 未经验证】）。

---

## 二、八项核心架构决策复核结论

| 决策域 | 原文档冲突/隐患 | v2 统一冻结决策 | 当前实现与验证状态 |
| :--- | :--- | :--- | :--- |
| **1. 总体定位与终端** | 早期偏 PCVR 优先 | **Desktop-First, XR-Ready**：Windows PC 键鼠 Player 为第一产品；PC 与 PCVR 共享同一 Viewer 与 `Platform Runtime`；OpenXR 仅作可选扩展。 | 【设计完成】(已写入上位规范，Player 尚未实现) |
| **2. 渲染接入与 RHI (`Overte` / `Vulkan`)** | `2030` 规范与 `TECH_STACK` 写死 Vulkan 1.3，与 `ADR-003` 暂不锁定冲突 | **先打通 Overte 真实 Avatar 渲染链路，不另起 SDL3 + RHI 视口**；`Vulkan 1.3` 作为长期目标方向但**暂不锁定**，待同硬件最小原型实测后再定。 | 【设计完成 / 尚未实现 / 未经验证】 |
| **3. 物理引擎 (`Bullet` vs `Jolt`)** | 前写 Jolt、后写暂留 Bullet | 建立统一 **Physics Adapter**；保留 **Bullet** 作为基准参照，用同一测试场景实测对比 **Jolt**，按数据决定是否切换。 | 【设计完成 / 尚未实现 / 未经验证】 |
| **4. 物理权威策略** | 第 13 章一刀切要求服务器权威 | 按场景设定 **Simulation Authority**：普通社交场景允许客户端预测 + 服务端校正；竞技/物理小游戏采用严格服务器权威。 | 【设计完成 / 尚未实现 / 未经验证】 |
| **5. 脚本运行时 (`Luau` / `Wasmtime` / `V8`)** | 前要求彻底移除 V8，后又提出三后端可插拔 | 抽象统一 **Script Runtime 接口**：优先验证 **Luau**；**Wasmtime** 用于强隔离服务端/插件；**V8** 暂作性能与兼容对照对象，实测后再定取舍。 | 【设计完成 / 尚未实现 / 未经验证】 |
| **6. 服务端架构** | 过早规划几十个微服务与 K8s | 早期采用**模块化单体运行时**（内部保留 Global/Regional/Worker 清晰接口边界）；待并发验证需要水平扩容时再按模块独立部署。 | 【设计完成 / 尚未实现 / 未经验证】 |
| **7. 客户端 UI 边界** | Slate / Flutter / Tauri / ImGui 混用 | **Dear ImGui 仅限研发调试工具**；正式 Player UI 与 Creator UI 独立选型；**Game Studio 绝不成为 Viewer 的运行时依赖**。 | 【设计完成 / 尚未实现】 |
| **8. Avatar 与 Overte 渲染边界** | 早期假定可由 `MeshData` 直接构造 `ModelMeshPartPayload` 或直接向 `Model` 注入内存 Geometry | 核心库保持纯 C++20 零 Overte 依赖；Overte 侧优先走 **受控内存 Geometry 注入入口 -> UVW-to-HFM -> `Model::addToScene`** 路线，显式处理 per-mesh joint-to-cluster remap 与 GPU blendshape buffer 转换。 | 【接口已实现(Mock) / 后端设计完成 / 注入入口尚未实现】 |

---

## 三、已完成、未完成、风险与下一步

- **已实现**：纯 C++20 Avatar 核心模块与 `AvatarRenderBridge` / `IAvatarRenderBackend` 通用接口（仅 Mock 单测通过）。
- **设计完成**：上述 8 项架构决策消歧，以及 `OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md` 中的 Overte 后端映射方案。
- **尚未实现 / 未经验证**：Overte 宿主侧内存 Geometry 注入入口、`OverteAvatarRenderBackend`、Physics Adapter、Script Runtime 接口、RHI 实测原型与基线性能采样。
- **风险**：若绕过 `IAvatarRenderBackend` / Adapter 边界直接硬耦合 Overte/Jolt/Vulkan/Luau 私有类型，或未经实测提前锁定 RHI，将导致大规模返工。
- **下一步任务**：进入 **Milestone 2A-4: Overte In-Memory Avatar Integration**，首先在 Overte 宿主侧确定并实现受控的内存 Geometry 注入与资源生命周期入口，再完成最小真实人体 Avatar 渲染与性能基线采集。
