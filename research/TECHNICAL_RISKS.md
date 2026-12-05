# 技术风险与障碍清单 (`TECHNICAL_RISKS.md`)

---

## 1. 当前环境与基础设施风险（已实测验证）

| 编号 | 风险描述 | 实测证据 | 影响 | 缓解措施 |
| :--- | :--- | :--- | :--- | :--- |
| **R-01** | **本地缺少 C++/Rust 编译工具链** | 本机检测仅存在 `git 2.55.0` 与 `node v24.20.0`；`cmake`、`ninja`、`python`、`rustc`、`cl`（Visual Studio）、`clang++` 均未安装或未加入 PATH。 | 无法在当前环境直接编译 C++/Rust 原型。 | 下一阶段启动原型前，需安装 Visual Studio 2022（MSVC + Windows SDK）、CMake 3.28+、Ninja 与 Python 3.11+。 |
| **R-02** | **K 盘剩余空间有限** | `K:` 盘剩余约 `27.97 GB`（总容量 `83.89 GB`）。 | 完整 C++ 构建缓存、Debug 符号与大型 3D 资产极易占满磁盘。 | 构建目录与包管理器缓存（vcpkg/Conan/Cargo）需精简配置，避免全量 Debug 符号堆积。 |

---

## 2. 技术路线与架构风险

| 编号 | 风险描述 | 技术根源 | 严重度 | 应对方案 |
| :--- | :--- | :--- | :--- | :--- |
| **R-03** | **Viewer 与 Game Studio 运行时分裂** | 若 Studio 为图方便使用独立编辑器渲染/物理逻辑，会导致“编辑器所见非 Viewer 所得”。 | **极高** | 强制两者链接同一套 `uvw_runtime` 动态/静态库，共享同一份 Scene/Entity/Avatar Schema。 |
| **R-04** | **大世界单精度浮点抖动与物理边界** | Overte `PhysicsEngine.h` 锁定 `HALF_SIMULATION_EXTENT = 512.0f`，超出 1km 物理与渲染精度急剧劣化。 | **高** | 世界坐标采用 **64 位双精度（或分段 Origin Shifting）**，渲染层转为相机相对单精度（Camera-Relative Rendering）。 |
| **R-05** | **用户游戏沙箱逃逸与资源耗尽** | V8/原生脚本若无严格隔离，恶意或低效游戏会拖垮主世界帧率或篡改主世界状态。 | **极高** | 游戏实例必须运行在独立进程/隔离 Wasm/Luau 沙箱中，强制执行 CPU 指令配额（Fuel）、内存上限与白名单权限 API。 |
| **R-06** | **Universal Avatar 跨标准重定向失真** | SL/Bento（经典 130+ 骨，含非标准挂点）、VRM（Humanoid 必选/可选骨 + SpringBone）、glTF 骨架拓扑与默认 T-Pose/A-Pose 差异巨大。 | **高** | 设计标准中间骨架（Canonical Skeleton）与姿态校准器，对 Bento 历史资产采用映射表兼容而非固化骨骼上限。 |
| **R-07** | **USUV 照片转皮肤的拓扑与接缝挑战** | 通用头模 UV 若与普通照片人脸五官比例不一致，投影后会出现眼角/嘴角拉伸与接缝错位。 | **中** | 预先定义 68/468 点人脸特征锚点与 UV 语义分区（眼睑、唇线、鼻翼、耳廓），建立标准头模 UV 规范后再接入算法。 |
| **R-08** | **自研 RHI + Vulkan + OpenXR 研发周期过长** | 从零手写跨平台 PBR/阴影/后处理/VR 立体渲染管线工作量极大。 | **高** | 阶段二先以最小可运行窗口（如 GLFW/SDL3 + Vulkan/bgfx/wgpu 评估）验证 Avatar Runtime，再逐步扩展世界渲染管线。 |
