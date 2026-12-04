# UVW 全项目工程审计报告

- 审计日期：2026-12-04
- 仓库：danggiatri6-spec/uvw
- 审计范围：GitHub 默认分支 main、Avatar/Render Bridge 开发分支、Animation Runtime 分支、Terrain 分支与开放 PR；源码树、CMake、测试、CI、集成层、架构/路线文档；并对照项目负责人提供的《基于 Overte 内核重构的全球虚拟世界平台技术开发文档》。
- 审计原则：严格区分源码存在、自动化测试通过、真实引擎/资产验证、文档规划。没有执行的构建不记为通过；Mock 测试不等于真实渲染/真实资产验证。

## 0. 总结结论

**UVW 当前是一个以 Avatar 数据模型与运行时为中心的 C++20 原型仓库，还不是可运行的虚拟世界平台。**

已具备一定工程价值的底座：
- Canonical Skeleton / BindPose / FK / Skin Matrices；
- AvatarAsset 静态资产模型及内存校验；
- AvatarInstance、Morph、服装拟合、Facial Animator、AnimationPlayer、SkinPackage 元数据；
- 基础 OBJ / GLB 导入器；
- 通用 AvatarRenderBridge 接口；
- 一条面向 Overte HFM / Model / Scene 的实验性适配路径。

但目前尚未形成“真实 Avatar 文件导入 → 纹理/材质资源解析 → Runtime 姿态 → GPU 资源 → Overte/独立 Renderer 显示”的完整、经过真实资产验证的闭环。World、ECS、Physics、Audio、Network、Sandbox、Viewer、Game Studio、Platform Services 等平台级模块，在当前源码树中没有对应可运行实现。

**当前最重要的问题不是继续增加新模块，而是先修正构建/测试覆盖、分支集成和 Avatar 端到端验证。**

## 1. 审计基线与仓库治理

### 1.1 分支和 PR 状态

审计时观察到：
- 默认分支：main，提交 5cc63930d6bc39c557426bb8a386f08fb789bb0b。
- feature/avatar-render-bridge-core：提交 b78362130973737118a34011ccb05e89d3b542dc。
- feature/animation-runtime-core：提交 14bb70f75d6d1fa4b5c432eb8eaea67f0b38f7df。
- feature/terrain-height-layer-system：提交 09e927b2022ec260ddbe97d9448f89d7c41b796e。
- PR #1（Terrain）以 main 为目标分支；PR #2（Animation）和 PR #3（AvatarRenderBridge 文档同步）以 feature/avatar-render-bridge-core 为目标分支，均处于未合并状态。

风险：
1. 默认分支 main 并不包含 Avatar Render Bridge / Overte integration / Animation Runtime 分支上的全部工作。只查看 main 会低估当前开发状态；反过来，只查看 feature 分支也不能认为这些成果已经进入项目主线。
2. PR #2 不是直接面向 main 的集成 PR。后续必须先明确 Avatar 分支如何进入主线，再决定 Animation PR 的最终合并顺序。
3. 多个长期分支并存，但尚无明确的集成列车、里程碑标签和统一的主线验收门禁。

建议：
- 确立 main 为唯一可发布集成主线；
- 先审查并集成 Avatar/Render Bridge 基础分支，再集成 Animation；
- Terrain 等功能分支必须基于已确认的架构接口，避免独立发展成另一套世界数据模型；
- 每个 PR 都必须提供全仓构建、单测和必要的真实集成验证结果。

### 1.2 仓库入口与可移植性

已确认的问题：
- 根目录 README.md 目前只有标题 # uvw，没有项目状态、依赖安装、构建入口、测试命令或模块说明。
- 仓库根目录没有顶层 CMakeLists.txt；当前 Avatar 工作区入口在 source/CMakeLists.txt。
- source/CMakePresets.json 中硬编码了 K:/UVW/tools/llvm-mingw、K:/UVW/tools/vcpkg、J:/uvw_build 等本机路径。
- GitHub 仓库元数据没有声明 License；根目录树中也未发现 LICENSE / NOTICE 文件。

影响：
- 新开发者无法按仓库自身说明完成可移植构建；
- CI、其他 Windows PC、Linux 和未来 macOS 无法直接复用本机预设；
- Overte 派生/提取代码的许可证归属、NOTICE、第三方依赖 SPDX 清单缺少仓库级落点。

建议：
- 增加根级 README 和明确的工作区构建入口（可暂时转发到 source/，但必须写清楚）；
- 将工具链路径改为环境变量/用户级 CMake Preset，提交可移植的共享预设；
- 增加项目 LICENSE、NOTICE、THIRD_PARTY_NOTICES 和 SPDX 依赖清单；逐文件确认 Overte/HiFi 代码是否属于直接移植或独立重写，并保留对应版权与修改说明。

## 2. 构建系统与自动化验证

### 2.1 当前构建结构

source/CMakeLists.txt 当前组织：
- avatar_core
- avatar_asset
- avatar_runtime
- avatar_import
- avatar_inspector
- avatar_render_bridge

这些模块以 C++20 静态库为主，分层方向基本合理。但构建系统仍有明显边界问题：

1. source/avatar_import/CMakeLists.txt 的测试目标链接 uvw::avatar_runtime，但该模块在独立配置时只确保添加 avatar_asset，没有确保 avatar_runtime target 存在。它依赖顶层目录先添加 Runtime 的隐含顺序，单模块独立构建不可靠。
2. 多个子模块各自使用 project()、重复管理 Catch2 和 enable_testing()，短期可运行，但尚未形成统一的依赖选项、测试选项和安装/导出规范。
3. 新增的 modules/avatar-animation 是另一套独立 CMake 项目，没有接入 source/CMakeLists.txt，也没有与 uvw::avatar_core / uvw::avatar_runtime 建立正式依赖关系。

### 2.2 Animation Graph 的验证缺口（阻断项）

这是本次审计发现的明确问题，必须更正此前对 Animation Graph 的验证表述：

- modules/avatar-animation/src/animation_graph.cpp 和 animation_graph.hpp 已存在；
- 但 modules/avatar-animation/CMakeLists.txt 的库源文件列表目前只有 src/animation.cpp，没有加入 src/animation_graph.cpp；
- modules/avatar-animation/tests/animation_tests.cpp 目前只包含 animation.hpp，没有包含 animation_graph.hpp，也没有 Graph 测试用例；
- GitHub Actions 工作流只配置并构建 modules/avatar-animation 这个独立模块。

因此，之前观察到的 Windows / Ubuntu CI 通过，**只能证明现有 Animation 基础采样器及其当前测试通过，不能证明 AnimationGraph 源码已编译，更不能证明 Graph 的循环检测、混合求值和事务性输出测试通过。**

该问题属于 P0：在修复 CMake 源文件列表、加入 Graph 测试并重新跑双平台 CI 前，不得把 AnimationGraph 标记为“已构建验证”。

### 2.3 CI 覆盖不足

目前新增 CI 只构建 Animation 独立模块，没有验证：
- source/CMakeLists.txt 全量 Avatar 工作区；
- Avatar Core / Asset / Runtime / Import / Render Bridge 的组合构建；
- Overte adapter 与指定 Overte commit 的集成构建；
- Python Avatar Schema validator；
- 真实 GLB/VRM 样本导入回归。

建议至少建立三条独立 CI Job：
1. **Avatar Workspace**：全量配置、编译、CTest；
2. **Animation Runtime**：编译 Graph 源码并执行 Graph 专项测试；
3. **Schema / Import Validation**：Python Schema tests、导入器边界/畸形文件测试。

Overte host build 需要单独的可选 CI 或固定环境验证，不能与纯 C++ workspace 的通过状态混为一谈。

## 3. Avatar 核心架构审计

### 3.1 已建立的合理边界

当前 avatar_core → avatar_asset → avatar_runtime → avatar_import 的总体方向合理：
- Core 负责骨架、变换、BindPose、FK；
- Asset 保存静态网格、材质、蒙皮、Morph 和资源引用；
- Runtime 保存 AvatarInstance 的实例状态；
- Import 负责外部格式解析与统一资产构建。

AvatarRenderBridge 也建立了 Runtime 与具体渲染器之间的接口隔离，避免把 Overte / Vulkan / SDL 直接塞进 Avatar Runtime。

### 3.2 核心缺口

1. **IK 未形成生产级实现**：当前核心链路尚缺完整 TwoBone / CCD IK 求解器与收敛测试。
2. **Retargeting 未完成**：Canonical Bone 映射不等于动画重定向；还缺源骨架姿态校准、比例差异处理、根运动/坐标系转换和真实动作集验证。
3. **Canonical Rig 与真实资产绑定未完成**：64 骨注册表和合成骨架测试不能证明真实 MakeHuman/VRM/SL 资产都能正确映射、穿戴和动画。
4. **Native Avatar 资源交付缺失**：当前没有完成的 .uvwa 磁盘目录/ZIP 读写器，也没有可直接加载的内置男女标准身体资产。
5. **Morph / Clothing Fit 仍是数据级验证**：小型合成网格单测不能证明真实人体上的滑轨形变、服装穿模、权重映射和 GPU 更新正确。
6. **Facial Animator 尚未接真实 Avatar/音频链路**：程序化眨眼、注视和口型权重的数值逻辑，不等于在真实头模上有正确视觉效果。
7. **SkinPackage 仍偏元数据层**：尚无完整 PNG/KTX2 解码、资源异步加载、GPU 纹理上传和 Head/Body 材质槽位绑定闭环。

### 3.3 Animation 双系统风险

仓库已有 source/avatar_runtime 中的 AnimationClip / AnimationPlayer，又新增 modules/avatar-animation 中独立的 AnimationClip / Pose / AnimationStateMachine / AnimationGraph。

两套系统目前使用不同的姿态数据表达：
- 现有 Avatar Runtime 以 Canonical Joint / GLM Transform / PoseBuffer 为基础；
- 新 Animation 模块使用自定义 Vec3 / Quat / Transform / std::vector<Pose>，JointIndex 仅为数组索引。

目前文档也明确写明 Animation 模块尚未直接集成 Avatar Runtime / Render Bridge。

风险：
- 两套 AnimationClip / Pose 数据模型逐渐分叉；
- 导入器、Runtime、Graph 各自维护不同的关节索引约定；
- 最终需要额外转换和复制姿态数据，造成维护成本与运行时开销；
- 可能出现两套动画 API 并行演进但 Viewer 只接入其中一套。

建议：
- 在扩展 Graph 前，先制定唯一的 Skeleton / Pose / Transform 数学契约；
- 明确 Graph 是 avatar_runtime 的内部实现，还是独立库通过适配器消费 Canonical Pose；
- 禁止再新增第二套长期公开的 AnimationClip / JointIndex 语义；
- 增加从真实 AvatarInstance 的 PoseBuffer 输入到 Graph 输出再回写 RuntimePoseState 的端到端测试。

## 4. Importer 与资产管线

### 4.1 当前能力边界

当前有 OBJ 与 GLB/VRM 基础解析代码，但现有审计文档已经指出：
- GLB importer 尚不支持 sparse accessor；
- 尚未完整提取 images / textures / samplers；
- 尚未解析 glTF animations；
- 尚未解析 Morph Targets；
- VRM humanoid.humanBones 显式映射不完整；
- 对外部骨骼名称的适配仍有限。

因此，“支持 GLB/VRM”只能描述为基础子集解析器，不能作为完整格式兼容承诺。

### 4.2 新发现的健壮性风险

GlbVrmImporter.cpp 内部使用自写 MiniJsonParser 和手动 accessor 读取逻辑。当前实现中可见：
- JSON 字符串转义没有完整处理 Unicode 转义序列；
- JSON 对象重复 key 通过 map.emplace 静默忽略；
- accessor 的 bufferView.byteLength、componentType/type 组合、stride 合法性等检查不足；
- offset、count、stride 参与的长度计算存在整数溢出/越界防护不足的风险；
- 文件读取会整体读入内存，尚未看到文件大小/资源配额限制。

这些问题对于处理来源不可信的用户模型文件尤其重要。建议改用成熟 glTF parser（例如项目技术选型中提到的 fastgltf/cgltf），并对 accessor 解析增加严格边界校验、文件大小限制、畸形文件回归和 fuzz testing。

### 4.3 必须补齐的真实资产验收

至少固定以下回归资产并记录许可证：
- 一套 MakeHuman/MPFB 原生女性模型；
- 一套 MakeHuman/MPFB 原生男性模型；
- 一套包含 sparse Morph Targets、内嵌纹理和 60+ joints 的 GLB；
- 一套 VRM 1.0；
- 一套 Legacy SL/Bento 代表性骨架或动画样本。

验收必须覆盖：导入、材质/纹理、骨骼映射、BindPose、Morph、动画、保存/重载和渲染结果。Mock 资产只作为单元测试，不得替代上述验收。

## 5. Overte Renderer 集成审计

当前存在两条尚未闭合的路径：

1. source/avatar_render_bridge：通用 IAvatarRenderBackend / AvatarRenderBridge 接口，测试使用 Recording/Mock Backend；
2. integrations/overte：将 AvatarAsset 转成 HFMModel，并通过 Overte ModelCache / Model / Scene 生命周期安装模型和更新关节姿态。

第二条路径有实质适配代码，但从当前目录与接口看，尚未证明它实现了第一条路径的 IAvatarRenderBackend。也就是说，通用 Bridge 和 Overte Adapter 目前更像两条并行集成路径，而不是一个统一后端实现。

此外：
- Adapter 文档明确承认尚未在真实 Overte Scene 中编译和运行；
- 材质当前主要映射标量 PBR 因子，纹理引用仍只是 ResourceId 元数据；
- Overte Model joint state 路径不支持运行时关节 scale 更新，代码选择拒绝 scale 变化；
- 仍缺真实 GPU Morph Buffer、HiddenFaceGroup 可见性剔除和纹理上传链路；
- 线程亲和性由调用方保证，尚无自动调度/跨线程队列。

建议：
- 选择一条唯一架构：让 Overte Adapter 实现 IAvatarRenderBackend，或明确废弃/重构通用 Bridge；
- 用固定 Overte commit 建立真实 host build；
- 验收一个真实人体模型从 AvatarAsset 到 Overte Scene 显示；
- 加入 attach / synchronize / detach、骨骼错配、重复更新、资源释放、纹理与 Morph 的 host-side 集成测试。

## 6. 平台级功能与上传开发文档的差距

对照平台总体设计文档，当前源码仍集中在 Avatar 子系统。以下领域尚未在仓库中形成对应可运行模块：

| 子系统 | 当前源码证据 | 审计结论 |
|---|---|---|
| Player Viewer / SDL3 窗口 / Camera / Input | 无对应 app target | 尚未实现 |
| Creator Mode / 场景编辑工作区 | 无对应 app/UI target | 尚未实现 |
| Game Studio | 无独立应用与项目管理器 | 尚未实现 |
| World Runtime / ECS / Octree / AOI | 无对应核心模块 | 尚未实现 |
| Physics / Jolt / Character Controller | 无对应模块 | 尚未实现 |
| Renderer / RHI / Vulkan | 无独立 RHI 或真实 Vulkan 渲染模块 | 尚未实现 |
| Spatial Audio / HRTF / Opus | 无音频运行时模块 | 尚未实现 |
| Networking / QUIC / Replication | 无网络运行时模块 | 尚未实现 |
| Luau / Wasmtime Sandbox | 无脚本沙箱模块 | 尚未实现 |
| Identity / UAS / World Directory / Regional Services | 无服务端源码 | 尚未实现 |
| OpenXR / Android client | 无客户端 target | 尚未实现 |

因此，当前不宜把仓库状态描述为“全球虚拟世界平台原型已贯通”。更准确的描述是：**Avatar 基础设施与 Overte 适配探索阶段**。

## 7. 架构与文档一致性

发现需要统一的设计口径：

1. **RHI 决策**：部分技术栈文档把 Vulkan 1.3 写成主后端，但 ADR-003 和 RHI 评估仍明确要求最小原型验证后再锁定。建议统一写成“Vulkan 为首选候选方向，RHI 最终决策待原型测量”，在真实对比完成前不要宣称已冻结。
2. **Avatar 导入战略**：ADR-010 表述为暂停多格式导入、优先唯一 Native Avatar；后续又增加 GLB/VRM importer 和 Imported Avatar 双轨策略。需要明确“外部格式只用于离线转换”还是“运行时长期支持 Imported Avatar”，避免两种战略并存。
3. **骨骼数量与版本**：部分旧文档仍记录 56 骨，更新材料记录 64 骨。需要以 canonical_bones.json 的实际版本为唯一依据，更新所有旧报告和验收表。
4. **里程碑状态**：部分文档仍以早期主线提交为审计基线，或把旧状态（如无 Render Bridge）保留在当前分支文档中。所有审计报告应标注 commit SHA、branch 和审计日期，并在状态变化时更新。
5. **上传开发文档的技术目标**：文档中对 Wasmtime、Vulkan 1.3、全球服务、UPWG、Viewer/Studio 多端的目标属于路线规划，不是当前仓库已实现能力。必须在 roadmap 中将设计、PoC、实现、真实验收分栏记录。

## 8. 性能审计

当前没有足够证据声称 UVW 已比 Overte 或 SL 更省资源，也没有真实 FPS、CPU frame time、GPU frame time、RAM/VRAM 的可复现数据。

Animation Graph 代码还存在潜在的实时路径开销：
- 每次 evaluate 都重新验证整个 Graph；
- 每次 evaluate 都构造节点查找表、DFS 标记表、缓存表和递归函数对象；
- 每个 Clip sample 都重新执行 clip validation，并创建 joint 去重集合；
- 没有预编译图、不可变验证结果、帧间复用缓存或基准测试。

建议将导入/验证与逐帧求值分开：
- 载入时完成 Clip/Graph validation；
- 编译成紧凑的连续节点数组和拓扑顺序；
- 每帧只更新时间/参数并写入预分配 PoseBuffer；
- 建立 1/10/30/50 Avatar 梯度测试，记录 CPU P50/P95、GPU P95、RAM、VRAM 和加载峰值。

## 9. 严重度排序与整改计划

### P0 — 先修复，否则当前“通过”结论不完整

1. 修正 Animation Graph CMake：将 animation_graph.cpp 加入库目标。
2. 修正 Animation Graph 测试：增加 Clip → Blend → Output、非法引用、循环依赖、无效权重和失败事务测试。
3. 重新运行 Windows / Linux CI，并明确记录 Graph 实际被编译和测试。
4. 确立 Avatar/Render Bridge 分支进入 main 的合并顺序；PR #2 的目标分支关系必须明确。
5. 建立全量 source/ workspace CI，不能用单独 Animation 模块 CI 代替全项目验证。

### P1 — Avatar 端到端闭环

1. 决定 AnimationGraph 与现有 AnimationPlayer/PoseBuffer 的唯一接口。
2. 让 Overte Adapter 与通用 AvatarRenderBridge 合为一条路径。
3. 使用真实 GLB/VRM/MakeHuman 模型完成导入、材质、骨骼、Morph 和 Overte Scene 显示。
4. 完成纹理资源加载与 Head/Body skin override 的 GPU 绑定。
5. 增加 IK、Retargeting、真实服装拟合与保存/重载验证。
6. 替换或严格加固手写 JSON/Accessor 解析器。

### P2 — 工程治理与可移植性

1. 补根 README、构建入口、许可证、NOTICE 和第三方依赖清单。
2. 清理 CMake Presets 的本机绝对路径。
3. 统一 CMake 子模块依赖、测试开关与安装导出。
4. 统一 RHI、Avatar 导入战略、Canonical Rig 版本和里程碑文档。
5. 建立性能基准工程和真实资产回归库。

### P3 — 平台主干模块

只有 Avatar 端到端路径稳定后，再按依赖顺序推进：
1. SDL3 桌面窗口、Camera、Input 和最小 Viewer；
2. Renderer/RHI 最小场景渲染；
3. World ECS、Spatial Index、实体生命周期；
4. Physics Adapter 与 Character Controller；
5. Network Replication 与 Interest Management；
6. Spatial Audio；
7. Luau Sandbox；
8. World Server / Identity / Asset Service；
9. Creator Mode / Game Studio；
10. OpenXR 与 Mobile Social。

## 10. 最终审计评级

| 维度 | 评级 | 说明 |
|---|---|---|
| Avatar 数据模型 | 有基础 | 结构分层方向正确，但缺真实资产闭环 |
| Avatar Runtime | 部分完成 | 有实例/Morph/Facial/AnimationPlayer，IK/Retargeting 与真实角色验证不足 |
| Importer | 原型级 | 支持有限子集，复杂 glTF/VRM 尚不能可靠覆盖 |
| Render Bridge | 接口级/适配实验级 | 有通用接口与 Overte 适配代码，尚无真实 Overte GPU 场景验收 |
| Animation Graph | 未完成验证 | 源码未加入 CMake，测试未覆盖 |
| 构建与 CI | 局部通过 | Animation 基础目标 CI 通过，不代表全仓或 Graph 通过 |
| 性能 | 未验证 | 没有可复现真实渲染基准 |
| 平台 Viewer/World/Network/Audio/Physics/Sandbox | 尚未实现 | 目前主要是设计文档 |
| 仓库治理与可移植性 | 需整改 | README、根构建入口、License/NOTICE、本机路径和分支策略有缺口 |

**最终结论：建议暂缓继续横向扩张新功能。先完成 P0，然后以一个真实 Native Avatar 在 Overte 中正确显示、换肤、播放动作作为第一条端到端验收线。该闭环完成后，再扩展世界运行时和桌面 Viewer，能最大程度降低返工风险。**
