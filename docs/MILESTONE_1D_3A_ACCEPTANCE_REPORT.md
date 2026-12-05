# UVW Milestone 1D-3A 验收报告：Native Avatar 与 Imported Avatar 双轨架构

> **里程碑**：Milestone 1D-3A
> **日期**：2026-12-02
> **构建工具链**：Clang 23.1.6 (`K:/UVW/tools/llvm-mingw/bin/clang++.exe`) + Ninja + vcpkg (`x64-mingw-static`)

## 1. 交付范围与代码变更

### 1.1 `uvw_avatar_asset`
- [AssetTypes.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/AssetTypes.hpp)：新增 `AvatarOrigin`（`NativeMakeHuman`、`ImportedExternal`）、`toString(AvatarOrigin)`、`NativeAvatarManifest`，并在 `AssetIdentity` 中增加 `assetVersion` 与 `morphParamVersion`。
- [AvatarAsset.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/AvatarAsset.hpp)：在 `AvatarAsset` 中增加 `origin`（默认 `ImportedExternal`）与 `nativeManifest`。
- [AvatarAssetValidator.cpp](file:///K:/UVW/source/avatar_asset/src/AvatarAssetValidator.cpp)：实现 `NativeMakeHuman` 的 Manifest/SourceFormat/Version/Morph 结构性校验，以及 `ImportedExternal` 无骨骼静态网格（OBJ）的合法性支持。

### 1.2 `uvw_avatar_runtime`
- [AvatarRuntimeCapabilities.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AvatarRuntimeCapabilities.hpp)：新增 `AvatarCapabilities`（`bodyMorphSliders`、`faceMorphSliders`、`muscleMorphSliders`、`nativeSkeleton`、`animationRetargeting`、`expressionControls`）及 UI 能力查询接口（`canShowBodyMorphUI()`、`canShowFaceMorphUI()`、`canShowMuscleMorphUI()`、`canShowExpressionUI()`、`canUseAnimation()`）。
- [AvatarSaveData.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AvatarSaveData.hpp) / [AvatarSaveData.cpp](file:///K:/UVW/source/avatar_runtime/src/AvatarSaveData.cpp)：新增依赖无关的 `AvatarSaveData` JSON 序列化与反序列化，显式保留 `origin`、`assetVersion` 与 `morphParamVersion`。
- [AvatarInstance.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AvatarInstance.hpp) / [AvatarInstance.cpp](file:///K:/UVW/source/avatar_runtime/src/AvatarInstance.cpp)：支持静态无骨骼 `ImportedExternal` 实例化、暴露 UI 能力查询方法及 `exportSaveData()` / `applySaveData()`。

## 2. 单元测试与验证结果

### 2.1 新增测试覆盖
- [AvatarAssetTests.cpp](file:///K:/UVW/source/avatar_asset/tests/AvatarAssetTests.cpp)（Test Case 13）：
  - 合法 `NativeMakeHuman`（含完整 `NativeAvatarManifest`）通过校验；
  - 缺失 Manifest 或 `sourceFormat` 为 `vrm` 的伪造 `NativeMakeHuman` 被拒绝；
  - 无骨骼、无蒙皮的 `ImportedExternal` 静态 OBJ 通过校验。
- [AvatarRuntimeTests.cpp](file:///K:/UVW/source/avatar_runtime/tests/AvatarRuntimeTests.cpp)（Test Case 14）：
  - `NativeMakeHuman` 开启全部 Morph Sliders、原生骨骼、动画重定向与 UI 查询，且 `AvatarSaveData` 序列化/反序列化/恢复完整通过；
  - 带 BlendShapes（含 `MorphCategory::Body`）与骨骼的 `ImportedExternal`（VRM）严格关闭 MakeHuman Morph Sliders 与 `nativeSkeleton`，保留独立的 `animationRetargeting`，且拒绝应用 `NativeMakeHuman` 存档；
  - 无骨骼 `ImportedExternal`（OBJ）实例化为 `Ready`，且 `nativeSkeleton == false`、`animationRetargeting == false`、`canUseAnimation() == false`；
  - 缺失 Manifest 的 `NativeMakeHuman` 在 `AvatarInstance::create()` 中返回 `Invalid`。

### 2.2 构建与 CTest 结果
- **Debug (`K:\UVW\build\avatar_workspace_dbg`)**：4/4 测试套件全部通过（`uvw_avatar_core_tests`、`uvw_avatar_asset_tests`、`uvw_avatar_runtime_tests`、`uvw_avatar_import_tests`）。
- **Release (`K:\UVW\build\avatar_workspace_rel`)**：4/4 测试套件全部通过（`uvw_avatar_core_tests`、`uvw_avatar_asset_tests`、`uvw_avatar_runtime_tests`、`uvw_avatar_import_tests`）。
- **运行时依赖检查**：未引入 MakeHuman、Blender 或 MPFB2 任何运行时依赖。
