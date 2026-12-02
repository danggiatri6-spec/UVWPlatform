# AvatarAsset 校验规则与实测报告 (`AVATAR_ASSET_VALIDATION.md`)

**里程碑**：Milestone 1D-1  
**实现位置**：[AvatarAssetValidator.cpp](file:///K:/UVW/source/avatar_asset/src/AvatarAssetValidator.cpp)、[avatar_asset.schema.json](file:///K:/UVW/source/avatar_core/schema/avatar_asset.schema.json)

---

## 1. 校验规则清单

| 模块 | 校验项 | 阻断条件 |
| :--- | :--- | :--- |
| **Identity** | `avatarUuid`、`schemaVersion` | 任一为空 |
| **DeformSkeleton & BindPose** | 拓扑、非零缩放/四元数、IBM 可逆性 | `SkeletonValidator` 或 `BindPose::isValid()` 失败 |
| **CanonicalRig** | Core 15 必选、JointIndex 越界、Custom 父骨骼 | `CanonicalRigBinding::validate()` 失败 |
| **MeshData** | 顶点位置、法线/切线/UV0/UV1/顶点色长度、三角面索引、Submesh、包围盒、存在性 `resourceId` | 空顶点、`NaN`/`Infinity`、索引 `>= vertexCount` 或 `% 3 != 0`、`materialIndex` 越界、缺失 `resourceId` |
| **MaterialData** | PBR 因子有限性、`TextureRef` 资源存在性 | 非有限因子、引用不存在的纹理 `resourceId` |
| **SkinningData** | CSR `vertexInfluenceOffsets`、变长每顶点 `JointIndex`、`weight`、存在性 `resourceId` | 顶点数 `!= mesh.vertexCount`、`JointIndex` 越界、负权重或 `>1.0`、单顶点权重和偏离 `1.0`（含零权重顶点） |
| **Morph & Expressions** | `morphId`/`expressionId` 唯一性、Delta 长度、`bindings` 引用 | Delta 数 `!= vertexCount`、`NaN`/`Infinity`、权重区间非法、Expression 引用缺失 `morphId` |
| **AppearanceData** | `meshIndices` 与 `materialOverrides` | 引用越界的 `meshIndex` 或 `materialIndex` |
| **Resources** | `resourceId` 唯一性 | 空或重复 `resourceId` |

---

## 2. 实测验证结果

- **`uvw_avatar_core_tests`**：`All tests passed (825 assertions in 11 test cases)`
- **`uvw_avatar_asset_tests`**：`All tests passed (55 assertions in 9 test cases)`（覆盖 1D-1 与 1D-1.1 全部审查场景：变长 CSR 蒙皮、Static Mesh、多 Attribute Layout、跨 Mesh `LogicalExpression`、共享/缺失纹理与资源引用校验）
- **Python 3.12 Schema & Validator**：`Ran 15 tests in 0.220s — OK`（含 `avatar_asset.schema.json` Draft 2020-12 校验）
