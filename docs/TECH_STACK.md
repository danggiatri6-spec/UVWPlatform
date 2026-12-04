# 技术选型与路线决策 (`TECH_STACK.md`)

**选型原则**：不依赖 Unity/Unreal 等商业授权引擎；所有第三方库必须为 Apache-2.0 / MIT / BSD / zlib 等商业友好开源许可；核心运行时彻底脱离 Qt 与 V8。

---

## 1. 客户端与核心运行时技术栈

| 领域 | 推荐选型 | 许可证 | 选型理由（对比 Overte 现状） |
| :--- | :--- | :--- | :--- |
| **核心语言** | **C++20**（核心引擎/RHI/物理/音频）+ **Rust**（可选用于安全网络/工具链） | — | 与 Jolt、OpenXR、Vulkan、Opus 等生态零胶水对接，性能可控。 |
| **构建与包管理** | **CMake 4.5.1 / Ninja 1.13.2 / vcpkg**（工具置于 `K:\UVW\tools\`，缓存置于 `K:\UVW\cache\vcpkg\`，构建输出置于 `K:\UVW\build\`） | BSD/MIT | 取代 Overte 复杂的 Conan + Qt5 混合配置；当前先以 `llvm-mingw` (Clang 23.1.6, `x64-mingw-static`) 验证纯 C++20 核心，MSVC v143 / WinSDK 暂缓。 |
| **图形 RHI** | **Vulkan 1.3 主后端 + 可扩展 RHI 抽象**（Windows/Linux 主用 Vulkan，未来 macOS 可接 Metal；PC 单视口与 XR 双目共用，详见 [RHI_EVALUATION.md](file:///K:/UVW/docs/RHI_EVALUATION.md)） | Apache-2.0 / BSD-2 | 彻底抛弃 Overte 绑定 OpenGL 状态机的 `gpu` 层；锁定前保持渲染接口隔离。 |
| **桌面窗口与输入** | **SDL3** | zlib | 统一管理 PC 桌面窗口、键鼠、手柄与超宽屏/多显示器适配。 |
| **XR 扩展（可选）** | **OpenXR 1.1.x**（可选设备适配器） | Apache-2.0 | 仅作 XR Mode 扩展；普通 PC 无 VR Runtime 时必须完整可运行。 |
| **物理引擎** | **Jolt Physics**（+ V-HACD 凸包分解） | MIT | 取代 Bullet 3.25，原生支持多线程任务调度、双精度大世界坐标与高性能角色碰撞。 |
| **ECS 框架** | **EnTT**（C++20） | MIT | 替代 Overte 深度耦合的 `EntityTree` / `Octree` 继承体系，实现数据与逻辑分离。 |
| **Avatar 与动画** | **自研 `uvw_avatar` / `uvw_animation` / `uvw_ik`**（继承 Overte IK/混合树算法思想） | Apache-2.0 | 剥离 Qt/V8，原生支持 Canonical Rig、Retargeting、BlendTree 与 CCD/TwoBone IK。 |
| **音频与语音** | **Opus 1.5+ / WebRTC Audio Processing / miniaudio + HRTF** | BSD/MIT | 继承 Overte 成熟的音频混音与空间化经验，脱离 Qt 事件循环。 |
| **资产解析** | **fastgltf / cgltf + meshoptimizer + KTX-Software (BasisU)** | MIT / Apache-2.0 | 取代 `QObject` 化的 `GLTFSerializer` 与过时的 `draco 1.3.5`/`etc2comp`/`gli`。 |

---

## 2. 脚本沙箱技术栈（替代 Overte V8/libnode）

| 角色定位 | 选型 | 许可证 | 职责与安全边界 |
| :--- | :--- | :--- | :--- |
| **首期用户游戏脚本** | **Luau**（Roblox 开源） | MIT | 轻量、毫秒级热重载、强沙箱、Visual Scripting 编译目标，承担所有客户端/实例游戏逻辑。 |
| **未来扩展与多语言插件** | **Wasmtime** | Apache-2.0 | 未来服务端扩展与 Rust/C#/C++ 多语言高性能插件运行时。 |
| **统一 Game API 边界** | **安全句柄 + 命令缓冲** | — | **严禁任何脚本直接访问内部 ECS 内存或裸指针**，所有交互经由白名单 API 校验。 |

---

## 3. Game Studio 与 Viewer UI 技术栈（替代 Qt 5.15 / QML）

- **Universal Game Studio 桌面端壳层（已拍板）**：**Web/Tauri UI + 嵌入原生 C++ 渲染视口（`uvw_runtime`）**。复杂面板、资产管理与代码编辑器由 Web UI 承载，3D 视口由原生 C++ 直接渲染，共享同一套运行时。
- **Dear ImGui（MIT）**：**仅用于研发期调试、Profiler 与原型测试工具**，不作为面向用户的最终 Studio 产品界面。
- **Viewer 内部 HUD / VR 面板**：基于原生 RHI 渲染的轻量 UI（如 RmlUi / 空间纹理面板），不依赖 Qt。

---

## 4. 平台服务端技术栈

- **服务端架构（分阶段演进）**：初期以模块化逻辑服务起步（Global Services + Regional Services + Workers），避免过早微服务拆分复杂度；成熟后再按需物理拆分为微服务（**Go** 或 **Rust** + **PostgreSQL** + **Redis** + **S3 兼容对象存储 CAS**）。
- **实时区域节点 & 游戏实例通信**：**QUIC**（多路复用、低延迟、0-RTT 重连，原生 TLS 1.3）+ **Protobuf / FlatBuffers**。
- **容器与实例编排**：**Kubernetes (Agones 游戏服务器编排模式)**，实现游戏实例的秒级扩缩容、崩溃自动拉起与版本灰度回滚。
