# UVW / OverteNext 收敛开发路线图 (`next-development-roadmap.md`)

- **审计日期**：2026-12-04
- **检查范围**：整合第二轮架构审计结论、`K:\UVW\source\` 现有资产、`docs/DEVELOPMENT_ROADMAP.md`、`docs/OVERTE_RENDERER_API_VERIFICATION.md` 与 `docs/OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md`，收敛里程碑编号与 **A–F 六阶段执行顺序**。

---

## 一、近期里程碑状态（与 `DEVELOPMENT_ROADMAP.md` 对齐）

| 里程碑 | 名称 | 当前状态 | 核验结论 / 出口标准 |
| :--- | :--- | :--- | :--- |
| **Milestone 2A-1** | Overte Renderer 技术调查与最小验证 | **已完成** | 完成 Overte 渲染链路初步调研与文档记录。 |
| **Milestone 2A-2** | `AvatarRenderBridge` 集成与 Mock 单测 | **已完成** | `source/avatar_render_bridge` 接入构建，Debug/Release CTest `5/5` 通过；**注：仅使用 `RecordingBackend` Mock，非真实 GPU 渲染**。 |
| **Milestone 2A-3** | Overte API 源码核验与后端设计收敛 | **已完成** | 基于官方 Overte `3b8f0feff1ef95a14d8d18030dee7601826138ba` 完成核验，纠正了 `ModelMeshPartPayload`、`GeometryResource::setGeometryDefinition`、`updateClusterBuffer` 与 `setBlendshapeBuffer` 的接口假设。 |
| **Milestone 2A-4** | **Overte In-Memory Avatar Integration** | **进行中：Spike 1/2/3/4 远程代码已提交，未做本地宿主验证** | 已有受控内存 Geometry 注入、AvatarAsset→HFM、Overte Baker、Model/Scene 生命周期及真实 deformSkeleton / per-mesh cluster remap / 四权重 LBS 转换；可选 CMake 目标已接线。尚未在本地 Overte 编译或真实 Scene 显示；RuntimePoseState / AnimationPlayer→Overte Rig、MorphTarget→HFM Blendshape→ModelBlender 已远程实现，尚待宿主测试与 Performance Scheduler 接线；贴图资源上传仍未接入。下一步补宿主测试、纹理上传。 |

---

## 二、六阶段收敛路线（阶段定义与出口标准）

### 阶段 A：Overte 真实渲染打通与性能基线（**当前阶段**）
- **已完成**：
  - `K:\UVW` 纯 C++20 Avatar 源码与测试基线（Debug/Release CTest `5/5` 通过，Python Validator `15/15` 通过）；
  - Milestone 2A-1 ~ 2A-3：完成 `AvatarRenderBridge` 通用接口（Mock 单测）与 Overte 真实 API 核验设计。
- **未完成（本阶段剩余关键动作 -> Milestone 2A-4）**：
  1. **Geometry 注入与资源生命周期（Spike 1 代码已提交）**：`0001-inmemory-geometry-entrypoint.patch` 增加受控 HFM Geometry 工厂与 Model 内存安装接口。
  2. **AvatarAsset → HFM 与 LBS 转换（Spike 2/4 代码已提交）**：`AvatarAssetToHFM.cpp` 映射真实 deformSkeleton、BindPose、per-mesh joint-to-cluster remap 与四权重 LBS；无 skeleton 的静态资产仍走 synthetic root/identity cluster；材质标量与 HFM parts 经 Overte Baker 处理。尚未编译或真实 Scene 显示。
  3. **Model/Scene 生命周期封装（Spike 3 代码已提交）**：`AvatarModelInstance` 连接 ModelCache、Model 内存安装、Scene add/remove 与事务提交；尚待宿主测试。
  4. **宿主自动化测试**：覆盖多 Mesh/Submesh/材质、非法输入、Baker 失败、Scene add/remove、CSR 数据、joint-to-cluster remap 与四权重归一化。
  5. **运行时 Pose 更新（Spike 4 代码已提交）**：`AvatarModelInstance::applyPose` 将 RuntimePoseState local TRS 写入 Overte `Model::setJointState`；校验线程、Skeleton 名称/顺序/父级、bind scale，Baker joint count/name/parentIndex 变化会直接拒绝。已新增 `AvatarModelInstance::updateAnimation(AnimationPlayer&, deltaSeconds, AvatarInstance&)` 作为显式逐帧入口；尚待宿主测试与 Performance Scheduler 接线。
  6. **Morph 与贴图联调（Morph 代码已提交）**：MorphTarget 已映射 HFM Blendshape channels，并复用 Overte ModelBlender 生成 GPU offsets；剩余 TextureResource 上传与 skin texture 接入。
  7. **同硬件基线对比**：对 **1 个真实人体模型** 采集真实 FPS、主线程 P95 ms、GPU P95 ms、RAM/VRAM 峰值，并与原版 Overte / SL 横向对比。
- **出口验收标准**：至少 1 个真实人体 Avatar 通过 Overte 真实渲染管线在窗口中正确显示并响应姿态与 Morph 更新，且有真实硬件实测性能基线报告。

### 阶段 B：纯 C++20 Core 收口（不重写已有成果）
- **范围**：冻结已有 `uvw_avatar_core`（Canonical 64 骨/Skeleton/Pose）与 `uvw_avatar_asset`，仅补充缺失的 **Spatial Bounds / Query** 与 **Entity ID** 基础核心。
- **出口验收标准**：无 GUI、无 GPU、无 Qt 依赖的纯 C++20 核心库在 Debug/Release 全量单测通过。

### 阶段 C：Avatar 与世界运行时
- **范围**：在 `uvw_avatar_runtime` 补齐 **TwoBone/CCD IK**、动画状态机/混合，接入 **Performance Scheduler**（分级更新）；建立 **Entity Runtime、Octree、AOI** 与 **Physics Adapter（Bullet 基准 + Jolt 对比）**。
- **出口验收标准**：在无头/最小测试场景中同时驱动多个人体 Avatar 与物理世界实体并测出分级调度收益。

### 阶段 D：可运行的 PC Player（第一产品里程碑）
- **范围**：基于实测评估后的渲染后端方向 + **SDL3** 桌面窗口/输入 + 第三/第一人称相机 + 异步资源加载 + 模块化单体服务器（QUIC 同步 + 基础语音）。
- **出口验收标准**：普通 Windows PC（无需 VR 头显）可启动 Player 客户端进入多人测试世界，实现移动、社交、换肤、动作与表情同步（目标 1080p 60 FPS）。

### 阶段 E：生态兼容与创作
- **范围**：补齐 `GlbVrmImporter`（`sparse`、贴图、Morph、VRM 骨表）、SL Avatar/服装/动画适配、可插拔 **Script Runtime（Luau 优先）**、桌面 **Creator Mode**（含按需打开的 Inventory）与安全沙箱游戏物理/NPC。
- **出口验收标准**：创作者可在主世界或独立游戏实例中创建、导入并分享资产与互动玩法。

### 阶段 F：全球平台与多端扩展
- **范围**：按并发需要拆分全球身份/资产/目录/区域服务；接入 **OpenXR（XR Mode）**、macOS、Linux 与移动端轻量社交伴侣。
- **出口验收标准**：PC 与 PCVR 用户进入同一世界无缝互动，平台具备跨区扩展能力。

---

## 三、风险、决策与当前冻结动作

- **主要风险**：若跳过 Milestone 2A-4 的 Geometry 注入与生命周期验证而直接堆叠 `OverteAvatarRenderBackend`、另起 SDL3 + RHI 视口，或提前开启阶段 D/F，会造成双渲染架构并行与底层大面积返工。
- **决策**：不提前锁定 Vulkan，不另起 SDL3 + RHI 渲染器。Milestone 2A-4 已启动；当前只完成 Overte host patch 的远程准备，尚未声称本地编译或真实渲染成功。
