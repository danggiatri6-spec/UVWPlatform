# UVW 标准 Avatar 规范差距与骨骼/网格/运行时审计报告 (`STANDARD_AVATAR_AUDIT.md`)

**审计日期**：2026-12-02  
**目标定位**：暂停多格式（VRM / SL Bento / 任意 glTF）导入扩展，以**建立 UVW 唯一标准 Avatar** 为最高优先级；外部模型仅作研究参考或未来离线重绑定/重定向来源，绝不在 UVW 内建立第二套运行时骨架、面部或动画系统。

---

## 一、现有代码与标准 Avatar 规范的核心差距汇总

### 1. `avatar_core`（骨骼拓扑、注册表与姿态）
- **现有实现**：
  - [CanonicalBoneTable.generated.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp)：已定义 **56 根**标准骨骼（`BoneTier::Core` 22 根：`ID 1..25`，含 15 必选 + 7 可选；`Extended` 30 根手指骨 `ID 256..285` + 4 根面部骨 `LeftEye=512`, `RightEye=513`, `Jaw=514`, `Tongue=515`）。
  - [SkeletonDefinition.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/SkeletonDefinition.hpp)、[BindPose.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/BindPose.hpp)、[PoseBuffer.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/PoseBuffer.hpp)：支持父先于子拓扑、IBM 校验、`evaluateFK()`、`evaluateAbsolutePose()`、`computeSkinMatrices()`，以及迁移自 Overte 的 `Transform::inverse()` / `mirrorX()` / `blend()`。
- **核心差距**：
  1. **缺少 Twist（扭转）辅助骨与末端/挂点规范**：56 骨注册表中尚无上臂/前臂/大腿/小腿 Twist 骨，也未定义标准服装/武器/头饰 Socket 挂点 BoneID 约定。
  2. **缺少男女共用骨架的比例缩放与体型基准**：`CanonicalReferencePose` 仅定义单一静态 T-Pose，尚无**男女身高/肩宽/骨盆比例差异**的参数化骨长调整（Bone Length / Proportion Scaling）与体型预设结构。
  3. **缺少 IK 与动画混合/重定向实现**：目前仅有 FK 与单帧 `PoseBuffer`，无 TwoBone/CCD/FullBody IK、动画层混合或离线重定向执行器。

### 2. `avatar_asset`（网格、UV、材质、Morph 与穿戴）
- **现有实现**：
  - [AvatarAsset.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/AvatarAsset.hpp)、[MeshData.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/MeshData.hpp)：支持多 Mesh / 多 Submesh、版本化 `VertexAttributeLayout`、`texCoords0` + `texCoords1`（次级 UV 通道）。
  - [MaterialData.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/MaterialData.hpp)：支持标准 PBR 因子与 5 张贴图引用。
  - [MorphTargetData.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/MorphTargetData.hpp)：支持 `MorphCategory`（`Body`, `Face`, `Expression`, `Custom`）、`meshIndex`、位置/法线/切线增量及 `LogicalExpression`。
  - [AppearanceData.hpp](file:///K:/UVW/source/avatar_asset/include/uvw/asset/AppearanceData.hpp)：支持 `AppearanceSlot`（`Skin`, `Hair`, `Eyes`, `Eyebrows`, `Makeup`, `Clothing`, `Accessories`）与 `MaterialOverride`。
- **核心差距**：
  1. **材质缺少语义角色标签**：`MaterialData` 本身无 `MaterialSemanticRole`（例如区分 `HeadSkin`、`BodySkin`、`Eyes`、`Teeth`、`Clothing`），目前仅 `avatar_runtime` 的 `RuntimeSkinOverride` 拥有 `SkinZone`，存在误覆盖非皮肤材质的风险。
  2. **Morph 参数集尚未标准化**：`AvatarAssetValidator` 未强制约束标准 `Body` 体型 Morph、`Face` 捏脸 Morph 与 `Expression`（ARKit 52 + Viseme 14）标准 ID 集。
  3. **服装与穿戴防穿模机制缺失**：`AppearanceData` 尚无 **Body Alpha Mask / 隐藏面组（Hidden Face Group）** 与 **Clothing Fit Morph** 元数据，无法在穿衣时自动隐藏被遮挡身体皮肤。

### 3. `avatar_runtime`（运行时实例与 Skin Override）
- **现有实现**：
  - [AvatarInstance.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/AvatarInstance.hpp)、[RuntimeAppearanceState.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/RuntimeAppearanceState.hpp)、[RuntimeMorphState.hpp](file:///K:/UVW/source/avatar_runtime/include/uvw/runtime/avatar/RuntimeMorphState.hpp)：已实现多实例共享只读 `AvatarAsset`、独立 `Pose` / `Morph` / `Appearance` / `RuntimeSkinOverride`（含 `SkinZone::Head / Body / FullBody`）。
- **核心差距**：
  1. `RuntimeMorphState` 仅保存权重，尚未执行 CPU/GPU Morph 混合计算。
  2. `RuntimeSkinOverride` 仅保存外部 `ResourceRef` 元数据，尚未对接资源加载、图片解码与渲染器纹理绑定。
  3. 尚无 Overte 渲染桥接层（`AvatarRenderBridge`），无法在 Overte 渲染器中真实显示。

### 4. `avatar_import`（导入模块定位修正）
- 保留现有 [IAvatarImporter.hpp](file:///K:/UVW/source/avatar_import/include/uvw/import/IAvatarImporter.hpp)、[AvatarAssetBuilder.hpp](file:///K:/UVW/source/avatar_import/include/uvw/import/AvatarAssetBuilder.hpp) 与 Phase 1 Mock 测试，**暂停** VRM / SL Bento / 任意 glTF 解析器开发。

---

## 二、标准 Avatar 关键技术规范方向（基于已有实测研究）

1. **男女共用统一骨骼拓扑与网格体系**
   - 参考 [ARA3DGEN_AVATAR_AUDIT.md](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/ARA3DGEN_AVATAR_AUDIT.md) 实测：同源 MakeHuman 四边面拓扑下，女性（63,988 顶点 / 120,068 三角面 / 1.6045 m）与男性（63,982 顶点 / 120,068 三角面 / 1.7414 m）可**完全共用同一套标准骨骼（Core 22 + 手指 30 + 面部 4 + 必要 Twist/挂点）与相同 8 组材质划分**（`Skin`, `Mouth`, `Skin details`, `Eyes`, `Eyebrows`, `Eyelashes`, `Teeth`, `Tongue`）。
   - 男性与女性差异通过**统一 Base 网格 + 性别/体型 Morph + 骨长比例参数**表达，而非两套割裂拓扑。
2. **Head / Body 网格分区与 Skin UV 布局**
   - 单张 2048×2048 全身贴图中面部正面仅占 `9.64%–10.08%`（~636×636 px），清晰度不足（见 [UV_SKIN_ANALYSIS.md](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/UV_SKIN_ANALYSIS.md)）。
   - 已有 UV 拆分实验 [experiment_summary.json](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/reports/experiment_uv_split/experiment_summary.json) 验证：按 `neckSplitY = 1.4125` 将皮肤拆分为独立材质区 `Head`（31,130 tris，`skin_head_2k.png`，UV 面积放大 `1.97×`）与 `Body`（74,224 tris，`skin_body_2k.png`），颈部接缝 `0` 冗余复制顶点，可直接与 `RuntimeSkinOverride` 的 `SkinZone::Head` / `SkinZone::Body` 一一对应。
   - **皮肤资产整改要求**：去除原始参考贴图中的烘焙阴影/AO 与 MakeHuman 水印，补齐 Normal / Roughness 通道（Priscilla 历史资源因 S3 `403` 及授权不明已淘汰，见 [PRISCILLA_SKIN_AUDIT.md](file:///K:/UVW/research/overte_priscilla_extraction/reports/PRISCILLA_SKIN_AUDIT.md)）。
3. **统一面部表情与 Morph 参数**
   - 在现有 34 个实测 Morph（20 表情 + 14 Viseme）基础上，收敛并扩展为 **UVW 标准 Morph 集**：ARKit 52 表情 + 14 Viseme 口型 + 体型/捏脸静态 Morph。

---

## 三、后续执行路线（Next Steps）

1. **制定标准 Base Avatar 规范与数据结构补齐**：在 `MaterialData` 增加 `MaterialSemanticRole`，在 `AppearanceData` 增加服装遮罩/隐藏组支持，冻结 UVW 标准骨骼（补齐 Twist）与 Morph ID 清单。
2. **构建标准 Base Avatar 资产**：产出通过 `AvatarAssetValidator` 的标准男/女 Base Avatar 资产（分离 Head/Body 2K UV、干净 PBR 贴图、完整 Morph 与骨骼绑定）。
3. **审计并实现 Overte 渲染桥接（`AvatarRenderBridge`）**：将 UVW `AvatarAsset` + `AvatarInstance`（`PoseBuffer` / `RuntimeMorphState` / `RuntimeSkinOverride`）桥接至 Overte 渲染器实现真实角色显示。
4. **标准身体端到端验证**：在标准角色上实测 Head/Body 独立换肤、Body/Face Morph 变形、服装穿戴防穿模与动画驱动。
