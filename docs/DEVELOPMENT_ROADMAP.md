# 分阶段研发路线图与原型验证计划 (`DEVELOPMENT_ROADMAP.md`)

**开发纪律**：每个阶段/里程碑必须以**最小可运行原型 + 自动化测试 + 明确验收标准 + 文档更新与代码一致性核对**收尾；没有文档交付与一致性检查，不算里程碑完成。

## 当前执行优先级修正（2026-12-06）

**产品目标始终是全球虚拟世界与 UGC 游戏平台，不是 Avatar/服装制作工具。** Avatar 子系统已经形成可复用基础能力，但不得继续无限扩张为独立主线。当前代码分布、缺口与产品级纵向切片要求统一以 [PLATFORM_ENGINEERING_DIRECTION.md](PLATFORM_ENGINEERING_DIRECTION.md) 为准。

后续主线调整为：

1. **Playable World Runtime**：先冻结 Entity / Transform / 64-bit WorldPosition / Chunk / Tick / Serialization 的最小契约，建立可测试的无渲染世界运行时。
2. **Viewer / Renderer**：优先把 UVW Platform Runtime 接入现有 Overte Interface 与 Renderer，形成真实桌面可玩闭环；`v0_viewer` 继续作为诊断工具。SDL3 + Vulkan/RHI 仅保留为独立对照原型，完成同场景实测前不另起第二套正式 Viewer，也不提前锁定 RHI。
3. **Authoritative Region + Multiplayer**：同一 World Runtime 同时服务本地 Viewer 与 headless Region Host；实现服务器权威状态、客户端预测/插值、空间兴趣管理和两客户端验收。
4. **Persistent World + Platform Services**：再接入世界目录、持久化、身份/权限、社交语音、区域切换和资产分发。
5. **UGC Game Runtime + Studio**：最后打通 Luau 沙箱、游戏实例调度与共享运行时的 Game Studio 工作流。

在开始自研 ECS、空间索引或物理层前，先审计 Overte EntityTree/Octree、Avatar Mixer、Renderer 与现有网络通道，优先复用成熟内核并建立 UVW Adapter，避免重复实现。该项源码审计已完成，决策与限制见 [OVERTE_KERNEL_REUSE_AUDIT_2026-12-06.md](OVERTE_KERNEL_REUSE_AUDIT_2026-12-06.md)：首期复用 Overte Interface/Renderer、EntityTree 场景兼容层、AvatarManager/AvatarMixer；EntityServer 的客户端 simulation-owner 租约不等于服务器权威玩法模拟；先验证现有 Bullet 客户端角色控制，再决定是否需要 Jolt。 目前已增加 Qt-free 坐标/UUID 适配器，以及调用 Overte 原生 EntityTree add/update/find/delete 的 Host 生命周期 Adapter；后者仍需固定版本 Overte Host 编译与运行验收。Avatar 当前只做阻塞纵向切片的必要工作：Overte 真实 GPU 显示、基础 locomotion/animation、玩家外观加载。服装拟合算法、皮肤编辑器和额外 Avatar 功能不再作为当前最高优先级。


---

## 阶段一 / 1.5：项目规划、源码审计与架构决策（已完成）
- **交付物**：`docs/{PROJECT_OVERVIEW,PRODUCT_SPEC,SYSTEM_ARCHITECTURE,TECH_STACK,DEVELOPMENT_ROADMAP,ARCHITECTURE_DECISIONS,UNIVERSAL_AVATAR_SPEC,RHI_EVALUATION}.md` 与 `research/*`（4 份）。
- **状态**：已完成并获批进入 Milestone 1。

---

## 里程碑 1A：独立 `uvw_avatar_core` 数学与骨架基础核心（已完成并文档化）
- **源码位置**：`K:\UVW\source\avatar_core\`（纯 C++20，零 Qt/V8/HFM/RHI，依赖 `glm@1.0.3` + `catch2@3.16.1`）。
- **验收报告**：[MILESTONE_1A_REPORT.md](file:///K:/UVW/docs/MILESTONE_1A_REPORT.md)（`All tests passed (779 assertions in 6 test cases)`）。

---

## 里程碑 1B：三层 Canonical Rig 与 `.uvwa` 标准设计（规范纠错与数学验证完成，待批准下一阶段）
- **规格文档**：
  - [CANONICAL_RIG_AND_UVWA_SPEC.md](file:///K:/UVW/docs/CANONICAL_RIG_AND_UVWA_SPEC.md) — Core(15+7=22)/Extended(30指骨 `0x0100–0x011D`)/Custom 三层骨架、三骨架区分与 `Neck` 缺失处理规范
  - [UVWA_FORMAT_SPEC.md](file:///K:/UVW/docs/UVWA_FORMAT_SPEC.md) — `.uvwa` 首期解包目录 + ZIP 归档规范（16 域、路径安全、SHA-256 与未知扩展保留）
  - [AVATAR_FORMAT_MAPPING.md](file:///K:/UVW/research/AVATAR_FORMAT_MAPPING.md) — VRM 0.x/1.0、glTF 2.0、SL Bento、SL Classic 完整 $4\times4$ 转换矩阵与已验证四元数
  - [MILESTONE_1B_VALIDATION.md](file:///K:/UVW/research/MILESTONE_1B_VALIDATION.md) — JSON Schema 与 Python 3.12 自动化校验规则设计
  - [verify_coord_transforms.py](file:///K:/UVW/tests/verify_coord_transforms.py) — VRM 0.x 与 SL Bento 矩阵/四元数独立数学验证脚本（实测通过）

---

## 里程碑 1C-0 / 1C-0.1：Canonical Avatar 标准自动化验证与质量审查（已完成并文档化）
- **Schema**：`K:\UVW\source\avatar_core\schema\{canonical_rig,rig_mapping,uvwa_manifest}.schema.json`
- **Python 3.12 验证器与依赖锁定**：`K:\UVW\tests\avatar_validator\`（`requirements.txt` 锁定 `jsonschema==4.26.0`；`Ran 13 tests in 0.201s — OK`）
- **验证规范与报告**：[AVATAR_VALIDATION_SPEC.md](file:///K:/UVW/docs/AVATAR_VALIDATION_SPEC.md)、[MILESTONE_1B_VALIDATION.md](file:///K:/UVW/research/MILESTONE_1B_VALIDATION.md)

---

## 里程碑 1C-1 / 1C-1.1：Native Avatar Core 增量开发与最终审查（已完成并文档化）
- **单一真值源与确定性代码生成**：[canonical_bones.json](file:///K:/UVW/source/avatar_core/schema/canonical_bones.json) → [gen_canonical_registry.py](file:///K:/UVW/tools/gen_canonical_registry.py) → `CanonicalBoneTable.generated.hpp`（56 骨，version `1.0.0`，generator `1.0.0`）
- **新增 C++ 核心模块**：`CanonicalBoneRegistry`、`CanonicalRigBinding`（支持 Core/Extended/Custom 与 `MappingRole`）、`CanonicalReferencePose` + `ReferencePoseValidator`（已修正非对称实际骨架校验）
- **实测结果**：
  - C++ 单元测试（保留全部 1A/1C-1 用例）：`All tests passed (825 assertions in 11 test cases)`
  - Python/C++ 一致性与确定性验证：`Ran 15 tests in 0.232s — OK`
  - 审查报告：[MILESTONE_1C_1_1_AUDIT.md](file:///K:/UVW/research/MILESTONE_1C_1_1_AUDIT.md)

---

## 里程碑 1D-1 / 1D-1.1：Avatar 统一资产数据模型设计与边界审查（已完成并文档化）
- **新增模块**：`K:\UVW\source\avatar_asset\`（静态库 `uvw_avatar_asset`，支持多 Mesh/多 Layout/UV1、CSR 变长蒙皮、Static Mesh、跨 Mesh `LogicalExpression`、共享纹理与资源引用完整性校验）
- **新增 Schema**：[avatar_asset.schema.json](file:///K:/UVW/source/avatar_core/schema/avatar_asset.schema.json)
- **文档交付**：[AVATAR_ASSET_DATA_MODEL.md](file:///K:/UVW/docs/AVATAR_ASSET_DATA_MODEL.md)、[AVATAR_ASSET_VALIDATION.md](file:///K:/UVW/docs/AVATAR_ASSET_VALIDATION.md)、[MILESTONE_1D_1_DESIGN_REVIEW.md](file:///K:/UVW/research/MILESTONE_1D_1_DESIGN_REVIEW.md)、[MILESTONE_1D_1_1_AUDIT.md](file:///K:/UVW/research/MILESTONE_1D_1_1_AUDIT.md)
- **实测结果**：
  - `uvw_avatar_core_tests`：`All tests passed (825 assertions in 11 test cases)`
  - `uvw_avatar_asset_tests`：`All tests passed (55 assertions in 9 test cases)`
  - Python Validator：`Ran 15 tests in 0.220s — OK`
- **Planned（后续里程碑，本阶段未实现）**：`avatar_runtime`（IK/动画混合/Morph 计算/GPU 蒙皮）、`avatar_import`（VRM/glTF/SL 导入器）、ZIP 打包器。

---

## 里程碑 1D-2 / 1D-3：Avatar Runtime Instance 基础与 Skin Override 修复（已完成并文档化）
- **模块**：`K:\UVW\source\avatar_runtime\`（`AvatarInstance` 不可拷贝+移动重置、`RuntimeSkinOverride` 独立 Head/Body 外部纹理覆盖、`hasValidAppearance` 实测校验）
- **文档交付**：[AVATAR_RUNTIME_INSTANCE_SPEC.md](file:///K:/UVW/docs/AVATAR_RUNTIME_INSTANCE_SPEC.md)、[AVATAR_RUNTIME_VALIDATION.md](file:///K:/UVW/docs/AVATAR_RUNTIME_VALIDATION.md)、[MILESTONE_1D_2_DESIGN_REVIEW.md](file:///K:/UVW/research/MILESTONE_1D_2_DESIGN_REVIEW.md)
- **实测结果**：
  - Debug & Release 双版本 `ctest`（`uvw_avatar_core_tests`、`uvw_avatar_asset_tests`、`uvw_avatar_runtime_tests`）：**3/3 全部通过**（0 Error, 0 Warning）
  - Python Validator：`Ran 15 tests in 0.307s — OK`
- **Planned（后续里程碑）**：IK（TwoBone/CCD）、动画重定向与混合、LBS/Morph 计算、渲染与导入器。

---

## 里程碑 1D-4：Runtime Skin Override 真实资源集成审计（已完成审计，渲染路径待 RHI 阶段）
- **审计报告**：[MILESTONE_1D_4_SKIN_INTEGRATION_AUDIT.md](file:///K:/UVW/research/MILESTONE_1D_4_SKIN_INTEGRATION_AUDIT.md)
- **实测结论**：`RuntimeSkinOverride` 数据保存、实例隔离与 `AvatarInstance` 移动赋值资源释放（`use_count` 实测）全部通过；真实图片解码、GPU Texture 上传与 Renderer 绘制因尚未引入 RHI 与资源加载器而处于明确阻塞状态。

---

## 阶段二（后续）：完整 `avatar_runtime` 原型（IK / Facial / Importer）

> **为什么先做 Avatar Runtime？**  
> Avatar（骨骼、Retargeting、IK、面部表情、USUV 基础）是连接 Viewer、Game Studio 与社交体验的最大技术风险点之一。必须在脱离 Overte、脱离 Qt、脱离 V8 的纯 C++20 环境中跑通。

### 2.1 原型范围 (`prototypes/avatar_runtime/`)
1. **环境准备**：在现有 VS 2022 (`F:\Program Files\Microsoft Visual Studio\2022\Professional`) 补充 C++20 MSVC/CMake/Ninja 工作负载；vcpkg 与构建输出目录置于 `J:\uvw_build\`（严禁占用 `C:`/`K:`）。
2. **纯 C++20 核心库 (`uvw_avatar_core`)**：
   - **零 Qt、零 V8、零网络库依赖**。
   - 使用 `fastgltf`/`cgltf` 独立加载 `.glb` 与 `.vrm` 模型（详见 [UNIVERSAL_AVATAR_SPEC.md](file:///K:/UVW/docs/UNIVERSAL_AVATAR_SPEC.md)）。
   - 实现 Universal Rig（Canonical Humanoid Skeleton）、VRM/glTF 导入映射与 `Bento` 骨骼兼容映射表验证。
   - 移植并重写 Overte `AnimInverseKinematics`（TwoBone IK + CCD IK）与基础混合求值器。
   - 实现基础程序化眨眼（Procedural Blink）、眼球注视（Eye Gaze）及 BlendShape 权重驱动。
3. **可视化测试程序 (`avatar_viewer_test`)**：
   - 使用轻量隔离测试窗口（如 SDL3 + Dear ImGui 调试面板，**仅限研发调试**）展示蒙皮网格、骨骼调试线、IK 目标拖拽与 BlendShape 滑块。
4. **自动化单元测试 (`avatar_unit_tests`)**：
   - 覆盖骨骼映射、TwoBone/CCD IK 收敛精度、BlendShape 钳制、程序化眨眼与注视角度限制。

### 2.2 阶段二验收标准
- [ ] `uvw_avatar_core` 纯 C++20 编译通过，零 Qt、零 V8 依赖。
- [ ] 成功加载 VRM、标准 glTF 与 Bento 映射测试资产，验证骨骼映射无错位。
- [ ] TwoBone IK 与 CCD IK 在头部/双手目标驱动下收敛误差满足阈值且无万向节死锁。
- [ ] 自动化单元测试全部通过，可视化测试程序可稳定 60 FPS 运行。
- [ ] 完成 `DiligentCore` vs `原生 Vulkan` 最小对比验证，锁定 Phase 3 RHI 方案。

---

## 阶段三：PC 桌面 Viewer 最小世界运行时与 RHI/物理/网络底座
- **核心目标**：搭建 `uvw_rhi`（Vulkan 1.3）+ `SDL3`（桌面窗口/键鼠/手柄）+ `uvw_ecs`（EnTT + 64 位坐标）+ `uvw_physics`（Jolt）；PC 第三人称/第一人称漫游与 Creator Mode 优先落地（OpenXR 保留为可选扩展）。
- **验收标准**：
  - [ ] Viewer 可加载多区块测试世界，支持 Player Mode 漫游与 Creator Mode 基础物体摆放入库。
  - [ ] 多人通过 QUIC 连接同一权威区域节点，可见彼此 Avatar 同步与空间语音（Opus + HRTF）。

---

## 阶段四：沙箱游戏实例与 Game Studio MVP
- **核心目标**：打通 Wasmtime/Luau 沙箱游戏实例调度，发布 Universal Game Studio MVP（Project Manager + Scene/Avatar/Code/Profiler + 一键打包发布）。
- **验收标准**：
  - [ ] 同一套 `uvw_runtime` 同时驱动 Viewer 与 Game Studio 视口。
  - [ ] 恶意死循环/超内存测试游戏在沙箱内被强制熔断，主世界与 Viewer 客户端零卡顿、零崩溃。

---

## 阶段五：平台服务完善、XR 深化（OpenXR 1.1+）、移动端伴侣与跨平台
- **核心目标**：完善授权区域运营后台、全球资产 CAS/CDN、合规审计、macOS/Linux 移植及移动端社交伴侣上线。

---

## 阶段执行记录：Phase 1 — Native Avatar Core 与统一导入基础设施（已完成）
- **基线环境**：`K:\UVW\source\CMakePresets.json` 启用 `clang-debug` 与 `clang-release` 异盘构建（`J:\uvw_build\`）；MSVC 未安装故 `msvc-release` 暂未验证。
- **核心交付**：
  - [x] Overte `AnimPose`（`inverse`/`mirrorX`/`blend`）与 `AnimSkeleton::getAbsolutePose`（`PoseBuffer::evaluateAbsolutePose`）纯 C++20 迁移与 Apache-2.0 溯源归档。
  - [x] `uvw_avatar_import`（`IAvatarImporter`、`AvatarAssetBuilder`、`ImportDiagnostics`、`MockVrmImporter`/`MockGltfImporter`/`MockSlBentoImporter`）。
  - [x] `avatar-inspector` CLI 与 `uvw_avatar_import_tests`（8 项 Catch2 测试全部通过）。
  - [x] `llvm-nm` 符号隔离扫描确认零 Qt / OpenGL / Overte Viewer 依赖，详见 [PHASE1_IMPLEMENTATION_REPORT.md](file:///K:/UVW/docs/PHASE1_IMPLEMENTATION_REPORT.md)。

---

## 阶段执行方向修正：建立 UVW 唯一标准 Avatar（当前最高优先级）
- **方向决策**：暂停 VRM / SL Bento / 任意 glTF 多格式导入扩展，集中建立 UVW 单一标准 Avatar 体系（详见 [STANDARD_AVATAR_AUDIT.md](file:///K:/UVW/docs/STANDARD_AVATAR_AUDIT.md) 与 `ADR-010`）。
- **核心里程碑**：
  - [x] 完成 `avatar_core` / `avatar_asset` / `avatar_runtime` 与标准 Avatar 规范差距审计。
  - [ ] 补齐标准 Avatar 规范（Twist 骨骼、男女共用骨长/体型参数、`MaterialSemanticRole`、Head/Body UV 布局、标准 Morph/Viseme 清单、服装遮罩）。
  - [ ] 建立标准 Base Avatar 资产（Male / Female 共用拓扑与骨骼）。
  - [ ] 审计并打通 Overte 渲染桥接（`AvatarRenderBridge`），实现标准 Avatar 真实显示与 Skin / Morph / 服装 / 动画验证。


---

## Milestone 1D-3A：Native Avatar 与 Imported Avatar 双轨架构（已完成）
- 完成 `AvatarOrigin`、`NativeAvatarManifest`、`AvatarCapabilities`、UI 能力查询接口与 `AvatarSaveData` 序列化实现，并通过 Debug / Release 全量 CTest 验收（详见 [MILESTONE_1D_3A_ACCEPTANCE_REPORT.md](file:///K:/UVW/docs/MILESTONE_1D_3A_ACCEPTANCE_REPORT.md)）。


---

## Milestone 1D-3B：标准骨架 Twist 骨/比例、材质语义、服装遮罩与 Morph 求值（已完成）
- **核心骨架扩展（`uvw_avatar_core`）**：在 [canonical_bones.json](file:///K:/UVW/source/avatar_core/schema/canonical_bones.json) 增补 8 根四肢 Twist 骨（扩展至 64 骨，`ID 576..583`）与 `RigCapabilities::hasTwistBones`；在 `CanonicalReferencePose` 新增 `BodyProportionProfile` 与 `buildScaledTPose()` 支持男女骨长比例缩放。
- **资产语义与防穿模（`uvw_avatar_asset`）**：新增 `MaterialSemanticRole`（`HeadSkin`、`BodySkin`、`Eyes`、`Teeth` 等）、`MorphCategory::Muscle`、`HiddenFaceGroup` 服装遮罩元数据与索引越界校验。
- **运行时 Morph 求值与换肤语义保护（`uvw_avatar_runtime`）**：新增 `RuntimeMorphEvaluator`（严格按 `AvatarCapabilities` 分组求值并叠加 `LogicalExpression`），`RuntimeAppearanceState::setSkinOverride` 校验材质语义角色，Debug / Release CTest `4/4` 全部通过。


---

## Milestone 1D-3C：动作系统基线（`AnimationClip` / `AnimationPlayer`）与皮肤管线决策（已完成）
- 新增 [AnimationClip.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AnimationClip.hpp) / [AnimationClip.cpp](file:///K:/UVW/source/avatar_runtime/src/AnimationClip.cpp) 与 [AnimationPlayer.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AnimationPlayer.hpp) / [AnimationPlayer.cpp](file:///K:/UVW/source/avatar_runtime/src/AnimationPlayer.cpp)：基于稳定 Canonical `BoneID` 关键帧插值（线性平移/缩放 + 最短路径四元数 SLERP），自动受 `AvatarInstance::canUseAnimation()` 门禁约束。
- 在 [ARCHITECTURE_DECISIONS.md](file:///K:/UVW/docs/ARCHITECTURE_DECISIONS.md) 记录 `ADR-012`（一体式模板编辑 → 两段式标准导出；`MakeSkinStudio` 共享 UVW 原生骨骼与动作系统）。
- Debug / Release 双版本 `ctest` `4/4` 全部通过。


---

## Milestone 1D-3D：服装自动拟合系统（`ClothingFitBinding` + `ClothingFitEvaluator`）（已完成）
- 在 [AppearanceData.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/AppearanceData.hpp) 新增 `ClothingVertexFit` 与 `ClothingFitBinding`（MakeHuman `.mhclo` 重心表面拟合机制），并在 [AvatarAssetValidator.cpp](file:///K:/UVW/source/avatar_asset/src/AvatarAssetValidator.cpp) 增加网格索引、顶点数量与重心权重归一化校验。
- 新增 [ClothingFitEvaluator.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/ClothingFitEvaluator.hpp) / [ClothingFitEvaluator.cpp](file:///K:/UVW/source/avatar_runtime/src/ClothingFitEvaluator.cpp) 及 `AvatarInstance::evaluateClothingPositions()`：服装自动跟随人体 Morph 变形结果 + 法线偏移实时更新。
- Debug / Release 双版本 `ctest` `4/4` 全部通过。


---

## Milestone 1D-3E：面部动画系统（`FacialAnimator`）（已完成）
- 新增 [FacialAnimator.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/FacialAnimator.hpp) 与 [FacialAnimator.cpp](file:///K:/UVW/source/avatar_runtime/src/FacialAnimator.cpp)，融合 Overte 与 VRChat 设计经验：
  - `ProceduralBlink`：自然眨眼曲线（35% 快速闭眼 + 65% 平滑睁眼 + 随机间隔）；
  - `EyeGazeController`：LookAt + 空闲微眼跳（Micro-Saccade），限位 Pitch ±20° / Yaw ±30°，驱动 `LeftEye`/`RightEye` 骨骼与眼睑微动；
  - `LipSyncDriver`：标准 15 Viseme（`viseme.sil` ~ `viseme.ou`）+ 音频振幅包络回退模式，联动 `Jaw` 骨骼张合；
  - `FacialAnimator` 三层优先级混合（Base → Speech → Mood/Override，说话时自动衰减嘴部冲突情绪权重）。
- Debug / Release 双版本 `ctest` `4/4` 全部通过。


---

## Milestone 1D-3F：SL-style 独立皮肤包加载器（`SkinPackage`）与存档持久化（已完成）
- 新增 [SkinPackage.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/SkinPackage.hpp) 与 [SkinPackage.cpp](file:///K:/UVW/source/avatar_runtime/src/SkinPackage.cpp)：支持解析 `MakeSkinStudio` 导出的 `uvw-skin-override-v1` 独立皮肤 JSON，校对 `targetTopology` 后按 `MaterialSemanticRole::HeadSkin` / `BodySkin` 挂载到 `AvatarInstance::appearanceState()`，实现身体与皮肤作为独立商品解耦。
- 在 [AvatarSaveData.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AvatarSaveData.hpp) / [AvatarSaveData.cpp](file:///K:/UVW/source/avatar_runtime/src/AvatarSaveData.cpp) 增补 `activeSkinId` 持久化字段。
- Debug / Release 双版本 `ctest` `4/4` 全部通过。
- 新增 `exportSkinPackageFromInstance()`、`serializeSkinPackageJson()`、`saveSkinPackageToFile()` 与 `loadSkinPackageFromFile()`：支持将 `AvatarInstance` 上导入的 `HeadSkin` / `BodySkin` 贴图导出并保存为独立 `uvw-skin-override-v1` Skin 商品文件，往返加载测试通过。


---

## Milestone 1E-A：真实 `.obj` 与 `.glb` / `.vrm` 导入转换器（`uvw_avatar_import`）（已完成）
- 新增 [ObjImporter.hpp](file:///K:/UVW/source/avatar_import/include/uvw/import/ObjImporter.hpp) / [ObjImporter.cpp](file:///K:/UVW/source/avatar_import/src/ObjImporter.cpp)：真实解析 Wavefront OBJ（`v`/`vt`/`vn`/`f`、负索引、多边形三角化、`usemtl` 材质分组），输出静态 `ImportedExternal` `AvatarAsset`。
- 新增 [GlbVrmImporter.hpp](file:///K:/UVW/source/avatar_import/include/uvw/import/GlbVrmImporter.hpp) / [GlbVrmImporter.cpp](file:///K:/UVW/source/avatar_import/src/GlbVrmImporter.cpp)：纯 C++20 零外部依赖解析 GLB v2 容器（`JSON` + `BIN` chunk）、PBR 材质、网格几何、拓扑排序骨骼、`JOINTS_0`/`WEIGHTS_0` 蒙皮权重与 Canonical 骨骼名匹配，自动区分 `vrm` 与 `gltf`。
- Debug / Release 双版本 `ctest` `4/4` 全部通过。


---

## 架构路线修订（2026-12-04）：2030 Desktop-First / XR-Ready 上位规范
- 已正式确立 [2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md) 作为后续所有研发的上位架构约束：
  - 2026–2028 年以 **Windows PC 桌面体验（SDL3 + Vulkan 1.3 + 第三/第一人称 + 社交生活）** 为第一优先级，OpenXR 作为可选扩展，确保无 VR 头显的普通 PC 用户可完整运行平台。
  - 后续 Phase 2/3 将严格按照“统一 Viewer + Platform Runtime、Renderer/Camera/Input/Interaction 解耦、主世界与游戏实例隔离”推进。


---

## Milestone 2A-2：集成 `AvatarRenderBridge`（`feature/avatar-render-bridge-core`）（已完成）
- 修复 `source/avatar_render_bridge/tests/AvatarRenderBridgeTests.cpp:178` 多余 `} // namespace` 编译错误。
- Debug（`0.59 sec`）与 Release（`0.09 sec`）全量 `ctest` `5/5` 全部通过（含 `uvw_avatar_render_bridge_tests`）。
- 完成 Overte `IAvatarRenderBackend` 接口映射设计（详见 [OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md](file:///K:/UVW/docs/OVERTE_AVATAR_RENDER_BACKEND_DESIGN.md)）。


---

## Milestone 2A-3：Overte Renderer API 核验与后端实现准备（源码核验完成，真实后端未开始）

- **源码基线**：Overte 官方仓库 `overte-org/overte` commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`。
- **核验报告**：[OVERTE_RENDERER_API_VERIFICATION.md](OVERTE_RENDERER_API_VERIFICATION.md)。
- **重要发现**：
  - 当前 UVW 分支没有 `reference/overte/` 目录，也没有 `.gitmodules`；此前文档将该路径称为本地源码实测依据的说法已纠正。
  - `graphics::Mesh` 依赖 GPU BufferView / Vertex Format / Vertex Stream，不能直接从 UVW CPU vectors 创建。
  - `ModelMeshPartPayload` 依赖已加载的 Overte `ModelPointer` 和内部 Geometry/HFMModel/MeshState，不能直接由 AvatarAsset 构造。
  - Overte per-mesh cluster palette 与 UVW 全局 deform-skeleton 矩阵顺序不同，必须实现显式 remap。
  - Overte blendshape 上传需要 GPU BlendshapeOffset buffers，不是简单传入 Morph 权重数组。
- **当前结论**：源码 API 核验完成；尚未把 Overte 源码接入 UVW 构建，尚未实现或编译真实后端，尚未在真实场景显示 Avatar。
- **下一步**：固定 Overte 源码版本并接入可复现构建环境；审计 HFMModel/HFMMesh/Geometry/Model 内存初始化链；再实现 UVW AvatarAsset → Overte HFM/Geometry 转换及静态三角形场景验证。
- **验收门槛**：必须分别提供 Overte 宿主编译证据、真实 Scene 注册/销毁证据、场景画面证据；后续再单独验收骨骼蒙皮和 Morph。


### Milestone 2A-3 补充发现：HFM 内存注入入口

- Overte 的 `HFMModel/HFMMesh` 结构具备 mesh、cluster、blendshape、material、joint 等数据字段，可作为 UVW 转换目标。
- 但现有 `GeometryResource::setGeometryDefinition` 是 protected，`ModelCache` 为 friend；Model 的 GeometryResourceWatcher 管理其资源生命周期。当前没有核验到公开的内存 HFMModel → Model Geometry 注入 API。
- 因此下一个代码里程碑必须先在 Overte 宿主侧建立受控的 in-memory Geometry 初始化入口，或扩展正式 ModelLoader/Serializer 路径。此问题未解决前，不编写假设 Model 可直接接收 HFMModel 的后端实现。

---

## Milestone 2A-4：Overte In-Memory Avatar Integration（进行中）

### Spike 1：受控内存 Geometry 入口（远程补丁已准备，宿主验证待完成）
- **Overte 固定基线**：`overte-org/overte` commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`。
- **版本化 host overlay**：`integrations/overte/patches/0001-inmemory-geometry-entrypoint.patch`；应用脚本：`integrations/overte/scripts/apply-inmemory-geometry-patch.ps1`。
- **新增宿主接口**：`ModelCache::createGeometryFromProcessedHFMModel`（通过 `ModelCache` 的 friend 权限复用 `GeometryResource::setGeometryDefinition`，并返回独立 Geometry 所有权）与 `Model::setGeometryFromMemory`（在 Model 所属线程、Scene 注册前安装 Geometry，断开 URL watcher 并复制资源状态）。
- **当前状态**：补丁已提交到 UVW GitHub；尚未在本地 Overte 工作树应用、编译或运行。它只解决 Geometry/Model 内存注入入口，不包含 UVW-to-HFM 转换器，不代表 Avatar 已显示。
- **下一步**：本地宿主验证按用户决定暂缓；远程代码已继续完成 AvatarAsset-to-HFM、Model/Scene 生命周期与 skeleton/LBS cluster remap。后续集中验证时再应用补丁、编译 `uvw_overte_avatar_adapter` / `model-networking` / `render-utils`，并验证真实 Scene 显示与资源释放。

### Spike 1 验收状态
- [ ] Overte 补丁可在指定 commit 上 `git apply --check` 并成功应用。
- [ ] 受影响 Overte 目标编译通过。
- [ ] 空 HFM、无 Mesh、无 Joint、跨线程调用均被安全拒绝。
- [ ] 有效已处理 HFM 可创建 Geometry，并在 Model 销毁后正确释放。
- [ ] Model 可加入并移出真实 Scene，未出现崩溃或资源泄漏。
- [ ] 提供真实运行日志；只有完成后才进入 AvatarAsset-to-HFM 转换。


---

## Milestone 2A-4 增量记录（2026-12-04）：AvatarAsset → Overte HFM 静态转换器

- **远程新增代码**：
  - `integrations/overte/include/uvw/overte/AvatarAssetToHFM.hpp`
  - `integrations/overte/src/AvatarAssetToHFM.cpp`
  - `integrations/overte/patches/0002-static-avatar-hfm-adapter-target.patch`
- **实现范围**：从 UVW AvatarAsset 检查顶点/索引/属性及 Submesh 完整覆盖，建立 HFM Mesh parts、PBR 标量材质；映射 deformSkeleton、BindPose、每 Mesh joint-to-cluster remap 与四权重 LBS，调用 Overte `baker::Baker` 输出已处理 HFMModel / MaterialMapping。
- **宿主接线**：Overte CMake 可选目标 `uvw::overte_avatar_adapter`；通过 `-DUVW_SOURCE_ROOT=<UVW仓库路径>` 启用。该目标包含 AvatarAsset 转换器和 Model/Scene 生命周期封装，并链接 `model-baker`、`model-networking`、`render-utils`。应用脚本按顺序预检并应用两个 host patch。
- **明确未完成**：运行时 Pose 更新、Morph GPU buffers、纹理上传、服装/Appearance 与真实场景显示。
- **验证状态**：远程源码与文档已提交；按当前开发决定，暂不进行本地 Overte 应用、编译或运行验证。不得将代码提交描述为已显示 Avatar。
- **下一步**：补齐宿主自动化测试，接入运行时 Pose 更新，再实现 Morph / 贴图；等闭环达到阶段验收条件后再集中本地验证。


### Milestone 2A-4 增量记录（续）：静态 Avatar Model / Scene 生命周期封装

- **新增**：`integrations/overte/include/uvw/overte/AvatarModelInstance.hpp` 与 `integrations/overte/src/AvatarModelInstance.cpp`。
- **闭环代码路径**：`AvatarAsset` → HFM joints / per-mesh LBS clusters / materials / Mesh parts → Overte Baker → ModelCache 内存 Geometry 工厂 → 新 Model 内存安装 → Scene add/remove 与事务提交。新 Model 当前以 bind pose 初始化。
- **线程约束**：创建过程要求在 ModelCache 所属线程；Model 的 add/remove 要求在 Model 所属线程；跨线程调用明确失败，不隐式切换线程。
- **资源约束**：实例析构不隐式修改 Scene；调用方必须先显式 removeFromScene，再释放实例。
- **CMake**：`uvw::overte_avatar_adapter` 目标现在包含转换器与 Model/Scene 封装两个源文件，并显式链接 Overte `model-baker`、`model-networking`、`render-utils`。
- **状态**：远程代码已提交；仍未在本地 Overte 构建、未加入真实 Scene 运行、未取得 Avatar 截图。下一步是宿主自动化测试，再开发 per-mesh cluster LBS 蒙皮。


### Milestone 2A-4 增量记录（续）：真实 deformSkeleton 与 LBS cluster remap

- **Skeleton 映射**：从 UVW `deformSkeleton` 生成 Overte HFMJoint 层级、local TRS、bind model matrices、jointIndices 与 bind extents；缺失/过期 BindPose 时，在不修改源 AvatarAsset 的前提下由 SkeletonDefinition 重建局部副本。
- **Skinning 映射**：按 Mesh 收集实际使用的非 root joints，生成局部 cluster 列表；每顶点 CSR influences 聚合重复 JointIndex，排序并保留最强 4 个，归一化后量化为 Overte 的 4×uint16 cluster index/weight。
- **Mesh 展开一致性**：按 SubmeshRange 展开共享顶点时同步复制对应 skinning 数据；无 SkinningData 的 Mesh 在有 skeleton 的模型中绑定到 root joint。
- **静态兼容**：没有 deformSkeleton / SkinningData 的外部静态 Mesh 仍使用 synthetic root + identity cluster，且 `hasSkeletonJoints=false`，匹配 Overte OBJ 静态路径。
- **尚未完成**：运行时 Pose 更新、Morph GPU buffers、纹理资源上传、服装/Appearance。当前新 Model 初始显示仍是 bind pose。
- **验证状态**：仅远程源码与文档提交；按用户决定，暂不执行本地 Overte 应用、编译或 Scene 运行。下一步先补宿主自动化测试与 runtime pose bridge，之后再集中验证。


---

## Milestone 1D-3G：Canonical Animation Graph 与 AvatarInstance 统一姿态入口（P1 进行中）

- **唯一生产动画数据**：沿用 `uvw::runtime::avatar::AnimationClip` / `BoneTrack`，以稳定 Canonical `BoneID` 标识骨骼；不再让生产动画图使用独立的 JointIndex/Vec3/Quat/Transform/Pose 数据模型。
- **图求值**：新增 `AnimationGraph`（Clip / Blend / Output），通过目标 AvatarAsset 的 `CanonicalRigBinding` 将 BoneID 映射到实际 JointIndex；混合使用 `uvw::avatar::Transform::blend`。
- **播放入口**：新增 `AnimationGraphPlayer`，直接驱动 `AvatarInstance`；所有图节点从 BindPose 采样，避免上一帧/上一动作的未动画化通道残留。
- **统一姿态写入**：新增 `RuntimePoseState::applyLocalPose`，作为单 Clip Player 与 Graph Player 共用的完整局部姿态写入、FK、Skin Matrices 与失败回滚边界。
- **数据校验**：新增 `validateAnimationClip`，拒绝非法 BoneID、重复骨骼轨道、非有限/乱序/越界关键帧和无效四元数。
- **测试**：新增 AvatarInstance 图播放、BoneID 映射、Blend 结果、BindPose 通道复位、非法图拒绝和 Clip 数据校验用例。
- **原独立模块状态**：`modules/avatar-animation` 降级为实验原型/算法测试，不作为生产 AvatarInstance 姿态所有者；后续改为 canonical runtime 的工具层或退役。
- **当前验证状态**：完整 Avatar Workspace CI 已在 Ubuntu 与 Windows Server 2025/MSVC 双平台通过（run `47366357665`，5/5 CTest targets；新增 GraphPlayer 时间推进、播放速度与非循环终点测试）。Windows 测试首次运行发现旧测试写死 `K:/UVW/temp`，已改用系统临时目录，随后双平台通过。未声称真实 MakeHuman/VRM 动作或 Overte Scene 已验证。
- **Overte 接口现状**：`integrations/overte/AvatarModelInstance::applyPose(RuntimePoseState&)` 已有源代码入口，通过 `Model::setJointState` 提交本地旋转/平移；不支持运行时 Scale 变化。该可选宿主目标尚未编译/运行，不能视为已完成 Overte 动画显示。
- **下一出口**：用真实 MakeHuman 动画资产完成 BoneID 映射、动作播放、PoseBuffer/skin matrix 结果验证；随后在固定 Overte 宿主中编译适配器并验证 `AnimationGraphPlayer → AvatarInstance → AvatarModelInstance::applyPose → Scene` 的真实逐帧动作。
