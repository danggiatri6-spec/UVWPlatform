# UVW Phase 2 — `avatar_runtime` 最小可运行原型骨架

> **当前状态**：目录骨架已建立（Phase 1.5），**尚未开始 C++20 编码与编译验证**，等待项目负责人审批及本地 MSVC/CMake/Ninja 环境就绪后进入 Phase 2 实现。

## 约束红线
1. **零 Qt**（禁止 `#include <Q*>`）
2. **零 V8 / Node.js**
3. **纯 C++20**（独立 CMake 目标 `uvw_avatar_core`）
4. **构建目录外置**：配置与编译产物必须输出至 `J:\uvw_build\avatar_runtime`（严禁在 `K:\UVW` 内生成大型 `.pdb` 与依赖缓存）。

## 目录结构规划

```text
prototypes/avatar_runtime/
├── README.md                  # 本说明与验收清单
├── CMakeLists.txt             # (Phase 2) 纯 C++20 构建脚本
├── include/uvw/avatar/        # (Phase 2) 公共头文件 (Rig, Mapper, IK, Facial)
├── src/                       # (Phase 2) 核心实现 (fastgltf/cgltf 导入, TwoBone/CCD IK, Blink/Gaze/BlendShape)
├── app/                       # (Phase 2) 可视化测试程序 (Dear ImGui 仅用于调试滑块与骨骼线框)
├── tests/                     # (Phase 2) 自动化单元测试 (Catch2 / GoogleTest)
└── assets/                    # (Phase 2) 测试用 VRM / glTF / Bento 映射表
```
