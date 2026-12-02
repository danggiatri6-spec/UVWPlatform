# Universal Avatar 技术规格说明书 (`UNIVERSAL_AVATAR_SPEC.md`)

**核心原则**：VRM 与 glTF 是**交换与导入格式**，**不是 UVW 的完整 Avatar 编辑与运行时系统**。UVW 建立独立的 `Universal Avatar Schema`（`.uvwa`，完整规范见 [UVWA_FORMAT_SPEC.md](file:///K:/UVW/docs/UVWA_FORMAT_SPEC.md)）、三层 Canonical Rig（见 [CANONICAL_RIG_AND_UVWA_SPEC.md](file:///K:/UVW/docs/CANONICAL_RIG_AND_UVWA_SPEC.md)）与统一静态资产数据模型（[AVATAR_ASSET_DATA_MODEL.md](file:///K:/UVW/docs/AVATAR_ASSET_DATA_MODEL.md)），向下兼容 VRM 0.x/1.0、glTF 2.0 与 Second Life Bento / Classic 历史资产（映射矩阵见 [AVATAR_FORMAT_MAPPING.md](file:///K:/UVW/research/AVATAR_FORMAT_MAPPING.md)）。
> **实现状态说明**：`uvw_avatar_core`、`uvw_avatar_asset` 与 `uvw_avatar_runtime`（Milestone 1D-2 实例隔离基础：[AVATAR_RUNTIME_INSTANCE_SPEC.md](file:///K:/UVW/docs/AVATAR_RUNTIME_INSTANCE_SPEC.md)）已完成并通过全部测试；IK、动画混合、LBS/Morph 运行时计算、USUV 运行时及导入器目前为 **Planned**（待后续里程碑实现）。

---

## 1. 14 项核心子系统架构规范

### 1.1 Universal Rig（统一标准骨架）
- 定义平台级 **Canonical Humanoid Skeleton**（三层体系，稳定 `BoneID` 永久不变，详见 [CANONICAL_RIG_AND_UVWA_SPEC.md](file:///K:/UVW/docs/CANONICAL_RIG_AND_UVWA_SPEC.md) 与自动化校验规范 [AVATAR_VALIDATION_SPEC.md](file:///K:/UVW/docs/AVATAR_VALIDATION_SPEC.md)）：
  1. **Core Rig（22 骨，`0x0001–0x00FF`）**：15 根必选骨（Hips, Spine, Head, L/R UpperArm/LowerArm/Hand, L/R UpperLeg/LowerLeg/Foot）+ 7 根核心可选骨（Chest, UpperChest, Neck, L/R Shoulder, L/R Toes）。缺失 `Neck` 时采用虚拟语义锚点将旋转合并至 `Head`，不篡改原始骨架。
  2. **Extended Rig（`0x0100–0x0FFF`）**：30 根手指骨（连续 ID `0x0100–0x011D`，`0x011E` 起保留）、EyeL/EyeR/Jaw/Tongue（`0x0200–0x0203`）、Ear/Tail/Wing（`0x0300–0x0327`）。
  3. **Custom Rig（`0x1000–0xFFFF`）**：创作者自定义骨骼（Spring 物理链、Socket 挂点、自定义动画）。
- **三层注册表单一真值源**：`source/avatar_core/schema/canonical_bones.json` 驱动 C++ `CanonicalBoneRegistry` 与 Python 校验器（`ADR-006`）；`CanonicalReferencePose`（标准 T-Pose）与 `BindPose`（蒙皮 IBM）严格分离且互不覆盖；实际资产允许合理左右不对称（见 [MILESTONE_1C_1_1_AUDIT.md](file:///K:/UVW/research/MILESTONE_1C_1_1_AUDIT.md)）。

### 1.2 VRM / glTF Importer（纯 C++20 导入器）
- 基于 `fastgltf` / `cgltf`（MIT）实现**零 Qt、零网络阻塞**的独立解析器。
- **VRM 1.0 (`VRMC_vrm`) 与 VRM 0.x (`VRM`) 解析**：提取 `humanoid.humanBones` 映射、LookAt 参数、FirstPerson 网格剔除标记、`VRMC_springBone` 物理参数、`VRMC_materials_mtoon`（映射至平台 PBR/Toon 材质模型）及 Expressions。
- **标准 glTF 2.0 解析**：当缺少 VRM 扩展时，启用启发式骨骼名匹配器（Mixamo / Rigify / UE / Unity / Overte FST 常见命名字典），并在 Studio 提供手动骨骼校准界面。

### 1.3 Bento Compatibility Mapping（Second Life / Bento 兼容映射）
- 历史 Bento 骨架约 130+ 骨骼（含 `mPelvis`、`mTorso`、`mChest`、`mNeck`、`mHead`、`mCollarLeft`、`mShoulderLeft`、`mWristLeft`、`mHandThumb1Left`、`mFaceLipUpperCenter`、`mWing1Left`、`mTail1` 等）。
- **映射策略**：通过独立的 JSON/二进制映射表 `bento_to_canonical.json` 将 Bento 骨骼投影至 Canonical Rig：
  - 躯干/四肢/手指骨直接一对一映射；
  - Bento 面部骨骼（`mFace*`）在导入或运行时转为等效 Blendshape 权重或叠加层（Additive Face Rig），**绝不将旧 Bento 骨骼数量上限固化进 UVW 核心 Schema**。

### 1.4 Legacy Animation Retargeting（历史动画重定向）
- 支持将针对旧骨架（Bento / Mixamo / Overte 动画剪辑）录制的旋转/位移关键帧实时或离线重定向至任意比例的 Universal Rig：
  1. **空间转换**：$R_{\text{target}} = (B_{\text{target}}^{-1} \cdot B_{\text{source}}) \cdot R_{\text{source}} \cdot (B_{\text{source}}^{-1} \cdot B_{\text{target}})$（基于 Bind Pose 局部基变换）。
  2. **Hips 位移缩放**：按 `target_leg_height / source_leg_height` 自动缩放根骨骼（Hips）垂直与水平位移，消除滑步与悬浮。

### 1.5 BlendShape Standard（统一表情形态键标准）
- 采用 **ARKit 52 标准形态键**作为基础原子层（如 `eyeBlinkLeft`, `jawOpen`, `mouthSmileLeft`, `browInnerUp`, `cheekPuff` 等），同时内置 **VRM Expression 语义别名层**（`happy`, `angry`, `sad`, `relaxed`, `surprised`, `aa/ih/ou/ee/oh`, `blink`, `lookUp/Down/Left/Right`）。
- 导入 VRM/glTF 时自动构建权重映射矩阵（支持单表情多 Blendshape 加权组合）。

### 1.6 Procedural Eye Blinking（程序化自然眨眼）
- 独立状态机驱动 `eyeBlinkLeft` / `eyeBlinkRight`：
  - 基于泊松分布/随机间隔（默认 2.5s–6.0s）触发眨眼；
  - 非对称快闭慢睁曲线（闭眼约 60ms，睁眼约 140ms）；
  - 当外部面捕（Face Tracking）或强制表情激活时自动抑制（Suppress）程序化眨眼，避免权重叠加过冲（>1.0）。

### 1.7 Eye Gaze（眼球注视与微眼跳 Saccade）
- 支持双目标模式：
  1. **LookAt 世界坐标目标**（如注视正在说话的附近玩家头部或交互物体）。
  2. **空闲微眼跳（Micro-Saccade）**：无明确目标时每隔 0.8s–2.5s 产生微小角度（±2°–5°）快速眼球偏移，消除“死鱼眼”僵硬感。
- 自动限制眼球偏转角度（Pitch ±20°, Yaw ±30°），并支持驱动眼睑微动（`LidAdjustment`：向上看时上眼睑微抬，向下看时微垂）。

### 1.8 Head Tracking（头部追踪与 IK 融合）
- 支持 PCVR（OpenXR 头显姿态）、Webcam 面捕或桌面鼠标/注视点输入。
- 头部旋转通过加权分配给 `Neck`（约 35%–40%）与 `Head`（约 60%–65%），并受生理角度约束限制，再与全身 IK（UpperBody / TwoBoneIK / CCD）协同求解。

### 1.9 Facial Expression（情绪与手势表情系统）
- 划分三层优先级混合栈（从低到高）：
  1. **Base Layer**：空闲微表情 + 程序化眨眼/注视。
  2. **Speech Layer**：Lip Sync 口型权重（对嘴部 Blendshape 拥有高优先级覆盖/混入）。
  3. **Override / Mood Layer**：用户主动触发的表情预设（VR 控制器手势映射、快捷轮盘、面捕输入）。

### 1.10 Lip Sync（口型同步）
- **双路径驱动**：
  - **实时语音流**：接收 `uvw_audio`（Opus 解码后的本地/远端 PCM 帧）进行短时能量与频带/音素特征分析（Viseme 分类：`sil`, `PP`, `FF`, `TH`, `DD`, `kk`, `CH`, `SS`, `nn`, `RR`, `aa`, `E`, `ih`, `oh`, `ou`），平滑过渡驱动口型。
  - **离线/测试信号**：支持纯音频振幅包络或测试信号源，方便 Phase 2 无音频设备环境下验证。

### 1.11 Body Shape Parameters（体型参数系统）
- 区别于 VRM 静态网格，UVW 支持运行时参数化体型调节（借鉴 Second Life Slider 思路，但基于现代骨骼缩放 + 体型 Morph 混合）：
  - 身高、肩宽、臂长、腿长、躯干粗细、胸围/腰围/臀围比例；
  - 参数改变时同步更新 **Canonical Rig 骨骼长度**、**物理胶囊体碰撞器尺寸**与 **IK 链长**。

### 1.12 Face Shape Parameters（捏脸参数系统）
- 支持骨骼微调（下颌宽、鼻梁高、眼距、眉骨）+ 静态整形 Morph Targets（不参与表情动画，专用于捏脸基准叠加）。
- 与表情 Blendshape 在顶点着色器/计算着色器中线性叠加并钳制，确保捏脸后做表情不穿模。

### 1.13 Appearance & Clothing Layers（外观与多层穿戴系统）
- 支持 **Base Avatar + 服装/配饰槽位（Slots）** 组合：
  - 穿戴件共享或挂载至 Canonical Rig，支持自动蒙皮权重绑定；
  - 支持 **Alpha Mask（遮罩纹理）/ 网格隐藏组**，防止穿多层衣服时内层皮肤穿模（Clipping）。

### 1.14 Skin & Material System（皮肤与 USUV 材质系统）
- **PBR + 次表面散射（SSS）近似** + 可选卡通/MToon 着色模式。
- **USUV（Universal Skin UV Standard）**：定义标准化的头部与身体 UV 语义分区（额头、眼周、鼻部、双颊、唇周、下颌、耳廓），使“照片转皮肤（Photo-to-Skin）”生成的纹理可直接跨所有兼容 USUV 的头部模型无缝复用，并支持妆容/纹身/雀斑多层纹理合成（Texture Compositing）。


---

## 1.12 双轨 Avatar 来源与能力分级 (Milestone 1D-3A)
- **Native Avatar (`NativeMakeHuman`)**：以 MakeHuman 为第一代原生人体与 UV/Morph 标准，运行时完全由 UVW 原生 C++ 资产与 `NativeAvatarManifest` 驱动，零 MakeHuman/Blender/MPFB2 运行时依赖。
- **Imported Avatar (`ImportedExternal`)**：VRM/FBX/glTF/OBJ 等外部模型默认不开启 MakeHuman 身体/面部/肌肉滑轨；骨骼动画重定向能力独立评估，无骨骼静态 OBJ 不标记为支持动画。
- 详见 [NATIVE_AND_IMPORTED_AVATAR_POLICY.md](file:///K:/UVW/docs/architecture/NATIVE_AND_IMPORTED_AVATAR_POLICY.md)。
