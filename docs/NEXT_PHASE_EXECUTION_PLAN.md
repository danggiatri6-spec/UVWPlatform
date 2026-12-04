# UVW 下一阶段执行计划 (`NEXT_PHASE_EXECUTION_PLAN.md`)

> **前提约束**：严格遵循 [2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md)（Desktop-First, XR-Ready），并采纳独立审计建议：**暂停盲目堆叠 Avatar 子功能，优先打通接口冻结 → 真实渲染可见性验证 → 最小 PC Viewer 原型**。

---

## 阶段零：文档统一与工程基线加固（前置清理）

1. **消除 RHI 决策冲突**：
   - 统一更新 `2030_DESKTOP_FIRST_XR_READY_SPEC.md`、`TECH_STACK.md` 与 `ADR-003`：明确 **Vulkan 1.3 为首选图形后端方向**，但在完成最小 RHI 原型对比验证之前**暂不宣称最终锁定**。
2. **完善根目录工程入口与可移植性**：
   - 补全根目录 `README.md`（项目定位、目录结构、构建/测试指令与架构文档索引）；
   - 将 `source/CMakePresets.json` 中硬编码的 `K:/UVW`、`J:/uvw_build` 改为 `${sourceDir}` / 环境变量或提供独立 `CMakeUserPresets.json` 模板。

---

## 阶段一：冻结 Avatar 基础接口（Interface Freeze）

- **目标**：停止频繁修改数据结构，冻结以下 C++20 公共接口契约作为上层渲染与 Viewer 开发的稳定边界：
  - `uvw::avatar`：`CanonicalBones`（64 骨）、`SkeletonDefinition`、`BindPose`、`CanonicalRigBinding`、`PoseBuffer`。
  - `uvw::asset`：`AvatarOrigin`、`NativeAvatarManifest`、`AvatarAsset`、`MeshData`、`MaterialData`（含 `MaterialSemanticRole`）、`SkinningData`、`MorphTargetData`、`AppearanceData`。
  - `uvw::runtime::avatar`：`AvatarInstance`、`AvatarRuntimeCapabilities`、`RuntimePoseState`、`RuntimeMorphEvaluator`、`ClothingFitEvaluator`、`AnimationPlayer`、`FacialAnimator`、`SkinPackage`。
- **补全 `avatar-inspector` CLI**：接入 `ObjImporter` 与 `GlbVrmImporter`，支持直接检验真实外部 `.obj`/`.glb`/`.vrm` 文件。

---

## 阶段二：建立渲染桥接与真实 Avatar 显示验证（当前最关键里程碑）

> **核心目标**：让已经写好的 `AvatarInstance` 真正变成屏幕上的 3D 角色（先验证可见性与正确性，再扩展大世界）。

1. **构建 `AvatarRenderBridge`（Overte 渲染桥接验证 或 最小 RHI 原型验证）**：
   - 输入：`AvatarInstance`（`MeshData`、`PoseBuffer::skinMatrices()`、`RuntimeMorphEvaluator` 增量、`ClothingFitEvaluator` 服装顶点、`HiddenFaceGroup` 剔除区间、`MaterialData` 与 `RuntimeSkinOverride`）。
   - 基础设施补齐：
     - 图像解码器（PNG / KTX2）与 GPU 纹理上传；
     - 蒙皮 + Morph 顶点着色器及基础 PBR 材质绑定（验证 `SkinPackage` 真实换肤生效）。
2. **最小 RHI 选型实测（解除 `ADR-003` 阻塞）**：
   - 按 `RHI_EVALUATION.md` 对 `DiligentCore (Vulkan)` 与 `原生 Vulkan 1.3 RHI` 进行最小三角形/蒙皮网格对比验证，正式锁定 RHI 方案。
3. **真实资产端到端验收**：
   - 用真实导出的男女基础身体 + 两段式 `.skin` + 1 件拟合服装 + 1 个真实 `.glb`/`.vrm` 模型，在视口中实测：**蒙皮不变形、换肤无黑边、服装随 Morph 适应且无严重穿模、眨眼/张嘴可见**。

---

## 阶段三：建立 PC Viewer 最小原型（Desktop-First）

1. **桌面外壳与输入（`SDL3` + 已锁定 RHI）**：
   - Windows 10/11 桌面窗口、键鼠/手柄输入、第三人称默认相机 + 第一人称切换。
2. **最小可运行场景**：
   - 加载基础地面/测试场景 + 控制单一本地 `AvatarInstance` 行走、转头、播放动作与切换皮肤。

---

## 阶段四：打通世界运行时与多人交互

1. 接入 `uvw_ecs`（EnTT + 64 位坐标）与 Overte Octree 空间索引；
2. 接入 `uvw_physics`（Jolt Physics 角色胶囊体与场景碰撞）；
3. 接入 QUIC 网络同步（Avatar 高频通道 + Entity 增量通道）与空间语音（Opus + HRTF）；
4. 接入 Luau/Wasmtime 游戏实例沙箱，保持主世界与游戏实例故障隔离。

---

## 阶段五：XR 扩展（OpenXR 1.1+）

- 在已稳定的统一 PC Viewer 与 `Platform Runtime` 上，以**可选设备适配器**形式接入 OpenXR（双目渲染、6DoF 头部/手部追踪），确保无头显 PC 用户不受任何影响。
