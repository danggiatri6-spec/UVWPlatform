# Universal Virtual World (UVW) 项目总览 (`PROJECT_OVERVIEW.md`)

**项目代号**：Universal Virtual World (UVW)  
**工作区根目录**：`K:\UVW`  
**项目定位**：Desktop-First, XR-Ready 的现代化持续虚拟世界平台与 UGC 游戏生态（上位规范见 [2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md)）

---

## 1. 愿景与产品融合定位

UVW 从零构建自主的平台架构、数据标准与运行时，不依赖 Unity/Unreal 等商业授权引擎，也不直接 Fork OpenSim 或 Overte 的耦合代码库，而是吸收成熟开源技术与算法，融合四大产品的核心优势：

| 参考标杆 | UVW 吸收的核心能力 |
| :--- | :--- |
| **Second Life** | 持续存在的虚拟世界、高度自定义的 Avatar 与皮肤、深度社交与即时世界创作。 |
| **VRChat** | 自然细腻的 Avatar 表情、眼球注视、眨眼、口型同步、全身 IK 与沉浸式 PCVR 社交体验。 |
| **Roblox** | 用户创作游戏（UGC）生态、独立游戏目录、标准化的 Studio 创作工具链与沙箱化游戏实例。 |
| **GTA** | 高自由度的世界活动、载具/物理交互与强响应的动作体验。 |

---

## 2. 平台核心组成（三位一体）

1. **Virtual World Viewer（统一客户端）**
   - 单一客户端内无缝切换 **Player Mode**（探索、社交、语音、游戏）与 **Creator Mode**（实时世界/地形/水体/材质/灯光编辑与即时发布），**共享同一运行时，无需重启**。
2. **Universal Game Studio（独立桌面创作软件）**
   - 完整的专业游戏与世界创作 IDE（项目管理、场景/地形/材质/Avatar/动画/物理/UI/AI 编辑、可视化与代码脚本、多人联机测试、调试性能分析、打包发布）。
   - **强制共享 Viewer 同一套核心运行时与数据标准**，杜绝“编辑器与客户端行为不一致”。
3. **Platform Services（平台级服务端体系）**
   - 采用**“中央平台 + 授权区域运营商 + 独立授权服务器节点”**治理模式（禁止普通用户私自搭建不受控土地节点）。
   - 提供全球账号身份、Avatar/资产标准、世界与游戏目录、社交语音、区域运营、沙箱游戏调度及合规审计服务。

---

## 3. 目标平台策略

- **一期优先（2026–2028）**：Windows 10/11 (x86_64) PC 桌面端（SDL3 + Vulkan 1.3，第三人称默认 + 第一人称探索 + 多屏空间模式），普通 PC 无需任何 VR 头显即可完整运行；OpenXR（XR Mode）作为可选设备扩展逐步接入，与 PC 共享同一 Viewer 和 `Platform Runtime`。
- **二期扩展**：macOS (Apple Silicon / Metal) 与 Linux (x86_64 / Vulkan)。
- **移动端定位**：不强行移植重度 3D 世界渲染，聚焦**社交伴侣端**（好友、聊天、语音、通知、Avatar 3D 轻量展示、世界与游戏发现）。

---

## 4. 阶段一（当前）工作边界

本阶段仅完成**项目规划、架构设计、技术选型与 Overte 源码审计**，不进入大规模产品编码，待架构与技术选型由项目负责人审批后，进入阶段二（独立 Avatar Runtime 最小可运行原型验证）。
