# Avatar Runtime Instance 验证报告 (`AVATAR_RUNTIME_VALIDATION.md`)

**里程碑**：Milestone 1D-2  
**模块位置**：`K:\UVW\source\avatar_runtime\`（[AvatarRuntimeTests.cpp](file:///K:/UVW/source/avatar_runtime/tests/AvatarRuntimeTests.cpp)）

---

## 1. 实例隔离与生命周期验证项

| 验证编号 | 测试场景 | 实测结果 |
| :--- | :--- | :--- |
| **1–2** | 同一 `AvatarAsset` 创建两个 `AvatarInstance`，共享同一份 `const AvatarAsset` 地址 | ✅ PASS |
| **3** | 修改实例 A 的 `RuntimePoseState`（旋转 `LeftUpperArm` + 求值 FK/Skin）不影响实例 B | ✅ PASS |
| **4, 11** | 修改实例 A 的多 Mesh `MorphTarget`（`head.smile`, `teeth.smile`）与 `LogicalExpression` 权重不影响实例 B | ✅ PASS |
| **5, 12** | 修改实例 A 的 `RuntimeAppearanceState`（隐藏服装、材质覆盖）不影响实例 B，且不反向写入只读 `AvatarAsset` | ✅ PASS |
| **6** | 销毁实例 A（`destroy()`）后，实例 B 仍保持 `Ready` 并可正常求值 | ✅ PASS |
| **7** | 传入空指针或非法 `AvatarAsset` 时状态置为 `Invalid` 并返回明确错误 | ✅ PASS |
| **8–9** | 初始化为实际 `BindPose`（蒙皮矩阵等于单位矩阵），`CanonicalReferencePose` 不覆盖 `BindPose` | ✅ PASS |
| **10** | 缺失 `Extended Rig`（无 `Jaw`、无手指、无眼球）时仍可创建 `Ready` 实例，`AvatarRuntimeCapabilities`（含 `hasValidAppearance` 实测校验）准确反映实际能力 | ✅ PASS |
| **11–12 (1D-3)** | `AvatarInstance` 编译期不可拷贝、移动后源 `id()` 重置；实例 A 独立挂载外部 Head/Body `RuntimeSkinOverride`（不在 `AvatarAsset` 中），实例 B 与共享资产/Skeleton 不受影响 | ✅ PASS |
| **13 (1D-4)** | `AvatarInstance` 移动赋值后目标原有 `shared_ptr<const AvatarAsset>` 引用计数正确释放（`use_count` 3→1），源对象 `asset() == nullptr` | ✅ PASS |
| **1D-4 真实渲染** | 外部图片文件读取/解码、GPU Texture 创建与 Renderer 绘制 | ❌ **BLOCKED（无 ResourceLoader/Decoder/RHI/Renderer）** |

---

## 2. 实测构建与全量测试结果

- **Debug & Release 双版本全量构建**（Clang `23.1.6` + Ninja + CMake `4.5.1` + `vcpkg x64-mingw-static`，`-Wall -Wextra -Wpedantic`）：**0 Error, 0 Warning**
- **CTest 全量套件**（Debug `0.77 sec` / Release `0.20 sec`，`3/3` 全部通过）：
  - `uvw_avatar_core_tests`
  - `uvw_avatar_asset_tests`
  - `uvw_avatar_runtime_tests`（含 1D-3 不可拷贝静态断言、移动重置与外部 Head/Body Skin Override 测试）
  - `uvw_avatar_import_tests`（Phase 1：8 项 Catch2 测试，覆盖 Overte 迁移 `Transform::inverse`/`blend`/`mirrorX`、`PoseBuffer::evaluateAbsolutePose`、Mock VRM/glTF/SL Bento 一致性、`no_neck` 可选骨骼容错、`AvatarAssetBuilder` 失败诊断与多 `AvatarInstance` 状态隔离）
- **Phase 1 双配置构建测试**：
  - `clang-debug`（`J:\uvw_build\phase1_clang_dbg`）：`4/4` CTest 全部通过（`0.40 sec`）。
  - `clang-release`（`J:\uvw_build\phase1_clang_rel`）：`4/4` CTest 全部通过（`0.14 sec`）。
- **Python 3.12 Validator**：`Ran 15 tests in 0.351s — OK`
- **符号隔离扫描**：`llvm-nm --undefined-only` 检查 `libuvw_avatar_core.a`、`libuvw_avatar_asset.a`、`libuvw_avatar_runtime.a`、`libuvw_avatar_import.a`，均为 `0` Qt / OpenGL / Overte Viewer 符号。

---

## 3. 未完成内容（Planned）

- IK（TwoBone / CCD / FullBody）、动画重定向与混合、LBS 顶点蒙皮计算、Morph 顶点混合计算、Avatar Renderer 与导入器均留待后续里程碑。
