# Avatar 统一资产数据模型规范 (`AVATAR_ASSET_DATA_MODEL.md`)

**里程碑**：Milestone 1D-1  
**状态**：设计与基础数据结构已实现（Runtime 蒙皮/Morph 混合/导入器/渲染属后续里程碑，标记为 Planned）

---

## 1. 定位与模块职责边界

`uvw_avatar_asset`（位于 `K:\UVW\source\avatar_asset\`）建立在 `uvw_avatar_core`（`K:\UVW\source\avatar_core\`）之上，**直接复用** `SkeletonDefinition`、`BindPose`、`CanonicalRigBinding`、`CanonicalReferencePose`、`Transform` 与 `BoneID`，严禁重复定义。

| 模块 | 职责内容 | 状态 |
| :--- | :--- | :--- |
| **`uvw_avatar_core`** | `Transform`, `SkeletonDefinition`, `BindPose`, `PoseBuffer`, `CanonicalBoneRegistry`, `CanonicalRigBinding`, `CanonicalReferencePose` | ✅ 已完成（1A–1C-1.1） |
| **`uvw_avatar_asset`** | `AvatarAsset`, `AssetIdentity`, `AssetMetadata`, `MeshData`, `SkinningData`, `MaterialData`, `MorphTargetData`, `AppearanceData`, `AssetExtensions`, `AvatarAssetValidator` | ✅ 本阶段（1D-1）实现 |
| **`uvw_avatar_runtime`** | 运行时 Avatar 实例、当前 `PoseBuffer`、动画状态机、IK、实时 Morph 权重混合、实时外观切换 | ⏳ Planned（后续里程碑） |
| **`uvw_avatar_import`** | VRM 0.x/1.0、glTF 2.0、SL Bento/Classic 导入器 | ⏳ Planned（后续里程碑） |

**核心边界**：`AvatarAsset` 是**静态资产数据模型**，Viewer、Creator Mode 与 Game Studio 共享同一模型；严禁将实时姿态、动画播放进度或网络同步状态写入 `AvatarAsset`。

---

## 2. 所有权、生命周期与索引规则

```text
AvatarAsset (值/智能指针所有权根节点)
 ├── identity        (AssetIdentity: avatarUuid, schemaVersion)
 ├── metadata        (AssetMetadata: displayName, author, license, tags)
 ├── canonicalRig    (uvw::avatar::CanonicalRigBinding — BoneID <-> JointIndex)
 ├── canonicalRef    (uvw::avatar::CanonicalReferencePose — T-Pose 语义/重定向基准)
 ├── deformSkeleton  (uvw::avatar::SkeletonDefinition — 实际变形骨骼树)
 ├── bindPose        (uvw::avatar::BindPose — 实际 IBM，不可被 canonicalRef 替代)
 ├── meshes[]        (MeshData: 0..M-1，支持身体/头/眼/牙/睫毛/Static 配件；独立 VertexAttributeLayout 与 UV0/UV1)
 │    └── submeshes[] -> materialIndex ∈ [0, materials.size())
 ├── materials[]     (MaterialData: 0..K-1，渲染器无关 PBR 描述，通过 TextureRef 引用 resources)
 ├── skinning[]      (SkinningData: CSR 变长每顶点 Influences，meshIndex ∈ [0, meshes.size())，JointIndex ∈ [0, deformSkeleton.jointCount())；Static Mesh 可无 SkinningData)
 ├── morphTargets[]  (MorphTargetData: meshIndex ∈ [0, meshes.size())，顶点增量数 == mesh.vertexCount)
 ├── expressions[]   (LogicalExpression: 逻辑表情 -> 多 Mesh MorphTarget 组合绑定)
 ├── appearance      (AppearanceData: 槽位配置与 MaterialOverride，不替代 Mesh/Skeleton)
 ├── resources[]     (ResourceRef: 唯一 resourceId + 规范化相对 URI + SHA-256；Mesh/Texture 引用必须存在)
 ├── sourceProvenance(源格式、版本与转换记录)
 └── extensions      (AssetExtensions: 保留未知扩展键值树，支持 Round-Trip)
```

### 关键索引不变量
1. **BoneID 与 JointIndex 分离**：`SkinningData` 仅使用 `deformSkeleton` 的 `JointIndex`，**禁止**使用 `Canonical BoneID` 作为蒙皮索引。
2. **IBM 来源**：`bindPose` 仅由 `deformSkeleton` 的局部绑定变换计算，`CanonicalReferencePose` 绝不修改 `IBM`。
3. **多网格与多材质**：允许多个 `MeshData` 共用同一 `deformSkeleton`；单个 `MeshData` 通过 `submeshes` 分区引用不同 `MaterialData`。
4. **Morph 分类解耦**：`MorphCategory` 划分为 `Body`、`Face`、`Expression`、`Custom`，不将 ARKit 52 硬编码为唯一标准。


---

## Milestone 1D-3A 补充：AvatarOrigin 与版本元数据 (`NativeMakeHuman` vs `ImportedExternal`)

- `AvatarAsset` 新增 `origin`（`AvatarOrigin::NativeMakeHuman` / `AvatarOrigin::ImportedExternal`，默认 `ImportedExternal`）与 `nativeManifest`（`NativeAvatarManifest`）。
- `AssetIdentity` 新增 `assetVersion` 与 `morphParamVersion`，用于角色存档兼容性校验与迁移。
- 详见 [NATIVE_AND_IMPORTED_AVATAR_POLICY.md](file:///K:/UVW/docs/architecture/NATIVE_AND_IMPORTED_AVATAR_POLICY.md)。
