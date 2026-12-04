# Milestone 1D-2 模块边界与设计审查 (`MILESTONE_1D_2_DESIGN_REVIEW.md`)

---

## 1. 模块依赖方向（严格 DAG）

```text
uvw_avatar_core (数学 / Skeleton / BindPose / PoseBuffer / CanonicalRig)
        ▲
        │
uvw_avatar_asset (AvatarAsset / MeshData / SkinningData / Material / Morph / Appearance)
        ▲
        │
uvw_avatar_runtime (AvatarInstance / RuntimePoseState / RuntimeMorphState / RuntimeAppearanceState / Capabilities)
```

- **零重复定义**：`uvw_avatar_runtime` 不重复定义 `PoseBuffer`、`Transform`、`BoneID`、`SkeletonDefinition`、`BindPose`、`MorphTargetData` 或 `AppearanceSlot`。
- **只读共享边界**：通过 `std::shared_ptr<const AvatarAsset>` 在类型系统层面强制阻止 Runtime 修改静态资产。
- **能力降级兼容**：`AvatarRuntimeCapabilities` 独立报告骨骼能力与 Morph/Expression/Skinning/Appearance 能力，缺失 `Jaw` 或手指骨时仍允许创建 `Ready` 实例。
