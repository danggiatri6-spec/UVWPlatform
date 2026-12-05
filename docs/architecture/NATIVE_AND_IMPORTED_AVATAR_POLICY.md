# Native Avatar 与 Imported Avatar 双轨架构政策 (Milestone 1D-3A)

> **状态**：已实施并验证（Milestone 1D-3A）
> **适用模块**：`uvw_avatar_asset`、`uvw_avatar_runtime`

## 1. 核心架构原则

UVW 采用严格的双轨 Avatar 架构，区分原生可控人体与外部导入模型：

1. **Native Avatar (`AvatarOrigin::NativeMakeHuman`)**
   - MakeHuman 仅作为第一代原生人体标准、UV 拓扑标准、Morph Target 与基础资产来源；
   - **禁止**游戏运行时依赖 MakeHuman、Blender 或 MPFB2；
   - UVW 运行时通过独立 C++ 数据结构与 `NativeAvatarManifest` 驱动身体、五官、肌肉 Morph Slider、原生骨骼及表情控制。

2. **Imported Avatar (`AvatarOrigin::ImportedExternal`)**
   - 支持 VRM、FBX、glTF、OBJ 等外部导入模型；
   - **默认不支持 MakeHuman 原生人体滑轨**：即使外部模型包含 BlendShapes（包括名为 Body/Face 的 MorphTarget）或骨骼，也不得开启 `bodyMorphSliders`、`faceMorphSliders`、`muscleMorphSliders` 或 `nativeSkeleton`；
   - 骨架动画兼容性独立评估：`animationRetargeting` 仅取决于 `canonicalRig.hasCoreComplete && hasSkinning`；无骨骼静态模型（如静态 OBJ）可作为静态资产加载，但 `nativeSkeleton = false` 且 `animationRetargeting = false`。

## 2. 资产验证与防伪规则 (`AvatarAssetValidator`)

- `AvatarAsset::origin` 默认为 `AvatarOrigin::ImportedExternal`（Fail-Closed 安全默认值）。
- 声明为 `AvatarOrigin::NativeMakeHuman` 的资产必须通过以下结构化校验，缺一不可：
  1. 完整的 `NativeAvatarManifest`（`manifestId`、`topologyStandard`、`skeletonStandard`、`morphTargetSetVersion` 均非空）；
  2. `sourceProvenance.sourceFormat` 必须为 `"native"` 或 `"makehuman"`（禁止 `vrm`/`fbx`/`gltf`/`obj` 伪造为 Native）；
  3. `identity.assetVersion` 与 `identity.morphParamVersion` 非空；
  4. 完整的 `deformSkeleton`、`bindPose` 与 `canonicalRig`（核心骨骼齐全）；
  5. 若 manifest 声明了 `hasBodyMorphSliders` / `hasFaceMorphSliders` / `hasMuscleMorphSliders`，则 `morphTargets` 不得为空。
- `AvatarOrigin::ImportedExternal` 允许无骨骼且无蒙皮的静态网格（如 OBJ）通过校验。

## 3. 运行时能力矩阵 (`AvatarCapabilities`)

| 能力字段 | `NativeMakeHuman` | `ImportedExternal` (带骨骼) | `ImportedExternal` (无骨骼 OBJ) |
| :--- | :---: | :---: | :---: |
| `bodyMorphSliders` | 由 Manifest 决定 | `false` | `false` |
| `faceMorphSliders` | 由 Manifest 决定 | `false` | `false` |
| `muscleMorphSliders` | 由 Manifest 决定 | `false` | `false` |
| `nativeSkeleton` | `rig.hasCoreComplete` | `false` | `false` |
| `animationRetargeting` | `rig.hasCoreComplete && hasSkinning` | `rig.hasCoreComplete && hasSkinning` | `false` |
| `expressionControls` | `hasLogicalExpressions \|\| hasMorphTargets` | `hasLogicalExpressions` | `hasLogicalExpressions` |

## 4. UI 能力查询与存档序列化

- UI 查询接口（位于 `AvatarRuntimeCapabilities` 与 `AvatarInstance`）：
  - `canShowBodyMorphUI()`
  - `canShowFaceMorphUI()`
  - `canShowMuscleMorphUI()`
  - `canShowExpressionUI()`
  - `canUseAnimation()`
- 角色存档结构 `AvatarSaveData`（`AvatarSaveData.hpp/.cpp`）显式保存并校验：
  - `origin` (`NativeMakeHuman` / `ImportedExternal`)
  - `assetVersion`
  - `morphParamVersion`
  - `morphWeights` / `expressionWeights`
  - `AvatarInstance::applySaveData()` 会校验 `origin` 与版本一致性，防止将 Native MakeHuman 滑轨参数错误应用到 Imported External 模型。
