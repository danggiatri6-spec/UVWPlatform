# UVW 实现差距矩阵 (`IMPLEMENTATION_GAP_MATRIX.md`)

> **基线**：GitHub `danggiatri6-spec/uvw` `main` (`cefa8a6b24508f355933cf70f3959bdf8802c176`)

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
| **Overte `AvatarRenderBridge`** | **尚未实现** | `source/` 全目录检索无对应实现 | 无渲染器桥接代码，当前无法在 Overte 渲染器中显示 UVW Avatar。 |
| **Vulkan 1.3 / RHI 抽象层** | **仅有文档描述**<br>**尚未实现** | `docs/RHI_EVALUATION.md`、`docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md` | 存在 `ADR-003` 暂不锁定与新文档表述不一致；无任何 RHI 代码或最小渲染原型。 |
| **SDL3 桌面 Viewer** | **仅有文档描述**<br>**尚未实现** | `docs/PRODUCT_SPEC.md`、`docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md` | 无窗口、相机、输入或界面代码，无法启动进入世界。 |
| **世界 ECS / Octree / Jolt 物理** | **仅有文档描述**<br>**尚未实现** | `docs/SYSTEM_ARCHITECTURE.md`、`docs/TECH_STACK.md` | 无 `uvw_ecs`、无 Octree、无 `uvw_physics`。 |
| **网络同步 / 空间语音 / 沙箱 / OpenXR / 服务端** | **仅有文档描述**<br>**尚未实现** | `docs/SYSTEM_ARCHITECTURE.md`、`docs/TECH_STACK.md` | 均无源码实现。 |
| **根目录工程管理与可移植构建** | **已由源代码确认** | `README.md`、`source/CMakePresets.json` | 根 `README.md` 仅 1 行；预设硬编码本地 `K:/UVW` 与 `J:/uvw_build` 路径。 |
