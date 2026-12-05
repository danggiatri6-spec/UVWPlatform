# 2030 Desktop-First / XR-Ready 总体架构与技术路线修订规范

> **文档地位**：**UVW / OverteNext 上位架构约束（Supreme Architectural Constraint）**
> **生效日期**：2026-12-04
> **适用范围**：所有后续功能开发、模块设计、渲染器选型、客户端交互与服务端演进均须服从本规范；任何旧文档中“PCVR 优先”或“PC 与 PCVR 分裂客户端”的表述均以本规范为准。

---

## 一、核心定位调整：Desktop-First, XR-Ready

UVW 项目的产品与架构定位正式调整为 **Desktop-First, XR-Ready 的下一代虚拟世界平台**（而非传统 PCVR 引擎）：

- **2026–2028 年**：以 Windows PC 键鼠/手柄桌面体验为主，确保普通 PC 用户无需 VR 头显即可完整体验社交、世界漫游、捏脸换装与创作。
- **2028–2030 年**：逐步增加空间交互、OpenXR、手部追踪与混合现实能力。
- **2030 年以后**：普通显示器、超宽屏、多显示器、VR 头显及空间设备接入同一个虚拟世界内核。
- **核心判断**：头显只是交互与显示设备，不是平台基础架构。

---

## 二、冻结的四项上位架构原则

1. **PC 与 PCVR 共享一个 Viewer 和 Platform Runtime**
   - 严禁为 PC 与 PCVR 开发两套不同的世界引擎或客户端内核。
   - 两者共享同一套世界数据、ECS、Avatar Runtime、物理与网络同步，仅在交互设备适配器、相机控制器与显示输出方式上切换。
2. **Renderer、Camera、Input、Interaction 全部解耦**
   - **Renderer（RHI）**：以 Vulkan 1.3 为 Windows/Linux 主后端，抽象可扩展 RHI（未来 macOS 可接 Metal）；PC 使用单视口渲染，XR 使用双目视口与 OpenXR 交换链。
   - **Camera**：第三人称默认、第一人称探索、自由/多屏空间视角与 XR 头部追踪作为独立相机策略插拔。
   - **Input**：PC 桌面输入统一采用 **SDL3**（键鼠/手柄/多窗口）；**OpenXR 1.1+** 作为**可选设备扩展**，普通 PC 未安装任何 VR Runtime 时必须完整可运行。
   - **Interaction（可组合交互系统）**：同一交互对象（如一把椅子）只定义一套逻辑交互语义与 Avatar 姿态/动画响应，由桌面按键（`E`）或 XR 手势/抓取适配器共同触发，全网同步一致状态。
3. **Universal Avatar System 成为跨终端统一的人物标准**
   - 建立四层 Avatar 架构：
     1. **Avatar Identity**：用户身份、外观配置、服装、独立皮肤（SL-style `SkinPackage`）、体型与配饰；
     2. **Universal Avatar Model**：统一 64 骨 Canonical 骨架、`MaterialSemanticRole`、两段式 `HeadSkin` / `BodySkin` UV、BlendShapes 与身体部件；
     3. **Avatar Runtime**：IK、动作混合、`AnimationPlayer`、`FacialAnimator`（眨眼/注视/口型/三层表情）、`ClothingFitEvaluator` 与双轨能力隔离；
     4. **Avatar Presentation**：PC 第三人称、第一人称、PCVR、移动端共享同一底层数据呈现。
   - 原生人体以 MakeHuman / MPFB 资源为离线基础来源（运行时**零** MakeHuman/Blender 依赖）；外部模型（VRM、glTF/GLB、OBJ、Legacy SL、Overte 等）进入后统一映射至内部 `AvatarAsset` 与 Canonical 骨架。
4. **全球服务、主世界、游戏实例分层独立**
   - **Global Services**：账号、社交、世界目录、资产索引、权限；
   - **Regional Services & Workers**：区域调度、会话、空间分区（动态迁移，不改变用户全球身份与会话连续性）；
   - **主世界 vs 游戏实例隔离**：主世界负责社交、生活、持久地产与身份；用户创建的游戏（Luau + Wasmtime 沙箱）拥有独立物理规则与故障边界，不得破坏主世界持久化数据；
   - **多通道网络分离**：Avatar 高频同步（45 Hz）、世界实体增量同步（Overte Octree / AOI）与空间语音流（Opus）使用独立通道。

---

## 三、PC 非头显体验规范（Desktop-First）

PC 端不是 VR 的降级版，必须拥有独立设计的四大体验模式与桌面布局：
1. **第三人称沉浸模式（默认）**：键鼠与手柄自由观察 Avatar、环境与社交。
2. **第一人称探索模式**：用于探索、驾驶、射击、室内精细交互。
3. **社交与生活模式**：好友、聊天、动作、表情、家具、服装、舞蹈与语音。
4. **多屏空间模式**：支持超宽屏、多显示器与自由窗口。
- **桌面 UI 布局约束**：左侧好友/通讯/导航，中央 3D 世界，右侧按需面板，底部动作/表情/快捷栏；**Creator Mode 通过工作区切换进入，库存（Inventory）不固定占屏**，仅在选中对应工作区时打开。

---

## 四、技术栈与 2026–2030 分阶段路线

| 技术域 | 冻结选型 | 职责定位 |
| :--- | :--- | :--- |
| 核心语言 | **C++20** | 高性能跨端平台运行时 |
| 图形接口 | **Vulkan 1.3 + RHI 抽象** | PC 主渲染与未来 XR/Metal 扩展 |
| 桌面窗口/输入 | **SDL3** | 窗口、键鼠、手柄、多屏管理 |
| XR 扩展 | **OpenXR（可选扩展）** | 头显、控制器、手眼追踪 |
| 模型交换 | **glTF 2.0 / GLB**（+ `.uvwa` 原生包） | 资产交换标准（非全量世界格式） |
| 物理引擎 | **Jolt Physics** | 碰撞、刚体、角色控制器 |
| 空间索引 | **Overte Octree** | 空间查询与 AOI |
| 脚本沙箱 | **Luau + Wasmtime** | 游戏实例与安全逻辑执行 |

### 四阶段演进目标
1. **阶段一（2026–2027）：PC 虚拟世界基础版** — Windows 10/11 优先、PC Player Mode、原生 Avatar + 捏脸 + 服装/皮肤/动作/表情、第一/三人称控制、基础社交与语音漫游（无需头显即可完整使用）。
2. **阶段二（2027–2028）：虚拟世界生态** — Creator Mode、家具/服装/建筑资产体系、Luau/Wasmtime 沙箱游戏、经济交易（独立 Skin/服装商品）、**世界持久性（Persistent World）** 与受权限/配额约束的 **AI 原生 NPC**。
3. **阶段三（2028–2029）：XR 扩展** — OpenXR 接入、双目渲染、手/头/眼/面追踪、PC 与 VR 同世界互动、多屏与空间显示适配。
4. **阶段四（2029–2030）：全球化平台** — 全球区域服务、动态空间分区与跨区无缝迁移、全球 CAS/CDN、多端同步与 AI 驱动动态世界。

---

## 五、对旧决策的四项明确修正

| 原有倾向 | 本规范正式修正 |
| :--- | :--- |
| PCVR 与 PC 端区分为不同客户端形态 | **统一 Viewer + 统一 Platform Runtime**，多交互与呈现配置 |
| OpenXR 作为 PCVR 的主要基础依赖 | **OpenXR 作为可选设备适配器**，无 VR Runtime 亦可完整运行 |
| 初期即部署完整分布式微服务集群 | **模块化单体/逻辑服务起步**，成熟后再按需物理拆分为微服务 |
| 先全面替换旧渲染器再做业务 | **先通过最小 RHI 原型验证新渲染器**，再逐模块平滑迁移 |
