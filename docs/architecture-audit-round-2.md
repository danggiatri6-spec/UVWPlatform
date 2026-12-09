# UVW / OverteNext 第二轮架构审计报告 (`architecture-audit-round-2.md`)

- **审计日期**：2026-12-04
- **检查范围**：`K:\UVW` 分支 `feature/avatar-render-bridge-core`（基线 `f65c49c`）、`source/` 全部 CMake Target 与源码、`tests/` 验证套件、`docs/OVERTE_RENDERER_API_VERIFICATION.md`（对应官方 `overte-org/overte` commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`）、`docs/OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md` 与 `docs/DEVELOPMENT_ROADMAP.md`。
- **仓库边界说明**：当前 UVW Git 分支中不包含 `reference/overte/` 目录或 `.gitmodules`；Overte 渲染器接口结论均以 [OVERTE_RENDERER_API_VERIFICATION.md](OVERTE_RENDERER_API_VERIFICATION.md) 的源码核验为准。

---

## 一、源码或测试证据

1. **Git 与目录基线**【已实现 / 源码事实】：
   - `source/CMakeLists.txt` 包含 5 个核心模块与 1 个 CLI 工具：`avatar_core`、`avatar_asset`、`avatar_runtime`、`avatar_import`、`avatar_inspector`，以及 `avatar_render_bridge`。
   - **零 Qt / V8 / OpenGL / Vulkan / SDL3 / Bullet / Jolt / OpenXR / EnTT 运行时依赖**【源码事实】：`source/` 内无任何实际渲染、窗口、物理或网络库链接。
2. **构建与自动化测试实测**【已实现 / Mock 与单元测试结果】：
   - Debug 与 Release 全量 CTest：`5/5` 通过（含 `uvw_avatar_render_bridge_tests`）。
   - Python Validator（`tests/avatar_validator/test_validator.py`）：`15/15` 通过；`verify_coord_transforms.py` 数学校验通过。
   - **重要边界**：`uvw_avatar_render_bridge_tests` 使用的是内存 `RecordingBackend` **Mock 测试，不是真实 GPU 或 Overte 渲染测试**；`msvc-release` 预设【未经验证】；所有 C++ 测试均使用合成三角形或内存构造数据，**未在真实 PC Viewer 或 Overte 渲染器中实测真实人体模型**【未经验证】。

---

## 二、状态分类：已实现 / 设计完成 / 尚未实现 / 未经验证

1. **已实现（Implemented）**：
   - 纯 C++20 `uvw_avatar_core`（64 骨 Canonical Standard、`SkeletonDefinition`、`BindPose`、`CanonicalReferencePose`、`PoseBuffer`）、`uvw_avatar_asset`（双轨 `AvatarOrigin`、`MaterialSemanticRole`、`HiddenFaceGroup`、`ClothingFitBinding`、`AvatarAssetValidator`）、`uvw_avatar_runtime`（`AvatarInstance`、`AvatarRuntimeCapabilities`、`AvatarSaveData`、`RuntimeMorphEvaluator`、`ClothingFitEvaluator`、`AnimationPlayer`、`FacialAnimator`、`SkinPackage`）、`uvw_avatar_import`（`ObjImporter`、`GlbVrmImporter` 基础网格与骨骼）。
   - `uvw_avatar_render_bridge`：`AvatarRenderBridge` 与 `IAvatarRenderBackend` 通用接口，以及 `RecordingBackend` Mock 单元测试。
2. **设计完成（Design Complete）**：
   - Overte Renderer 接口核验（`OVERTE_RENDERER_API_VERIFICATION.md`）与 `IAvatarRenderBackend` 适配路线设计（`OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md`）。
   - 第二轮统一架构决策（`architecture-decisions-v2.md`）与收敛路线图（`next-development-roadmap.md`）。
3. **尚未实现（Not Implemented）**：
   - **`OverteAvatarRenderBackend` 与 Overte 宿主侧内存 Geometry 注入入口**：Overte `Model` 尚无公开的从内存 `HFMModel` 直接注入 `Geometry` 的接口；`GeometryResource::setGeometryDefinition` 在 `ModelCache.h` 中为 `protected` 且 `Q_INVOKABLE`（`ModelCache` 为 `friend`），`Model::_renderWatcher` / `_renderGeometry` 走 URL 与 `GeometryResourceWatcher` 路径。
   - **其他核心模块**：`uvw_rhi` / `Vulkan` / `DiligentCore`、SDL3 桌面 Viewer 与 Player UI、World / ECS / Octree / AOI、Bullet / Jolt Physics Adapter、Audio / HRTF、Script Runtime（Luau / Wasmtime / V8）、网络同步与服务端。
   - **Avatar 子系统缺口**：TwoBone/CCD IK、动画状态机/混合树、`.uvwa` 磁盘打包解包器、`GlbVrmImporter` 的 `sparse` accessor / 内嵌 `images` / `targets` / VRM 骨表、`IAvatarRenderBackend` 的 `RuntimeSkinOverride` 与 `HiddenFaceGroup` 同步接口。
4. **未经验证（Not Verified）**：
   - Overte 真实渲染器中的人体模型加载、骨骼蒙皮、Morph、材质纹理显示与销毁生命周期。
   - 任何真实的硬件 FPS、主线程 CPU ms、GPU 帧时间、RAM / VRAM 基线数据。

---

## 三、Overte 渲染桥接关键核验纠偏

针对早期对 Overte 内存渲染注入的乐观假设，结合 `OVERTE_RENDERER_API_VERIFICATION.md` 明确以下技术边界：

1. **不得假定 `ModelMeshPartPayload` 可由 UVW `MeshData` 直接创建**：`ModelMeshPartPayload` 构造函数依赖已加载的 `ModelPointer`，并读取 `model->getGeometry()`、`model->getHFMModel()` 与 `model->getMeshState()`。
2. **不得假定 `Model` 存在公开的内存 Geometry 注入接口**：`GeometryResource::setGeometryDefinition` 为 `protected`（`ModelCache` 为 `friend`），当前尚未在 `Model` 上核验到公开的内存 `HFMModel -> Model Geometry` 注入 API；因此必须先在 Overte 宿主侧解决受控的内存 Geometry 注入与资源生命周期入口（或走正式 `ModelLoader`/Serializer 路径）。
3. **骨骼矩阵必须做 per-mesh cluster remap**：`updateClusterBuffer` 接收的是每个 Mesh 的 cluster palette，UVW 的全局 deform-skeleton skin matrices 不能直接传入，必须先执行 per-mesh joint-to-cluster remap。
4. **Morph 权重不能直接传给 `setBlendshapeBuffer`**：`setBlendshapeBuffer` 接收的是 GPU `BlendshapeOffset` buffer 映射（`unordered_map<int, gpu::BufferPointer>`）与 mesh 顶点数（`QVector<int>`），而非 CPU Morph 权重数组。
5. **`graphics::Mesh` 使用 `gpu::BufferView`**：必须构造 GPU Buffer、BufferView、Vertex Format 与 Vertex Stream，不能直接传入 CPU `std::vector`。

---

## 四、风险与决策

1. **主要风险**：
   - **“假完成”错觉风险**：`RecordingBackend` Mock 全绿只代表桥接分发逻辑正确，不代表真实 GPU 上能渲染出人体模型。
   - **Overte 注入入口阻塞风险**：若未先解决 Overte 宿主侧内存 Geometry 注入与 `GeometryResourceWatcher` 生命周期，直接编写 `OverteAvatarRenderBackend` 将无法实例化可渲染的 `Model`。
   - **过早锁定技术栈风险**：未做同硬件实测前，不得将 Vulkan 1.3、Jolt 或 Luau 写成已验证的性能结论。
2. **决策**：
   - 保留现有纯 C++20 `avatar_core` / `avatar_asset` / `avatar_runtime` / `avatar_import` / `avatar_render_bridge` 接口与代码，不推倒重写，也不在核心库引入 Overte 类型。
   - 不另起炉灶重写 SDL3 + RHI 视口，集中突破 Overte 真实 Avatar 渲染链路。
   - **下一阶段明确为 Milestone 2A-4: Overte In-Memory Avatar Integration**，首要解决 Overte 宿主侧内存 Geometry 注入与资源生命周期问题，再推进 UVW-to-HFM 转换与真实渲染验证。
