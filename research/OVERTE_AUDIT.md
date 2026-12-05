# Overte 源码技术审计报告 (`OVERTE_AUDIT.md`)

**审计对象**：`overte-org/overte`  
**本地参考路径**：`K:\UVW\reference\overte`  
**审计分支与 Commit**：`master` @ `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`（提交时间：`2026-11-29 11:40:46 +0100`）  
**主许可证**：Apache License 2.0（`LICENSE`）

---

## 1. 审计结论总览

Overte 继承自 High Fidelity (2013–2019) 与 Vircadia (2019–2021)，是一套完整的 C++17/CMake 开源虚拟世界平台。其**核心算法资产**（CCD IK、状态机混合树、音频 HRTF 混音、Octree 空间索引思路）具有很高参考价值，但**工程耦合度极高**：
1. **Qt 5.15 重度侵入核心运行时**：`conanfile.py` 锁定 `qt/5.15.2` / `qt/5.15.18`（已停止标准支持），不仅 UI 使用 QML/QtWebEngine，连 `AnimNode`（`QString`/`QJsonObject`）、`PhysicsEngine`（`QUuid`）、`GLTFSerializer`（继承 `QObject` 并使用 `QNetworkReply`）、`Octree`（`QObject`/`QHash`）和 `DomainServer`（继承 `QCoreApplication`）均强依赖 Qt。
2. **脚本引擎侵入底层数据模块**：`libraries/animation`、`libraries/avatars`、`libraries/audio`、`libraries/entities` 均在 `CMakeLists.txt` 中直接链接 `script-engine`（基于 `libnode/22.23.4` V8），导致核心运行时无法脱离 V8 独立编译或被 Game Studio 轻量化复用。
3. **Vulkan 与 OpenXR 尚未生产就绪**：`CMakeLists.txt` 第 153 行明确标注 `# TODO: remove dependencies on gl libraries for Vulkan builds.`；`VKBackend.h` 第 31 行仍 `#include <glad/glad.h>`；`OpenXrContext.h` 第 20 行明确 `#warning "OpenXR plugin doesn't support Vulkan yet and will always fail on startup"`。

因此，UVW **绝不能直接 Fork Overte 作为底座**，而应采用**“算法继承 + 接口重写 + 架构解耦 + 关键模块替换”**路线。

---

## 2. 核心模块逐项审计与决策表

| 模块 | Overte 源码位置 | 真实源码观察 | 决策类别 | UVW 演进策略 |
| :--- | :--- | :--- | :--- | :--- |
| **Avatar Rig** | `libraries/avatars/src/AvatarData.*`<br>`libraries/avatars-renderer/src/avatars-renderer/SkeletonModel.*` | 支持关节映射与 FST/glTF 加载，但与 `script-engine`、`networking`、`QObject` 强绑定。 | **2. 保留算法并重写接口** | 剥离 Qt/V8，建立纯 C++ Universal Avatar Schema（支持 VRM/glTF/Bento 映射）。 |
| **Animation Graph** | `libraries/animation/src/AnimNode.*`<br>`AnimStateMachine.*`, `AnimBlendLinear.*`, `AnimOverlay.*` | 完整的混合树（`evaluate`/`overlay`、状态机、随机切换、层叠加），但节点 ID 与变量表使用 `QString` / `QJsonObject`，且链接 `script-engine`。 | **2. 保留算法并重写接口** | 提取纯 C++ 混合树与状态机求值器，改用 `std::string_view`/哈希 ID 与数据驱动 JSON/二进制 Schema。 |
| **IK (逆运动学)** | `libraries/animation/src/AnimInverseKinematics.*`<br>`AnimTwoBoneIK.*`, `AnimSplineIK.*`, `AnimPoleVectorConstraint.*` | 基于 CCD 迭代求解器，支持 5 种 `SolutionSource`（如 `RelaxToUnderPoses`、`LimitCenterPoses`）、极向量约束与旋转限制历史，算法成熟。 | **1. 直接继承算法 / 2. 重写接口** | 保留 CCD + TwoBoneIK + 约束体系，剥离 Qt 依赖后封装为独立 `uvw_ik` 模块。 |
| **Facial Animation** | `libraries/avatars/src/HeadData.h`<br>`libraries/shared/src/BlendshapeConstants.*` | 定义了 `Blendshapes` 枚举、口型/眨眼/眼睑调节/眼跳（Saccade）程序化标志及 `READYPLAYERME_BLENDSHAPES_MAP`，但缺乏 VRM 表情组与统一面部语义。 | **3. 大幅重构** | 升级为 Universal Facial Runtime（统一 ARKit 52 + VRM Expression + 眼球注视/眨眼/口型融合）。 |
| **Avatar Mixer** | `assignment-client/src/avatars/AvatarMixer.*` | 基于 `ThreadedAssignment` 与 UDP `ReceivedMessage`，按距离/优先级裁剪广播，支持上游/下游复制。 | **2. 保留算法并重写接口** | 保留空间兴趣域（AOI）与增量压缩思想，重写为脱离 Qt 的现代服务器节点服务。 |
| **Audio Mixer** | `assignment-client/src/audio/AudioMixer.*`<br>`libraries/audio/` | 支持 Opus (`opus/1.5.2`)、WebRTC 音频处理 (`2.1`)、HRTF 空间化、Audio Zone 混响与多节点复制。 | **1. 直接继承算法 / 2. 重写接口** | 保留 HRTF 与空间混音核心算法，剥离 Qt 事件循环，接入现代平台语音认证。 |
| **EntityTree & Octree** | `libraries/entities/src/EntityTree.*`<br>`libraries/octree/src/Octree.*` | 继承自 `Octree` 与 `SpatialParentTree`，内嵌 `QObject` 信号槽与比特流编码，且 `entities` 反向链接 `audio`、`avatars`、`script-engine`。 | **3. 大幅重构** | 彻底解耦渲染/脚本/音频，采用 ECS（Entity-Component-System）+ 现代空间索引（BVH/Octree）重构世界状态树。 |
| **Physics** | `libraries/physics/src/PhysicsEngine.*`<br>`CharacterController.*` | 基于 Bullet 3.25 + V-HACD 4.1.0，但 `HALF_SIMULATION_EXTENT = 512.0f`（单精度 1km 限制），且依赖 `QUuid` 与 `entities`。 | **4. 完全替换（或 Jolt 替换 Bullet）** | 建议以 **Jolt Physics**（MIT，原生多线程、大世界双精度支持、高性能）替换 Bullet 3.25，保留角色控制器设计经验。 |
| **Renderer** | `libraries/gpu/`, `gpu-gl/`, `gpu-vk/`<br>`libraries/render/`, `render-utils/` | `gpu` 抽象层围绕旧 OpenGL 4.5 状态机设计，`gpu-vk` 仍包含 `glad/glad.h` 且依赖 `gl` 与 `render-utils`，维护包袱极重。 | **4. 完全替换** | 采用现代跨平台 RHI（如 **Vulkan + D3D12/Metal** 或 **wgpu / Diligent / 自研轻量 RHI**），彻底告别 GL 绑定。 |
| **OpenXR** | `plugins/openxr/src/OpenXrContext.*` | 仅支持 OpenGL（`#include "gpu/gl/GLBackend.h"`），明确报错不支持 Vulkan，Windows 仍用 WGL。 | **3. 大幅重构 / 4. 替换** | 基于标准 `openxr` 1.1.x SDK 重新对接新 RHI（Vulkan/D3D12），支持 PCVR 立体渲染与手势/眼动追踪。 |
| **Domain Server & Assignment Client** | `domain-server/src/DomainServer.*`<br>`assignment-client/src/` | 面向去中心化自建域名服务器设计（`MetaverseDomain`/`NonMetaverse`），依赖 `QCoreApplication` 与 `openssl/1.1.1q`。 | **4. 完全替换** | 不符合 UVW“中央平台 + 授权区域运营商 + 沙箱游戏实例”治理架构；需自研托管区域节点与控制面。 |
| **Script Engine** | `libraries/script-engine/src/v8/ScriptEngineV8.*` | 基于 `libnode/22.23.4` 封装旧 QtScript 风格 API，为解决 V8 内部字段对齐问题甚至在 Linux 强制 `-falign-functions=32`。 | **4. 完全替换** | 替换为轻量、强沙箱、可精确限制 CPU/内存/执行时间的运行时（如 **Wasmtime / WebAssembly** 或 **Luau** + 安全宿主绑定）。 |
| **Asset Pipeline** | `libraries/hfm/`, `model-baker/`, `baking/`, `model-serializers/`, `tools/oven/` | `GLTFSerializer` 继承 `QObject` 并用 `QNetworkReply` 下载外部资源；`draco/1.3.5`、`etc2comp`、`gli` 均已陈旧或归档。 | **3. 大幅重构 / 4. 替换** | 以纯 C++/Rust 工具链（`fastgltf`/`cgltf` + `meshoptimizer` + `Basis Universal`/KTX2）重建离线与流式资产管线。 |
