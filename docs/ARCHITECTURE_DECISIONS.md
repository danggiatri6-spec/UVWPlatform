# 架构决策记录 (`ARCHITECTURE_DECISIONS.md`)

**阶段**：Phase 1.5 — 架构拍板与阶段二准备  
**状态**：核心方向已由项目负责人确认；图形 RHI 待阶段二/三原型实测后最终锁定。

---

## ADR-001：Game Studio 采用 Web/Tauri UI + 原生 C++ 渲染视口

- **决策**：Universal Game Studio 长期采用 **Web/Tauri UI 壳层 + 嵌入原生 C++20 渲染视口（`uvw_runtime`）**；**Dear ImGui 仅限开发调试/内部诊断面板使用**，不作为面向创作者的最终产品 UI。
- **核心约束**：Viewer 与 Game Studio **必须链接同一套 `uvw_runtime`**，共享同一套 ECS 布局、资产加载器、物理与渲染管线，严禁在 Studio 中另起一套不兼容运行时。
- **理由**：
  1. 复杂编辑器（项目管理器、节点材质/可视化脚本、资产商店、文档面板、代码编辑器 LSP/Monaco）在 Web 技术栈下的生态与布局效率远高于纯 C++ ImGui。
  2. 3D 主视口、地形雕刻、Avatar/动画预览直接由原生 C++ 视口渲染，避免跨进程纹理拷贝瓶颈。
  3. Dear ImGui 保留用于内部性能剖析（Profiler）、骨骼调试与研发期快速原型验证。

---

## ADR-002：脚本体系采用 Luau（首期游戏脚本）+ Wasmtime（未来扩展）

- **决策**：
  1. **Luau**（MIT，Roblox 开源）作为首期用户创作游戏脚本语言（含 Visual Scripting 编译目标）。
  2. **Wasmtime**（Apache-2.0）作为未来服务端扩展、高性能插件及多语言（Rust/C#/C++）游戏运行时。
  3. **统一 Game API 边界**：所有脚本运行在受控沙箱中，**严禁脚本直接访问内部 ECS 原始内存或引擎指针**；脚本只能通过平台定义的安全句柄（EntityHandle / ComponentProxy）与命令缓冲（Command Buffer）与运行时交互。
- **理由**：
  1. 彻底替换 Overte 基于 `libnode/22.23.4`（V8）的旧脚本架构，消除其巨大体积与函数对齐（`-falign-functions=32`）包袱。
  2. Luau 具备极低的沙箱内存开销、毫秒级热重载、类型检查（Luau Typed）与成熟的游戏生态心智模型，非常适合 Phase 2–4 快速落地。
  3. 提前抽象统一的 `IGameScriptHost` 接口，使未来接入 Wasmtime 无需重写上层游戏 API。

---

## ADR-003：图形 RHI 暂不拍板，基于实测审计后三选一

- **决策**：完成 **Diligent Engine**、**bgfx** 与 **自研轻量 Vulkan RHI** 的源码/许可/构建/能力审计后，**在完成最小原型验证前不锁定最终 RHI**（详见 [RHI_EVALUATION.md](file:///K:/UVW/docs/RHI_EVALUATION.md)）。
- **验证路径**：Phase 2 `prototypes/avatar_runtime/` 优先验证纯 C++ Avatar/IK/Facial 核心逻辑，并用最小可视化窗口验证渲染接入成本；Phase 3 启动前完成最终 RHI 选型锁定。

---

## ADR-004：Windows 11 x64 构建环境与磁盘分区策略

- **实测磁盘与工具现状**：
  - `C:` 盘仅余 `2.81 GB`（高危，严禁存放构建缓存与包管理器缓存）。
  - `K:` 盘当前余 `25.25 GB`（用于存放 `K:\UVW` 源码与文档，避免堆积大型 C++ Debug 符号与 `vcpkg` 缓存）。
  - `E:` 盘余 `19.61 GB`、`J:` 盘余 `24.95 GB`、`D:` 盘余 `16.95 GB`、`F:` 盘余 `11.36 GB`。
  - 本机已安装 `Visual Studio Professional 2022 (17.12.3)` 于 `F:\Program Files\Microsoft Visual Studio\2022\Professional`，但**尚未安装 `VC\Tools\MSVC`（C++ 桌面开发工作负载）**，且缺少 `cmake`、`ninja`、`vcpkg`、`python`、`VULKAN_SDK`。
- **环境配置决策**：
  1. 在现有 VS 2022 中追加安装 **“使用 C++ 的桌面开发”**（MSVC v143、Windows 11 SDK、CMake、Ninja）。
  2. 将 `VCPKG_ROOT`、`VCPKG_DOWNLOADS`、CMake `build/` 输出目录及 `TEMP/TMP` 统一指向空间较充裕的 **`J:\uvw_build\` 或 `E:\uvw_build\`**，严禁写入 `C:` 或塞满 `K:`。
  3. 仅使用 `RelWithDebInfo` / 精简符号配置，避免全量静态库 Debug `.pdb` 爆炸。

---

## ADR-005：三层 Canonical Rig 与 `.uvwa` 目录+ZIP 封装

- **决策**：
  1. UVW 统一采用 **Core（15 必选 + 7 可选，共 22 骨，`0x0001–0x00FF`）/ Extended（含 30 指骨连续 ID `0x0100–0x011D`，`0x011E` 起保留）/ Custom（`0x1000+`）** 三层 Canonical Rig 体系，稳定 `BoneID` 永久不变；严格区分 Canonical Semantic Rig、Actual Deform Skeleton 与 Source Skeleton（缺失 `Neck` 时使用虚拟语义锚点，不篡改原始骨架）。
  2. `.uvwa` 首期采用 **解包目录格式（编辑/调试/Studio）+ 标准 ZIP 归档容器（上传/下载/分发）**，**暂不开发自研单文件偏移容器**；明确保留 `sourceProvenance`、`unmappedData` 与 `customExtensions` 未知字段（详见 [UVWA_FORMAT_SPEC.md](file:///K:/UVW/docs/UVWA_FORMAT_SPEC.md)），并已通过 JSON Schema (Draft 2020-12) 与 Python 3.12 自动化校验门禁（13/13 测试通过，见 [AVATAR_VALIDATION_SPEC.md](file:///K:/UVW/docs/AVATAR_VALIDATION_SPEC.md)）。
- **理由与影响**：
  - 15 必选骨基线兼容 VRM 1.0 与历史 SL 资产，同时不削减未来手指/面部/奇幻/自定义骨骼扩展能力；
  - 目录 + ZIP 复用成熟生态，避免首期引入自研文件系统的额外复杂度与 bug 风险。

---

## ADR-006：Canonical Bone Registry 单一真值源（JSON → C++ & Python）

- **决策**：建立 `K:\UVW\source\avatar_core\schema\canonical_bones.json` 作为全部标准 `BoneID`、`BoneTier`、必选标志、父子关系与对称配对的**唯一真值源（Single Source of Truth）**。通过脚本 `K:\UVW\tools\gen_canonical_registry.py` 生成 C++20 静态表头文件，并由 Python 3.12 验证器直接读取同一份 JSON。
- **理由与影响**：彻底消除 C++ 运行时与 Python 自动化验证器各自维护两套骨骼注册表导致的 ID 漂移与语义分歧风险；生成器按 `id` 排序并嵌入 `kCanonicalRigVersion`/`kCanonicalGeneratorVersion`，保证跨平台、乱序输入下的逐字节确定性输出（已通过 Milestone 1C-1.1 审查）。

---

## ADR-007：`uvw_avatar_asset` 与 `uvw_avatar_core` 分层及静态/运行时分离

- **决策**：建立独立静态库 `uvw_avatar_asset` 链接 `uvw::avatar_core`（禁止重复定义 `SkeletonDefinition`、`BindPose`、`CanonicalRigBinding`、`CanonicalReferencePose` 与 `BoneID`），承载 `AvatarAsset`（`MeshData` 含版本化 `VertexAttributeLayout` 与 `UV1`、`SkinningData` 采用 CSR 变长每顶点影响、独立 `MaterialData`/`TextureRef`、跨 Mesh `LogicalExpression`、`MorphTargetData`、`AppearanceData`、`AssetExtensions`）。`AvatarAsset` 仅包含静态资产数据，严禁混入运行时姿态/动画/网络状态。
- **理由与影响**：保持 `avatar_core` 极简数学与骨架核心，支持多 Mesh 共用骨架、Static Mesh 与未来 CPU/GPU Runtime 各自压缩策略（已通过 Milestone 1D-1.1 审查，见 [MILESTONE_1D_1_1_AUDIT.md](file:///K:/UVW/research/MILESTONE_1D_1_1_AUDIT.md)）。

---

## ADR-008：`AvatarInstance` 只读共享资产与实例状态隔离

- **决策**：`uvw_avatar_runtime` 通过 `std::shared_ptr<const AvatarAsset>` 持有只读共享资产（禁止任何裸指针所有权与反向写入），`AvatarInstance` 显式禁止拷贝（保证 `AvatarInstanceId` 唯一性）并仅支持移动；每个 `AvatarInstance` 独占可变的 `RuntimePoseState`（直接复用 `PoseBuffer`）、`RuntimeMorphState`、`RuntimeAppearanceState`（含支持外部 `ResourceRef` 的 `RuntimeSkinOverride`）与 `AvatarRuntimeCapabilities`。
- **理由与影响**：多实例并发读取同一 `const AvatarAsset` 线程安全，单实例可变状态采用单写者隔离模型（详见 [AVATAR_RUNTIME_INSTANCE_SPEC.md](file:///K:/UVW/docs/AVATAR_RUNTIME_INSTANCE_SPEC.md)）。经 Milestone 1D-4 审计，未来接入资源系统时须采用“完整加载解码上传后再原子切换 `RuntimeSkinOverride`”及 `MaterialSemanticRole` 校验，防止半成品状态与误覆盖非皮肤材质。

---

## ADR-009：Phase 1 Overte 算法纯净 C++20 迁移与 `avatar_import` Mock 边界

- **决策**：
  1. 以 Overte commit `306d7a9f1aeb2877fec531227adaaa9d0f828dd2` 为参考，仅将 `AnimPose`（`inverse`、`mirrorX`、`blend`）与 `AnimSkeleton::getAbsolutePose`（`PoseBuffer::evaluateAbsolutePose`）的纯数学逻辑迁移至 `uvw_avatar_core`，彻底剥离 `Qt` / `QDebug` / `HFMModel` / `OpenGL` 依赖，并保留 Apache-2.0 溯源注释（详见 [PHASE1_OVERTE_MIGRATION_AND_GAP.md](file:///K:/UVW/research/PHASE1_OVERTE_MIGRATION_AND_GAP.md)）。
  2. 新增 `uvw_avatar_import` 静态库（`IAvatarImporter`、`AvatarAssetBuilder`、`ImportDiagnostics` 及 `MockVrmImporter` / `MockGltfImporter` / `MockSlBentoImporter`）与 `avatar-inspector` CLI，将二进制文件解析与统一资产构建/校验解耦。
  3. 全部 CMake 构建产物与 vcpkg 缓存隔离至 `J:\uvw_build\`，通过 [CMakePresets.json](file:///K:/UVW/source/CMakePresets.json) 管理 `clang-debug` / `clang-release`（当前环境未安装 MSVC，故 `msvc-release` 暂未启用）。
- **理由与影响**：保证 Avatar Core / Asset / Runtime / Import 四层纯 C++20 静态库零渲染与零 Viewer 符号污染（经 `llvm-nm` 验证），为后续 Phase 2 真实 glTF/VRM 解析器及动画系统提供可测试接口。

---

## ADR-010：确立“唯一标准 Avatar”优先战略，暂停多格式导入扩展

- **决策**：暂停 VRM、SL Bento 与任意 glTF 导入器的进一步扩展开发（保留已有 `uvw_avatar_import` 接口与 Phase 1 Mock 测试），将最高优先级调整为建立 **UVW 唯一标准 Avatar**（统一身体网格、男女共用骨骼拓扑、Head/Body 分区 Skin UV、统一 Morph/表情与穿戴规范），并实现标准 Avatar 在 Overte 渲染器中的真实显示。
- **理由与影响**：避免早期陷入多格式兼容性泥潭或出现多套并存的骨架/面部/动画运行时。未来所有外部模型均须经离线重绑定或重定向转换为 UVW 标准 Avatar，禁止在运行时引入第二套角色系统（差距审计见 [STANDARD_AVATAR_AUDIT.md](file:///K:/UVW/docs/STANDARD_AVATAR_AUDIT.md)）。


---

## ADR-011: Native Avatar 与 Imported Avatar 双轨架构 (Milestone 1D-3A)
- **决策**：在 `uvw::asset` 与 `uvw::runtime::avatar` 中确立 `AvatarOrigin::NativeMakeHuman` 与 `AvatarOrigin::ImportedExternal` 双轨制；外部模型即使带有 BlendShapes 或骨骼也不得开启 MakeHuman 原生 Morph Sliders；骨骼动画能力独立评估；存档显式记录 `origin`、`assetVersion` 与 `morphParamVersion`。
- **依据**：详见 [NATIVE_AND_IMPORTED_AVATAR_POLICY.md](file:///K:/UVW/docs/architecture/NATIVE_AND_IMPORTED_AVATAR_POLICY.md)。


---

## ADR-012: 一体式模板编辑 → 两段式标准导出与 `MakeSkinStudio` 共享动作系统
- **决策**：
  1. 皮肤编辑模板阶段（`MakeSkinStudio`）继续采用 MakeHuman 一体式 UV 布局，直接兼容 CC0 `skins01`/`skins02` 与照片图层融合；导出阶段自动通过三角面重映射与边缘扩边输出 **两段式 `HeadSkin` + `BodySkin` 2K 贴图** 及 `skin_override.json`。
  2. `MakeSkinStudio` 直接链接纯 C++20 的 `uvw::avatar_core`、`uvw::avatar_asset`、`uvw::avatar_runtime`（单向依赖，UVW 核心保持零 Qt 依赖），共用 UVW Canonical 64 骨标准与 `AnimationClip`/`AnimationPlayer` 动作系统。


---

## ADR-013: 2030 Desktop-First / XR-Ready 上位架构规范
- **决策**：正式将 UVW / OverteNext 的定位从“PCVR 引擎”调整为 **Desktop-First, XR-Ready 虚拟世界平台**，冻结四项上位约束：
  1. PC 与 PCVR 共享同一套 Viewer 与 Platform Runtime；
  2. Renderer（Vulkan 1.3 + RHI）、Camera、Input（SDL3 + 可选 OpenXR）、Interaction（可组合交互）全部解耦；
  3. Universal Avatar System 作为跨终端统一人物标准；
  4. 全球服务、主世界、游戏实例（Luau/Wasmtime 沙箱）分层独立。
- **规范全文**：[2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md)


---

## ADR-014: SL-style Heightfield Land Editing with Configurable Elevation Material Layers

- **Decision**:
  1. UVW first-generation land authoring uses an **SL-style heightfield brush workflow** (raise/lower, smooth, flatten, brush radius/strength and numeric target elevation). Free-form SketchUp-style triangle topology editing is not part of the first milestone.
  2. Terrain appearance uses a **configurable multi-layer elevation-driven material profile**. Creators can add/remove/reorder/enable layers; the authoring schema has no fixed four-layer or eight-layer limit.
  3. Each layer supports centimetre-increment elevation thresholds (0.01 m), independent transition widths, overlapping elevation ranges and PBR material references. Optional slope influence can refine the elevation result.
  4. Height sample spacing, terrain chunk size, material threshold precision and texture resolution are independent parameters. Centimetre-level material thresholds do not require a one-centimetre heightfield grid.
  5. Final height sample spacing and chunk dimensions remain open until a representative Windows prototype compares candidate values and records measured CPU/GPU/memory/update costs.
  6. Heightfield data and material profiles are persisted independently. Height edits must not silently erase material-layer settings. A future manual material-mask extension may be added separately, but is not required for the first milestone.
- **Rationale**: This preserves an approachable land-editing workflow for a large shared world, avoids the complexity of user-editable triangle topology and per-triangle textures, and provides rich terrain stratification through continuous multi-layer material blending.
- **Specification**: [UNIVERSAL_TERRAIN_SYSTEM.md](architecture/UNIVERSAL_TERRAIN_SYSTEM.md).
- **Implementation plan**: [TERRAIN_ROADMAP.md](TERRAIN_ROADMAP.md).
- **Status**: Architecture baseline only; no implementation or performance result is implied.
