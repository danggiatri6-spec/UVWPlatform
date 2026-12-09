# UVW / OverteNext 第二轮性能架构审计与基准测试设计 (`performance-audit-round-2.md`)

- **审计日期**：2026-12-04
- **检查范围**：`K:\UVW\source\` 全部运行时代码、[2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md) 性能约束、[OVERTE_RENDERER_API_VERIFICATION.md](file:///K:/UVW/docs/OVERTE_RENDERER_API_VERIFICATION.md) 与 [OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md](file:///K:/UVW/docs/OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md)。
- **说明**：当前 UVW Git 分支不包含 `reference/overte/` 目录，Overte 渲染管线结构以官方仓 commit `3b8f0feff1ef95a14d8d18030dee7601826138ba` 的核验报告为准。

---

## 一、源码或测试证据与现状声明

- **性能基线声明**：**目前所有真实运行性能数据均为【未经验证】**。`K:\UVW` 当前仅运行过纯 C++20 单元测试与 `RecordingBackend` **Mock 测试**（Debug/Release CTest `5/5` 通过），无真实 GPU 渲染窗口、无 Overte 场景、无物理场景、无音频混音线程、无网络压测，因此**本文严禁虚构任何 FPS、CPU ms 或 VRAM 数据**。

---

## 二、八大子系统性能架构审计（状态严格区分）

1. **Renderer（Draw Calls / 材质 / GPU 上传 / 阴影）**：
   - 【已实现】`MeshData` 支持多 Submesh 合并与 `MaterialData` 解耦描述；`AvatarRenderBridge` 已实现通用分发框架（仅 Mock 验证）。
   - 【设计完成】已明确接入 Overte 渲染链路需经过 `graphics::Mesh` 的 `gpu::BufferView`、受控内存 Geometry 注入与 `Model::addToScene`。
   - 【尚未实现 / 未经验证】`OverteAvatarRenderBackend`、Geometry 注入入口、合批（Instancing/Batching）、材质排序、阴影管线与 RHI 实测。
2. **Avatar（Skeleton / Animation / IK / Morph / Blendshape）**：
   - 【已实现】`PoseBuffer` 连续数组存储本地变换与蒙皮矩阵；`RuntimeMorphEvaluator` 支持按 `AvatarCapabilities` 跳过外部模型的无效人体滑轨计算。
   - 【设计完成】已明确 Overte `updateClusterBuffer` 需要 **per-mesh cluster palette（joint-to-cluster remap）**，且 `setBlendshapeBuffer` 需要 **GPU `BlendshapeOffset` buffers 与 mesh 顶点数**（不能直接传 Morph 权重）。
   - 【尚未实现 / 未经验证】**Performance Scheduler（分级更新与 LOD）**、per-mesh cluster remap 转换开销、GPU blendshape 上传开销，以及 6 万+ 顶点真人体模型的真实帧耗时。
3. **World（Octree / Entity / AOI / 空间查询）**：
   - 【尚未实现 / 未经验证】无 `Octree`、`Entity Runtime` 或 `AOI` 代码。
4. **Physics（静态/动态物体、碰撞、同步）**：
   - 【尚未实现 / 未经验证】无 `Physics Adapter`、无静态休眠策略、无远距离降频调度。
5. **Asset（异步加载、缓存、纹理尺寸、解压、显存）**：
   - 【已实现】`ResourceRef` 预留 SHA-256 与 `mediaType`，支持头/身两段式 2K 贴图解耦。
   - 【尚未实现 / 未经验证】异步流式加载器、Overte `GeometryResourceWatcher` 生命周期整合、KTX2/BasisU GPU 转码、LRU 显存预算管理。
6. **Audio（HRTF / 声源数 / 混音线程）**：
   - 【尚未实现 / 未经验证】无独立 `Audio Runtime` 代码。
7. **UI（Player / Creator / Studio 线程与内存开销）**：
   - 【尚未实现】无正式桌面 Player UI；已明确 `Dear ImGui` 仅限调试，正式 UI 不反向依赖 Studio。
8. **Network（Avatar 更新频率、实体增量、带宽调度）**：
   - 【尚未实现 / 未经验证】仅设计了三通道分离思路，无网络发包/收包实现。

---

## 三、五大性能风险与决策

- **最严重的五个性能风险**：
  1. **缺少 Avatar 分级更新与 LOD**：多角色同屏时若全部以满频运行 FK + Morph + Facial + 服装拟合，CPU 主线程极易超过 `8 ms` 目标【推断】。
  2. **CPU Morph / Cluster Remap 与 GPU Blendshape 转换开销未知**：高模人体（如 6.4 万顶点）每帧执行 Morph、per-mesh joint-to-cluster remap 及 GPU buffer 更新的真实耗时尚未测量【未经验证】。
  3. **Renderer 未合批与材质切换开销**：Overte 原生渲染路径 Draw Call 与材质切换偏重，直接照搬或盲换 Vulkan 均不能自动提升帧率【推断】。
  4. **同步资产加载与未压缩 PNG 显存爆炸**：当前无异步资源管线与 KTX2 GPU 压缩上传，加载多角色 2K PNG 将导致卡顿与高 VRAM【推断】。
  5. **缺少静态物体休眠与远距离物理/音频降频**：世界实体增多后物理与 HRTF 声源会线性拖垮主线程【推断】。
- **决策**：建立统一 **Performance Scheduler** 与 **可重复性能基准测试方案**（见下节），**未经实测不替换 Bullet、Vulkan 或脚本引擎**。

---

## 四、可重复性能基准测试方案（阶段 A / Milestone 2A-4 出口标准）

在 **同一台 Windows PC 硬件、1080p 分辨率、同一测试场景、同一画质、同一观察机位、固定 60 秒时长** 下，横向对比 **SL Viewer / 原版 Overte / UVW 原型**：
- **Avatar 梯度**：`0` / `1` / `10` / `30` 个 Avatar 同屏。
- **必测指标**：平均 FPS、`1% Low FPS`、CPU 总占用、主线程帧耗时（P95）、GPU 帧时间（P95）、RAM 峰值、VRAM 峰值、场景首次加载耗时。
- **阶段一目标（非当前实测值）**：`1080p` 普通场景稳定 `60 FPS`、主线程 P95 ≤ `8 ms`、GPU 帧时间 P95 ≤ `14 ms`、普通社交场景内存尽量控制在 `2 GB` 以内。

---

## 五、下一步任务与验收标准

- **下一步任务**：推进 **Milestone 2A-4: Overte In-Memory Avatar Integration**（首要解决 Geometry 注入与资源生命周期），打通 1 个真实人体模型在 Overte 中的渲染后，测量 CPU Morph/Cluster Remap/Skinning 与 GPU 绘制耗时，并完成原版 Overte 同硬件基线采样。
- **验收标准**：产出一份包含真实硬件型号、真实 FPS / P95 ms / RAM / VRAM 数据的基线对比表。
