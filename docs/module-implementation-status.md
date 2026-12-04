# UVW 模块实际实现状态表 (`module-implementation-status.md`)

- **审计日期**：2026-12-04
- **检查范围**：`K:\UVW\source\`、`K:\UVW\tests\`、`K:\UVW\docs\OVERTE_RENDERER_API_VERIFICATION.md`、`K:\UVW\docs\OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md`、`K:\UVW\docs\DEVELOPMENT_ROADMAP.md`
- **说明**：当前 UVW Git 分支不包含 `reference/overte/` 目录，Overte 相关结论依据官方仓库 commit `3b8f0feff1ef95a14d8d18030dee7601826138ba` 的源码核验报告。

---

## 一、模块状态分类总表

状态严格区分以下四类：
- **已实现（Implemented）**：已有源码并可通过编译与单元测试。
- **设计完成（Design Complete）**：已完成 API 核验或架构设计文档，尚未编写目标实现代码。
- **尚未实现（Not Implemented）**：尚无目标源码或运行链路。
- **未经验证（Not Verified）**：尚未在真实渲染器、真实硬件或真实人体场景中运行验证。

| 模块 / 子系统 | 实现与验证状态 | 源码 / 文档证据 | 已完成内容 | 缺失与限制 |
| :--- | :--- | :--- | :--- | :--- |
| **`uvw_avatar_core`** | **已实现** *(部分算法待补)* | `source/avatar_core/`<br>`uvw_avatar_core_tests` 通过 | 64 骨 Canonical 表、SkeletonDefinition、BindPose、Scaled T-Pose、PoseBuffer FK/蒙皮矩阵 | 缺 TwoBone/CCD IK、动画混合树、Socket 枚举 |
| **`uvw_avatar_asset`** | **已实现** *(缺磁盘打包)* | `source/avatar_asset/`<br>`uvw_avatar_asset_tests` 通过 | 双轨 `AvatarOrigin`、`MaterialSemanticRole`、`HiddenFaceGroup`、`ClothingFitBinding`、Validator | 缺 `.uvwa` 目录/ZIP 实际读写器，无内置男女 `.uvwa` 文件 |
| **`uvw_avatar_runtime`** | **已实现(核心) / 未经验证(真实场景)** | `source/avatar_runtime/`<br>`uvw_avatar_runtime_tests` 通过 | `AvatarInstance`、能力门禁、`AvatarSaveData`、`RuntimeMorphEvaluator`、`ClothingFitEvaluator`、`AnimationPlayer`、`FacialAnimator`、`SkinPackage` | 仅 3 顶点/合成骨架单测；`SkinPackage` 无纹理解码与渲染绑定；未接真实音频流 |
| **`uvw_avatar_import`** | **已实现(基础) / 部分缺失** | `source/avatar_import/`<br>`uvw_avatar_import_tests` 通过 | `IAvatarImporter`、`AvatarAssetBuilder`、`ObjImporter`、`GlbVrmImporter` | 实测 `ara_female_young_adult.glb` 缺失 34 个 `sparse` accessor、内嵌 `images`、`targets` 与 VRM 骨表 |
| **`uvw_avatar_render_bridge`** | **已实现(通用接口+Mock) / 未经验证(真实GPU)** | `source/avatar_render_bridge/`<br>`uvw_avatar_render_bridge_tests` 通过 | `IAvatarRenderBackend`、`AvatarRenderBridge` 生命周期与 Pose/Morph/Expression 派发 | **仅有 `RecordingBackend` Mock 单测，非真实 GPU 渲染**；缺 `RuntimeSkinOverride` / `HiddenFaceGroup` 接口 |
| **`avatar-inspector`** | **已实现(基础 CLI)** | `source/avatar_inspector/main.cpp` | CLI 打印基础骨架校验信息 | 未接入完整 `ObjImporter` / `GlbVrmImporter` 管线 |
| **Overte 渲染后端适配设计** | **设计完成 / 尚未实现** | `OVERTE_RENDERER_API_VERIFICATION.md`<br>`OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md` | 已核验 `graphics::Mesh`、`ModelMeshPartPayload`、`ModelCache`、`GeometryResource`、`updateClusterBuffer`、`setBlendshapeBuffer` 真实签名与约束 | **`OverteAvatarRenderBackend` 尚未实现**；`Model` 无公开内存 Geometry 注入接口，`GeometryResource::setGeometryDefinition` 为 `protected` |
| **Overte 宿主内存 Geometry 注入入口** | **尚未实现 / 未经验证** | `OVERTE_RENDERER_API_VERIFICATION.md` | 已定位 `ModelLoader -> HFMModel -> baker::Baker -> GeometryResource::setGeometryDefinition` 路径 | **Milestone 2A-4 首要阻塞项**：需先确定宿主侧受控注入入口与 `GeometryResourceWatcher` 生命周期 |
| **Overte `gpu-vk` 参考后端** | **尚未接入 / 未经验证** | `OVERTE_RENDERER_API_VERIFICATION.md` | 官方仓存在实验性 Vulkan 代码 | 未在本机编译运行，不作为当前已验证后端 |
| **`uvw_rhi` / Vulkan 1.3** | **尚未实现 / 未经验证** | `docs/RHI_EVALUATION.md`、`docs/TECH_STACK.md` | 仅文档对比 | 无任何 CMake Target 或源码 |
| **PC Viewer (`SDL3` / UI / Camera)** | **尚未实现** | `docs/PRODUCT_SPEC.md` | 仅规划 | 无窗口、输入、相机、Player UI 代码 |
| **World / ECS / Octree / AOI** | **尚未实现** | `docs/SYSTEM_ARCHITECTURE.md` | 仅规划 | 无代码 |
| **Physics (`Bullet` / `Jolt` Adapter)** | **尚未实现 / 未经验证** | `docs/TECH_STACK.md` | 仅规划 | 无代码 |
| **Audio / HRTF & Network / QUIC** | **尚未实现 / 未经验证** | `docs/SYSTEM_ARCHITECTURE.md` | 仅规划 | 无代码 |
| **Script Runtime (`Luau` / `Wasmtime` / `V8`)** | **尚未实现 / 未经验证** | `docs/TECH_STACK.md` | 仅规划 | 无代码 |
| **Global Services / Microservices** | **尚未实现** | `docs/SYSTEM_ARCHITECTURE.md` | 仅规划 | 无代码 |

---

## 二、关键技术约束与下一步

1. **不可跨越的实现约束**（依据 Overte 源码核验）：
   - `ModelMeshPartPayload` 不可由 UVW `MeshData` 直接构造，必须依赖已加载的 `ModelPointer`。
   - `GeometryResource::setGeometryDefinition` 为 `protected`（`ModelCache` 为 `friend`），且 `Model` 尚无公开内存 Geometry 注入 API。
   - `updateClusterBuffer` 需要 per-mesh cluster palette（需做 joint-to-cluster remap）。
   - `setBlendshapeBuffer` 需要 GPU `BlendshapeOffset` buffers 与 mesh 顶点数，不能直接传 Morph 权重。
2. **下一步任务**：进入 **Milestone 2A-4: Overte In-Memory Avatar Integration**，优先解决 Overte 宿主侧内存 Geometry 注入与资源生命周期，再推进 UVW-to-HFM 转换、静态网格显示验证与真实蒙皮/Morph 联调。
