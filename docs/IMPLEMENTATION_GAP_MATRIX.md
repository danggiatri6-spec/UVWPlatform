# UVW 实现差距矩阵 (`IMPLEMENTATION_GAP_MATRIX.md`)

 > **基线**：GitHub `danggiatri6-spec/uvw` `feature/platform-world-runtime-core`（当前集成基线；须随每次里程碑更新）。

| 系统 / 能力项 | 审计状态 | 源码与测试证据 | 实际完成边界与缺失项 |
| :--- | :--- | :--- | :--- |
| **Canonical 64 骨标准与注册表** | **已由源代码确认**<br>**已由自动化测试验证** | `source/avatar_core/schema/canonical_bones.json`<br>`CanonicalBoneRegistry` (`CanonicalBoneRegistry.hpp/.cpp`)<br>`CanonicalRegistryTests.cpp` | Core 22 + 指骨 30 + 面部 4 + Twist 8 骨已实现并生成；缺少 Socket 挂点枚举与实际资产绑定。 |
| **骨骼树 / BindPose / FK / 蒙皮矩阵** | **已由源代码确认**<br>**已由自动化测试验证** | `SkeletonDefinition`、`BindPose`、`PoseBuffer`<br>`AvatarCoreTests.cpp`、`CanonicalRegistryTests.cpp` | FK、绝对姿态与 `skinMatrices()` 就绪；`BodyProportionProfile` 仅缩放参考 T-Pose，未作用于实际 `AvatarAsset` 骨骼实例。 |
| **双轨 AvatarAsset 与校验器** | **已由源代码确认**<br>**已由自动化测试验证** | `AvatarOrigin`、`NativeAvatarManifest`、`AvatarAssetValidator::validate()`<br>`AvatarAssetTests.cpp` (Test Cases 1–15) | 数据结构与内存校验就绪；缺少 `.uvwa` 磁盘打包/解包读写器，尚无内置男女 `.uvwa` 身体文件。 |
| **AvatarInstance 与双轨能力隔离** | **已由源代码确认**<br>**已由自动化测试验证** | `AvatarInstance`、`AvatarRuntimeCapabilities`、`AvatarSaveData`<br>`AvatarRuntimeTests.cpp` (Test Cases 1–14) | 生命周期、UI 能力查询与存档 JSON 往返就绪；存档尚未接入磁盘读写管线。 |
| **Morph 求值器 (`RuntimeMorphEvaluator`)** | **已由源代码确认**<br>**已由自动化测试验证** | `RuntimeMorphEvaluator::evaluateMeshDeltas()`<br>`AvatarRuntimeTests.cpp` (Test Case 15) | 仅在 3 顶点三角形单测中验证权重累加；未接入 GPU Vertex/Compute 缓冲，未用真实人体 Morph 验证。 |
| **服装拟合 (`ClothingFitEvaluator`)** | **已由源代码确认**<br>**已由自动化测试验证** | `ClothingFitBinding`、`HiddenFaceGroup`、`ClothingFitEvaluator`<br>`AvatarAssetTests.cpp` (15)、`AvatarRuntimeTests.cpp` (17) | 仅在 3 顶点单测中验证重心公式；未经过真实人体+真实服装穿模验证，未实现 `HiddenFaceGroup` 渲染剔除。 |
| **动作播放器 (`AnimationPlayer`)** | **已由源代码确认**<br>**已由自动化测试验证** | `AnimationClip::sampleTrack()`、`AnimationPlayer::update()`<br>`AvatarRuntimeTests.cpp` (Test Case 16) | 仅验证单根骨骼关键帧插值；无动画状态机/混合树、无 TwoBone/CCD IK、无外部动画文件加载。 |
| **面部动画 (`FacialAnimator`)** | **已由源代码确认**<br>**已由自动化测试验证** | `ProceduralBlink`、`EyeGazeController`、`LipSyncDriver`<br>`AvatarRuntimeTests.cpp` (Test Case 18) | 仅在合成骨架上验证权重/角度限位数值；未经真实人脸网格视觉验证，未接入真实音频流。 |
| **独立皮肤包 (`SkinPackage`)** | **已由源代码确认**<br>**已由自动化测试验证** | `parseSkinPackageJson()`、`applySkinPackage()`、`exportSkinPackageFromInstance()`、`saveSkinPackageToFile()`<br>`AvatarRuntimeTests.cpp` (Test Cases 19–20) | 仅完成 JSON 清单读写与 `RuntimeSkinOverride` 元数据挂载；**未进入渲染路径**（无 PNG/KTX2 解码与 GPU 纹理绑定）。 |
| **真实 OBJ / GLB / VRM 导入器** | **已由源代码确认**<br>**已由自动化测试验证** | `ObjImporter`、`GlbVrmImporter`<br>`AvatarImportTests.cpp` | 仅验证内存最小 OBJ 四边形与内存构造 15 骨 GLB；缺 `.mtl` 贴图、GLB 贴图/Morph/动画、`sparse`、`VRMC_vrm` 骨表映射与真实外部文件测试。 |
| **AvatarRenderBridge（引擎无关接口）** | **已实现并有单元测试** | `source/avatar_render_bridge/`、`AvatarRenderBridgeTests.cpp` | 已有 AvatarInstance 到抽象 `IAvatarRenderBackend` 的同步桥接；尚无完整生产级 GPU 后端、纹理资源管线及 Viewer 集成。该模块不是 Overte Renderer 集成。 |
| **Vulkan 1.3 / RHI 抽象层** | **仅有文档描述**<br>**尚未实现** | `docs/RHI_EVALUATION.md`、`docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md` | 存在 `ADR-003` 暂不锁定与新文档表述不一致；无任何 RHI 代码或最小渲染原型。 |
| **桌面 Viewer** | **存在 V0 诊断原型；产品 Viewer 尚未实现** | `source/v0_viewer/`、`source/v0_viewer/main.cpp` | 已有 Windows-only Win32/OpenGL Avatar 诊断窗口与测试；尚非 SDL3 Viewer，无完整世界加载、玩家控制、Creator Mode 或平台 UI，实际窗口/视觉验收仍须独立证明。 |
| **World Core 身份/坐标/Transform 基础** | **已实现；Ubuntu 8/8 CTest 通过，Windows 最新复验待完成** | `source/world_core/`、`WorldCoreTests.cpp` | 已有 128-bit Entity ID、256m cell + double local offset 的大世界坐标、相对原点转换及 Transform 校验；尚不包含 ECS、Chunk 管理、Tick、序列化或物理。 |
| **UVW EntityTree 生命周期 Adapter** | **已实现 Host 源码与补丁；真实 Overte 构建待验收** | `integrations/overte/OverteEntityTreeAdapter.*`；补丁 `0002` 同时扩展 `libraries/entities/CMakeLists.txt` | 已实现基于 `EntityTree::addEntity/updateEntity/findEntityByEntityItemID/deleteEntity` 的创建、更新、查询、删除；仅操作本实例创建并跟踪的 ID，避免覆盖/删除外部实体。尚未在真实 Overte Qt Host 编译或运行。 |
| **Overte Region 坐标 / Entity ID Adapter** | **已实现；Ubuntu 8/8 CTest 通过，Windows 最新复验待完成** | `integrations/overte/OverteRegionCoordinates.*`、`OverteEntityId.*`、对应 Catch2 tests | 已实现 WorldPosition ↔ region-local float 的双向转换、距离/精度预算校验，以及 WorldEntityId ↔ RFC 4122 16-byte UUID 的确定性映射；已被 Host EntityTree Adapter 调用。 |
| **Overte 内核复用边界审计** | **源码审计完成；集成未验收** | `docs/OVERTE_KERNEL_REUSE_AUDIT_2026-12-06.md`；固定 Overte commit `c06508d` | 已核验 EntityTree/Octree、EntityServer ownership、AvatarMixer、AvatarManager/Renderer、Bullet/CharacterController；明确复用边界；已有独立坐标与 UUID Adapter。尚无 Overte Host + UVW 联合构建、真实 Scene 显示或 headless 权威 Region 验收。 |
| **World ECS / Chunk / 空间索引 / Jolt 物理** | **尚未实现** | `source/` 模块清单、`docs/SYSTEM_ARCHITECTURE.md`、`docs/TECH_STACK.md` | Overte EntityTree/Octree 复用审计已完成：先用适配器复用现有场景树与局部查询；仅当纵向切片证明缺口后再决定自有 ECS/空间索引。Overte 已有 Bullet 与本地 CharacterController，但尚无经验证的 UVW headless 权威物理；暂不预先引入 Jolt。 |
| **权威区域服务 / 多客户端复制 / 空间语音 / 游戏沙箱 / 平台服务** | **尚未实现** | `source/` 当前模块清单、`docs/SYSTEM_ARCHITECTURE.md`、`docs/TECH_STACK.md` | 尚无 Region Authority、会话/网络复制、兴趣管理、持久化、空间语音、Luau Game Host、世界/游戏目录、身份与调度服务。 |
| **根目录工程管理与可移植构建** | **已修复；Ubuntu 最新全工作区构建与测试通过，Windows 最新复验待完成** | `README.md`、`source/CMakePresets.json` | 已增加仓库入口、构建命令和 `VCPKG_ROOT` 环境变量驱动的 portable presets；CMake presets 已在 Ubuntu/Windows CI 中解析；最新 Windows 完整构建复验仍在进行。 |
