# Phase 1 Overte Upstream Mapping & Gap Analysis

## 1. Upstream Repository Verification

- **Upstream Repository**: `K:\UVW\reference\overte` (`overte-org/overte`)
- **Verified Commit**: `306d7a9f1aeb2877fec531227adaaa9d0f828dd2` (`2026-11-29 11:40:46 +0100`)
- **License**: Apache-2.0 (Copyright 2015 High Fidelity, Inc. / Overte contributors)
- **Constraint**: `K:\UVW\reference\overte` is strictly read-only; no Qt (`QObject`, `QString`, `QDebug`), OpenGL, or Overte Viewer/HFM symbols are linked into UVW Phase 1 native libraries.

---

## 2. Architecture Comparison & Gap Table

| 功能 (Capability) | 现有实现 (Existing UVW Implementation) | Overte 源码对应实现 (`306d7a9f...`) | 差距 (Gap) | 处理方式 (Phase 1 Resolution) |
|---|---|---|---|---|
| **Avatar Core** | `uvw::avatar` (`MathTypes`, `Transform`, `HumanoidBone`, `CanonicalBoneRegistry`, `CanonicalReferencePose`) | `libraries/animation/src/AnimPose.h/.cpp`, `AnimNode.h/.cpp` | 缺少 `AnimPose::inverse`、`mirror`、`blend` 对等纯 C++20 变换方法；Overte 原版耦合 `glm` + `QDebug` | 在 `MathTypes.hpp` / `Transform.cpp` 迁移 `inverse()`、`mirrorX()`、`blend()`，剥离 `QDebug`，保留 Apache-2.0 溯源头 |
| **Skeleton** | `SkeletonDefinition`、`BindPose`、`SkeletonValidator` | `libraries/animation/src/AnimSkeleton.h/.cpp` | Overte `AnimSkeleton` 依赖 `HFMModel`、`QString`、`QObject`；UVW 已有独立拓扑和 BindPose | 保留 UVW `SkeletonDefinition` 与 `CanonicalRigBinding` 解耦设计；从 `AnimSkeleton` 迁移单关节递归求绝对姿态语义 |
| **PoseBuffer** | `PoseBuffer::evaluateFK`、`computeSkinMatrices` | `AnimSkeleton::getAbsolutePose` / `convertRelativePosesToAbsolute` | 缺少按需单关节绝对姿态查询接口 `evaluateAbsolutePose(skeleton, idx)` | 在 `PoseBuffer.hpp/.cpp` 新增 `evaluateAbsolutePose`，并与 `evaluateFK` 矩阵输出对齐验证 |
| **AvatarAsset / RuntimeInstance** | `uvw::asset::AvatarAsset`、`AvatarAssetValidator`、`uvw::runtime::avatar::AvatarInstance` | `libraries/entities-renderer/src/RenderableEntityItem`、`Model`、`Rig`（耦合渲染与 Qt） | Overte 将骨架、渲染、网络和资源加载耦合在 Viewer/Renderable 层 | 保持 UVW 只读 `AvatarAsset` 与可变 `AvatarInstance` 隔离架构不变 |
| **Unified Importer (`avatar_import`)** | 无统一导入框架 | `libraries/hfm/src/HFM.h`、`libraries/fbx/`、`libraries/model-serializers/` | Overte 导入器直接输出 HFM 内部结构且依赖 Qt/Networking | 新建纯 C++20 `uvw::import` (`IAvatarImporter`, `AvatarAssetBuilder`, `ImportDiagnostics`, `MockVrmImporter`, `MockGltfImporter`, `MockSlBentoImporter`) 作为后续真实解析器边界 |
| **Inspector CLI** | 无 | Overte Debug/Rig Inspector（GUI 内置） | 缺少无头 CLI 诊断工具 | 新建 `avatar-inspector` CLI，支持打印骨架树、`CanonicalRigBinding`、`BindPose`/IBM 校验和导入诊断 |

---

## 3. Migrated Overte Algorithms & Attribution Records

1. **`Transform::inverse()`, `Transform::mirrorX()`, `Transform::blend()`**
   - **UVW Target**: `K:\UVW\source\avatar_core\include\uvw\avatar\MathTypes.hpp`, `K:\UVW\source\avatar_core\src\Transform.cpp`
   - **Overte Origin**: `libraries/animation/src/AnimPose.h` & `libraries/animation/src/AnimPose.cpp` (`306d7a9f1aeb2877fec531227adaaa9d0f828dd2`)
   - **Notes**:
     - `inverse()`: Inverts rotation (`glm::inverse`), scale reciprocal (`1/s`), and rotated-scaled translation (`invScale * (invRot * -translation)`). Exact in TRS space for rigid and uniform-scale transforms.
     - `mirrorX()`: Mirrors across X (`-translation.x`, `quat(w, x, -y, -z)`) without introducing negative scale.
     - `blend()`: Linear interpolation for translation/scale and shortest-arc normalized SLERP for rotation.
     - Qt `QDebug` stream operators and Overte-specific `AnimPose` serialization helpers were intentionally omitted.

2. **`PoseBuffer::evaluateAbsolutePose()`**
   - **UVW Target**: `K:\UVW\source\avatar_core\include\uvw\avatar\PoseBuffer.hpp`, `K:\UVW\source\avatar_core\src\PoseBuffer.cpp`
   - **Overte Origin**: `libraries/animation/src/AnimSkeleton.cpp` (`AnimSkeleton::getAbsolutePose`, `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`)
   - **Notes**:
     - Recursively composes parent-to-child local `Transform`s up to root (`kInvalidJointIndex`), verified against `PoseBuffer::evaluateFK` model matrices.
     - Overte's `HFMModel` / `QString` / `QMap` dependencies were excluded.
