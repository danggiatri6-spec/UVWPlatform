# Overte 模块依赖关系分析 (`MODULE_DEPENDENCIES.md`)

**数据来源**：直接提取自 `K:\UVW\reference\overte\libraries\*\CMakeLists.txt` 中的 `link_hifi_libraries` 与 `target_link_libraries` 声明（Commit `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`）。

---

## 1. 实测内部库依赖矩阵

| 目标库 | 直接链接的内部库 (`link_hifi_libraries`) | 关键架构问题 |
| :--- | :--- | :--- |
| `animation` | `shared`, `graphics`, `model-serializers`, `script-engine` | 动画库反向依赖渲染数据模型与 V8 脚本引擎，无法独立测试与复用。 |
| `avatars` | `shared`, `networking`, `script-engine` | Avatar 数据模型与网络层、脚本层强绑定。 |
| `avatars-renderer` | `shared`, `shaders`, `gpu`, `graphics`, `animation`, `material-networking`, `model-networking`, `render`, `render-utils`, `image`, `entities-renderer`, `physics`, `recording` | 13 个直接内部依赖，横跨渲染、物理、网络、录制与实体渲染。 |
| `entities` | `audio`, `shared`, `shaders`, `networking`, `octree`, `avatars`, `graphics`, `model-networking`, `script-engine` | 世界实体树直接耦合音频、Avatar 与脚本，形成典型“上帝模块”。 |
| `entities-renderer` | `shared`, `workload`, `gpu`, `shaders`, `procedural`, `graphics`, `material-networking`, `model-networking`, `script-engine`, `render`, `render-utils`, `image`, `qml`, `ui`, `pointers`, `entities` | 16 个内部依赖，连 QML UI 和指针输入都卷入实体渲染。 |
| `physics` | `shared`, `workload`, `entities`, `shaders` | 物理引擎直接依赖 `entities` 与 `shaders`（调试绘制）。 |
| `render` | `shared`, `task`, `ktx`, `gpu`, `shaders`, `graphics`, `octree` | 渲染管线直接绑定 `octree` 空间结构。 |
| `gpu-vk` | `shared`, `shaders`, `vk`, `gl`, `gpu`, `render-utils` | Vulkan 后端反向依赖 `gl` 与上层 `render-utils`，破坏抽象分层。 |
| `script-engine` | `networking` | 脚本引擎绑定网络，且被 `animation`/`avatars`/`audio`/`entities` 反向依赖。 |

---

## 2. Overte 现存耦合拓扑图（Mermaid）

```mermaid
flowchart TD
    UI[qml / ui] --> ER[entities-renderer]
    ER --> ENT[entities]
    ER --> REND[render / render-utils]
    AR[avatars-renderer] --> ER
    AR --> PHY[physics]
    AR --> ANIM[animation]
    ENT --> AUD[audio]
    ENT --> AVA[avatars]
    ENT --> OCT[octree]
    ENT --> SCR[script-engine]
    ANIM --> SCR
    AVA --> SCR
    AUD --> SCR
    PHY --> ENT
    GVK[gpu-vk] --> GL[gl]
    GVK --> REND
```

---

## 3. UVW 解耦目标架构原则

1. **核心数学与运行时零外部框架依赖**：`uvw_core`、`uvw_avatar`、`uvw_animation`、`uvw_ik`、`uvw_physics` 禁止引入 Qt、UI、脚本引擎或网络协议栈。
2. **单向依赖有向无环图（DAG）**：
   - `uvw_math / uvw_ecs`（基础层）
   - `uvw_avatar_schema / uvw_animation / uvw_ik / uvw_physics`（领域纯运行时）
   - `uvw_rhi`（Vulkan/D3D12/Metal）→ `uvw_renderer` → `uvw_xr`
   - `uvw_sandbox`（Wasm/Luau 沙箱）通过只读/受限命令队列与 ECS 交互，**任何底层模块不得反向依赖脚本引擎**。
3. **Viewer 与 Game Studio 共享同一运行时**：两者均链接相同的 `uvw_runtime` 核心库，仅上层编辑器壳层（Studio UI / 资产打包工具）不同。
