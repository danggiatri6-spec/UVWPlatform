# Ara 3D Gen 男女 Avatar 导出与选型审计报告

> **项目来源**：`C:\Users\Administrator\3d-gen`（Ara 3D Gen，MIT 代码 + CC0 MakeHuman 资产）  
> **归档目录**：`K:\UVW\research\avatar_candidate_audit\ara3dgen\`  
> **专项附件**：[UV_SKIN_ANALYSIS.md](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/UV_SKIN_ANALYSIS.md) ｜ [audit_data.json](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/reports/audit_data.json)

---

## 一、导出结果总览

女性与男性均采用完全一致的质量与导出配置（`detail: 'high'`、`age: 0.5`（25 岁）、`rig: 'game'`、`faceBones: true`、`restPose: 'A'`、`animations: false`、`faceShapes: true`、`speechShapes: true`、无衣物/无鞋履/无头发，保留完整人体网格与自然肤色 Skin）：

| 角色 | 身高 | FBX（首选） | GLB（补充完整 PBR） | 参数与原始纹理 |
| --- | --- | --- | --- | --- |
| **女性 Avatar** | 1.6045 m | [ara_female_young_adult.fbx](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/female/ara_female_young_adult.fbx) (7.06 MB) | [ara_female_young_adult.glb](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/female/ara_female_young_adult.glb) (8.11 MB) | [params.json](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/female/params.json) ｜ [textures/female/](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/textures/female/) |
| **男性 Avatar** | 1.7414 m | [ara_male_young_adult.fbx](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/male/ara_male_young_adult.fbx) (7.05 MB) | [ara_male_young_adult.glb](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/male/ara_male_young_adult.glb) (8.10 MB) | [params.json](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/male/params.json) ｜ [textures/male/](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/textures/male/) |

---

## 二、已实际导出并检查的事实

### A. Mesh（网格与拓扑）

- **总规模（High Detail）**：
  - 女性：**63,988 顶点 / 120,068 三角面**（`medium` 未细分基准为 21,124 顶点 / 36,908 三角面）。
  - 男性：**63,982 顶点 / 120,068 三角面**（`medium` 未细分基准为 21,118 顶点 / 36,908 三角面）。
  - *注：男女三角面数与各子分组完全一致（同源 MakeHuman 拓扑），6 个顶点的微差来自 `mouthInside` / `Skin details` 或极少数共点判定差异。*
- **是否为单一连续人体网格 / 是否存在独立 Head / Body Mesh**：
  - **身体表面为单一连续人体网格**，不存在独立的 Head Mesh 与 Body Mesh。
  - 导出模型内部按材质拆分为 **8 个 Material Group / Primitive**：
    1. `Skin`：105,354 tris（52,677 全四边面 Quads）
    2. `Mouth`（口腔内壁）：1,670 tris（835 Quads）
    3. `Skin details`（叠加层）：3,856 tris（1,928 Quads）
    4. `Eyes`（眼球，已剔除角膜透明层）：1,060 tris（530 Quads）
    5. `Eyebrows`：192 tris（96 Quads）
    6. `Eyelashes`：368 tris（184 Quads）
    7. `Teeth`：7,120 tris（3,560 Quads）
    8. `Tongue`：448 tris（224 Quads）
- **面部、眼部、嘴部、手部拓扑**：
  - 全网格 **100% 由四边面（Quads）细分而来**，在 FBX 中保留原始 Quad 拓扑（`PolygonVertexIndex`），在 GLB 中三角化。
  - 面部（`headVerts ≈ 13,240`，`faceVerts ≈ 12,620`）围绕眼眶、鼻翼、口轮匝肌呈标准同心环状布线；眼、牙、舌为独立闭合几何体，支持张嘴与眼球转动；手指为五指独立分段布线，关节处环线充足。

### B. UV 与 C. Skin Texture（摘要，详见专项分析）

- 男女共用 **1 套 UV**（FBX `UVMap` / GLB `TEXCOORD_0`），无负面积翻转三角面，UV 重叠率仅 `0.0004`。
- `Skin` 贴图为 **2048×2048 JPEG（sRGB，3 通道）**，但头部整体仅占 **15.59%~15.69%**（~65.4万~65.8万 px），**面部正面仅占 9.64%~10.08%（~40.4万~42.3万 px，等效 ~636×636~650×650）**。
- 皮肤缺少 Normal / Metallic / 独立 AO 贴图，且 **Albedo 中烘焙了眼窝/鼻翼/腋窝/下颌阴影、头皮发茬噪点及 MakeHuman 水印**。
- GLB 额外包含 `skin_roughness.png`（512×512 PNG），而 **FBX 导出器未嵌入 Roughness 贴图**（仅换算为 Phong `Shininess` 标量）。

### D. Skeleton / Skinning（骨骼与蒙皮权重）

- **骨骼数量与结构**：男女完全一致，共 **69 根骨骼**（`rig: 'game'`，Mixamo 命名规范 + 面部骨骼 + 1 个武器挂点）：
  - 主干与下肢：`Hips` -> `Spine`, `Spine1`, `Spine2`, `Neck`, `Head`, `HeadTop_End`；左右 `UpLeg`, `Leg`, `Foot`, `ToeBase`, `Toe_End`。
  - 面部辅助骨（3 根）：`Jaw`, `LeftEye`, `RightEye`。
  - 上肢与五指：`Left/RightShoulder`, `Arm`, `ForeArm`, `Hand`，每侧 5 指 × 4 节（Thumb1~4, Index1~4, Middle1~4, Ring1~4, Pinky1~4）。
  - 额外挂点骨（1 根）：`WeaponR`（挂在 `RightHand` 下，绑定顶点数为 0）。
- **蒙皮权重实测**：
  - 零权重顶点数：`zeroWeightVerts = 0`；最大权重和误差：`maxWeightSumError = 0`（每顶点最多 4 个骨骼影响，归一化完全正常）。
  - 关键关节覆盖顶点数（女性 / 男性）：`Neck`（2,552 / 2,552）、`Head`（23,113 / 23,123）、`Jaw`（4,283 / 4,267）、`LeftShoulder`（815）、`LeftArm`（1,948）、`Hips`（2,786）、`LeftUpLeg`（2,079）、`LeftLeg`（1,545）。肩、髋、膝、颈部权重分布均衡连续。

### E. Morph Targets（变形目标）

- **数量与保留情况**：共 **34 个 Morph Targets**，在导出时**全部保留于 GLB（`primitives[0].targets` + `extras.targetNames`）与 FBX（`BlendShape` / `BlendShapeChannel`）**。
- **完整清单**：
  - 面部表情（20 个）：`eyeBlinkLeft`, `eyeBlinkRight`, `eyeWideLeft`, `eyeWideRight`, `eyeSquintLeft`, `eyeSquintRight`, `browDownLeft`, `browDownRight`, `browInnerUp`, `browOuterUpLeft`, `browOuterUpRight`, `jawOpen`, `mouthSmile`, `mouthFrown`, `mouthPucker`, `mouthPress`, `mouthStretch`, `noseSneerLeft`, `noseSneerRight`, `mouthUpperUp`。
  - 语音口型 Visemes（14 个）：`viseme_PP`, `viseme_FF`, `viseme_TH`, `viseme_DD`, `viseme_kk`, `viseme_CH`, `viseme_SS`, `viseme_nn`, `viseme_RR`, `viseme_aa`, `viseme_E`, `viseme_I`, `viseme_O`, `viseme_U`。
- **身体比例与五官调整**：Ara 3D Gen 将身体宏参数（身高、胖瘦、肌肉、性别等 606 个 MakeHuman target）在**构建阶段烘焙进网格顶点**，**不会作为运行时 Morph Targets 导出**。

---

## 三、从项目文档获得的信息

- 根据 `docs/exporting.md` 与 `docs/cli.md`：Ara 3D Gen 源码为 MIT 协议，角色网格与贴图源自 **CC0 1.0（Public Domain）MakeHuman 社区资产**，可免费用于商业项目且无需署名；动画源自 CMU Mocap Database。
- 坐标系约定：`+Y` 向上，角色面向 `+Z`，脚底位于 `y = 0`；GLB 单位为米，FBX 单位为厘米；`game` 骨骼兼容 Mixamo / Unity Humanoid / Unreal 重定向。

---

## 四、尚未验证的推断

1. **UVW 自有 Avatar Runtime 实际加载表现**：本次未在 UVW 正式引擎/Runtime 中实机导入 `.fbx` / `.glb`，因此 `WeaponR` 挂点骨、34 个 Morph Targets 名称映射以及 `Mouth`/`Skin details` 材质渲染效果在 UVW Runtime 中的实际表现属于**待实机验证推断**。
2. **第三方商业资产替换成本**：若未来在分离后的 2K Head UV 上重绘写实皮肤（去除 MakeHuman 烘焙阴影与头皮发茬），实际美术工作量需由美术管线评估。

---

## 五、发现的问题

1. **【严重环境缺陷】本地 `3d-gen/public/assets/targets.pack` 为 153 字节空占位文件**：直接运行项目自带 `npm run export` 时，`lib.targets.meta.targets` 为空（0 个目标），导致 `gender: 0` 与 `gender: 1` 导出的全都是未变形的中性基础网格。本项目 `vendor/mh/makehuman/data/targets` 中存在完整源码，我们在不修改原仓库的前提下编译临时 `targets.pack`（606 个目标）才还原出真实的 1.60m 女性与 1.74m 男性形态。
2. **面部 UV 像素严重不足**：单张 2K 贴图下，面部正面仅分得 ~40.4万~42.3万像素，难以满足高清晰度面部特写要求。
3. **贴图烘焙瑕疵**：原始 Albedo 存在烘焙阴影（眼窝/鼻下/腋窝）、头皮发茬噪点及角落 MakeHuman 水印，且缺少 Normal Map。
4. **FBX 材质通道缺失**：FBX 导出未包含 `skin_roughness.png`，PBR 完整度不如 GLB。
5. **无运行时体型 Morphs**：导出文件仅含 34 个面部表情/口型 Morph，若 UVW Runtime 需要实时捏脸/捏身材，需额外导出或接入 MakeHuman 目标。

---

## 六、九、最终验收必答问题

1. **Ara 的 Skin 是否确实全身共用一张纹理？**  
   **是。** `Skin` 与 `Mouth` 共用同一套 `UVMap`（`TEXCOORD_0`）和同一张 2048×2048 `skin_*.jpg` 漫反射贴图（另配一张共用的 512×512 `skin_roughness.png`）。
2. **头部实际获得多少 UV 像素？**  
   在 2048×2048（4,194,304 px）贴图上，**头部整体（含头皮/耳/上颈）占 15.59%~15.69%（约 65.4万~65.8万 px）**，而**面部正面实际仅占 9.64%~10.08%（约 40.4万~42.3万 px，等效 ~636×636 ~ 650×650）**。
3. **独立 Head / Body UV 是否可行？**  
   **完全可行，且成本极低。** MakeHuman 拓扑已在颈部切开 UV 接缝，实验证明沿颈部天然接缝将 `Skin` 拆为 `Skin_Head` 与 `Skin_Body` 两个材质槽时，**新增顶点数为 0**，完全保留连续颈部几何、69 根骨骼、蒙皮权重及 34 个 Morph Targets，颈部衔接无缝。
4. **2K + 2K 能否显著改善面部清晰度？**  
   **能，但取决于头皮处理方式。** 若仅将完整头部 UV 岛等比旋转铺满 2K，面部像素面积可提升 **~2×**（线性 1.405×）；若进一步缩小或重展被头发遮挡的后脑勺头皮区域，面部像素面积可提升 **5×~9×**（线性 2.3×~3.0×），达到 **200万~360万像素**，清晰度将获得质的飞跃。
5. **男女模型是否适合统一 UVW 骨骼接口？**  
   **非常适合。** 男女模型均使用完全同构的 **69 根 Mixamo 兼容骨骼**（`Hips`~`HeadTop_End` + `Jaw` + `Left/RightEye` + 完整手指 + `WeaponR`），骨骼命名、父子层级、拓扑面数完全一致，可共享同一套 UVW 骨骼重定向与动画资产。
6. **Ara 是否值得继续作为 UVW 基础 Avatar 候选？**  
   **值得作为候选基础底座（Base Mesh + Rig + 表情集），但不建议直接原样使用其原始贴图与单张 UV。** 优势在于 CC0 商业友好授权、100% Quad 规范拓扑、男女同构 69 骨 Mixamo 骨骼以及现成的 34 个 ARKit/Viseme 表情口型；前提是 UVW 需在二次加工管线中执行 **Head/Body 2K+2K UV 分离**，并**重制去光照（Delighted）PBR 皮肤贴图（补充 Normal/Roughness）**。

---

## 七、实景截图清单

| 女性正面 | 女性背面 | 女性面部特写 |
| --- | --- | --- |
| ![female_front](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/screenshots/female_front.png) | ![female_back](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/screenshots/female_back.png) | ![female_face](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/screenshots/female_face.png) |

| 男性正面 | 男性背面 | 男性面部特写 |
| --- | --- | --- |
| ![male_front](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/screenshots/male_front.png) | ![male_back](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/screenshots/male_back.png) | ![male_face](file:///K:/UVW/research/avatar_candidate_audit/ara3dgen/screenshots/male_face.png) |
