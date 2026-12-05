# 系统总体架构与共享数据标准 (`SYSTEM_ARCHITECTURE.md`)

---

## 1. 总体系统架构图

```mermaid
flowchart TB
    subgraph Clients["客户端层 (共享 uvw_runtime)"]
        V["Virtual World Viewer\n(Player Mode / Creator Mode 热切换)"]
        S["Universal Game Studio\n(Web/Tauri UI + 原生 C++ 渲染视口)"]
        M["Mobile Companion\n(社交 / 语音 / Avatar 展示 / 目录)"]
    end

    subgraph Core["核心共享运行时 (uvw_runtime - 纯 C++20, 无 Qt/V8 耦合)"]
        ECS["uvw_ecs & 64-bit World"]
        AVA["uvw_avatar_core / asset / runtime / import (核心底座已实现)\n(双轨Origin/Morph求值/服装拟合/AnimationPlayer/FacialAnimator/SkinPackage/OBJ&GLB导入)"]
        ANI["uvw_animation & uvw_ik"]
        PHY["uvw_physics (Jolt)"]
        RHI["uvw_rhi (Vulkan 1.3 + RHI) + SDL3 + 可选 OpenXR"]
        AUD["uvw_audio (Opus / WebRTC / HRTF)"]
        SBX["uvw_sandbox (首期 Luau / 远期 Wasmtime)\n统一 Game API, 禁止直访 ECS 内存"]
    end

    subgraph Platform["Platform Services (中央控制面 + 授权节点)"]
        AUTH["身份与权限审计 (IAM / RBAC / Audit)"]
        CAT["世界目录 & 游戏目录"]
        ASSET["全球资产 CAS & CDN"]
        SOC["社交 & 语音信令服务"]
        REG["授权区域运营节点\n(主世界权威状态)"]
        GINST["沙箱游戏实例调度池\n(独立容器/进程, 状态快照与恢复)"]
    end

    V --> Core
    S --> Core
    V <-->|"QUIC / WebRTC"| REG
    V <-->|"隔离通道"| GINST
    V <-->|"HTTPS / gRPC"| Platform
    S -->|"打包发布 / 资产上传"| ASSET
    S -->|"目录发布 / 回滚"| CAT
    M <-->|"HTTPS / WebSocket"| SOC
    M <-->|"目录浏览"| CAT
    REG <-->|"心跳 / 合规校验"| AUTH
    GINST <-->|"受限只读世界查询"| REG
```

---

## 2. 核心设计约束：Viewer 与 Game Studio 共享运行时与数据标准

为彻底避免“Studio 里跑得通，Viewer 里报错/穿模/不同步”，双方必须遵守以下唯一真值源（Single Source of Truth）：

### 2.1 共享二进制运行时 (`uvw_runtime`)
- **同一套 ECS 组件布局**：Transform（`double[3]` 世界坐标 + `quat` + `float[3]` 缩放）、MeshRenderer、MaterialRef、PhysicsBody、AvatarComponent、AudioSource。
- **同一套资产加载器**：统一读取 `.uvwa`（Avatar 包）、`.uvww`（世界/场景包）、`.uvwg`（游戏包）与 KTX2/glTF2。
- **同一套渲染与物理步进**：Studio 视口即 Viewer 的嵌入式渲染视图；Studio 的“Play In Studio”直接启动本地权威游戏实例进程，与线上调度行为一致。

### 2.2 共享数据标准 Schema（版本化）
1. **Universal Scene Schema (`.uvws.json` / `.uvws.bin`)**：
   - 定义世界分段区块（Chunk）、实体 UUID、父子层级、组件序列化格式与扩展字段（支持前向兼容）。
2. **Universal Avatar Schema (`.uvwa.json` + `.glb`)**：
   - 规范化骨骼映射（Canonical Skeleton）、身高/比例校准参数、ARKit 52 + VRM 表情映射表、SpringBone 物理参数与 **USUV（Universal Skin UV Standard）** 头模/皮肤材质槽位。
3. **Universal Game Manifest (`uvw.game.json`)**：
   - 声明游戏入口点（Wasm/Luau 模块）、所需权限清单（如是否允许读取玩家公开 Avatar、最大内存/CPU 配额、网络白名单）、版本号与回滚锚点。

---

### 3. 主世界与用户游戏实例的隔离架构

- **主世界（Persistent World）**：由平台与**授权区域运营商**托管的权威区域节点维护，使用持久化数据库/快照存储地形、建筑与公共资产。**任何用户创作游戏均无权直接写入主世界状态**。
- **游戏实例（Game Instance）**：
  1. **进程/容器级沙箱**：每个游戏房间由平台调度器拉起独立实例，首期脚本运行在 **Luau 沙箱**中，未来服务端扩展与多语言插件运行在 **Wasmtime 沙箱**中。
  2. **统一 Game API 边界**：脚本严禁直接访问内部 ECS 原始内存或指针，仅能通过安全句柄与命令队列请求状态读写。
  3. **资源硬限制**：强制限制单帧 CPU 时间片（Watchdog / Fuel）、最大堆内存（如 256MB–1GB）、网络出站频率与资产加载配额。
  3. **跨界能力受控代理**：游戏只能通过平台提供的受限 RPC 使用玩家的 Avatar 外观、触发安全语音通道或读写**该游戏专属的持久化存档（KV/DB）**。
  4. **崩溃恢复与回滚**：实例崩溃时由调度器自动重启并从最近检查点恢复状态，不影响主世界与 Viewer 客户端稳定性；目录支持一键回滚至上一稳定版本。

---

## 4. Universal Avatar 与 USUV 标准方向

- **骨骼兼容层**：内部定义 Canonical Humanoid Rig（参考 VRM 1.0 + 扩展手指/面部/物理骨骼），提供导入适配器：
  - **VRM 0.x / 1.0**：一等公民原生映射。
  - **glTF 2.0**：自动骨骼名启发式匹配 + Studio 手动校准。
  - **Second Life / Bento**：通过独立映射表（Bento-to-Canonical Retargeter）兼容历史动画与模型，**绝不将 Bento 骨骼上限固化进核心 Schema**。
- **Facial Runtime**：统一抽象表情通道（ARKit 52 Blendshapes + VRM Moods），底层由运行时统一融合：语音口型（Lip Sync）+ 程序化眨眼/微表情 + 眼球注视（Gaze / Saccade）+ 外部面部捕捉输入。
- **USUV (Universal Skin UV Standard)**：定义标准化的头部拓扑与 UV 布局规范（划分额头、眉眼、鼻翼、双颊、唇周、下颌与耳廓语义区域），使照片转皮肤管线能将任意人脸照片无接缝投影至标准 UV 空间，并跨兼容头模复用。


---

## 5. 双轨 Avatar 能力隔离边界 (Milestone 1D-3A)
- 运行时能力由 `AvatarRuntimeCapabilities::compute(const AvatarAsset&)` 根据 `AvatarOrigin`、验证结果与 `NativeAvatarManifest` 统一生成；UI 仅通过 `AvatarInstance` 能力查询接口决定是否展示人体/五官/肌肉滑轨与动画控制。
- 详见 [NATIVE_AND_IMPORTED_AVATAR_POLICY.md](file:///K:/UVW/docs/architecture/NATIVE_AND_IMPORTED_AVATAR_POLICY.md)。


---

## 6. 上位架构约束：2030 Desktop-First / XR-Ready
- 本平台采用 **Virtual World Runtime + Desktop Experience + XR Extension** 三层解耦架构；PC 与 PCVR 共享同一套世界内核、Avatar Runtime 与物理/网络运行时，不维护两套引擎。
- 详细约束、四阶段路线（2026–2030）与技术选型修正见：[2030_DESKTOP_FIRST_XR_READY_SPEC.md](file:///K:/UVW/docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md)。
