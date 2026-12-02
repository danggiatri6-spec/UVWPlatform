# Canonical Humanoid Rig 与 `.uvwa` 数据标准（Milestone 1B）

**状态**：Milestone 1B 规范核验版（**设计已确定，尚未进入 C++ 编码**；不推翻 Milestone 1A 已验证通过的代码）  
**关联文档**：
- 外部格式映射与完整转换矩阵：[AVATAR_FORMAT_MAPPING.md](file:///K:/UVW/research/AVATAR_FORMAT_MAPPING.md)
- `.uvwa` 文件格式完整规范：[UVWA_FORMAT_SPEC.md](file:///K:/UVW/docs/UVWA_FORMAT_SPEC.md)
- 自动化校验规则设计：[MILESTONE_1B_VALIDATION.md](file:///K:/UVW/research/MILESTONE_1B_VALIDATION.md)

---

## 第一部分：Milestone 1A 现有代码结构性缺口审查

基于已通过测试的 `K:\UVW\source\avatar_core\`（`779 assertions in 6 test cases`），逐项对比未来完整 Avatar 系统需求，识别出以下结构性缺口（无需推翻重来，可通过增量扩展补齐）：

| 现有文件 | 当前实现能力 | 结构性缺口 | 增量演进方向 |
| :--- | :--- | :--- | :--- |
| [HumanoidBone.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/HumanoidBone.hpp) | 仅含 25 个基础/扩展枚举（缺 30 根手指骨、耳/尾/翼及稳定持久化 ID）。 | 1. 枚举值直接从 0 递增，缺乏跨版本稳定整型/字符串 ID；<br>2. 缺少手指 30 骨；<br>3. 无法表达 Core / Extended / Custom 三层归属与能力标记。 | 引入稳定 `uint32_t` BoneID（按区间分段：Core `0x0000–0x00FF`、Extended `0x0100–0x0FFF`、Custom `0x1000+`），补齐 30 指骨与属性元表。 |
| [JointDefinition.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/JointDefinition.hpp) | `name`, `parentIndex`, `localBindTransform`。 | 缺少 `BoneTier`（Core/Extended/Custom）、`HumanoidBoneId`、关节旋转自由度/生理限位（Twist/Swing）、局部参考轴校准信息（Pre-rotation/Offset）。 | 扩展可选元数据结构体 `JointConstraints` 与 `CanonicalTag`，保持核心 POD 结构轻量。 |
| [SkeletonDefinition.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/SkeletonDefinition.hpp) | 线性数组 + `name -> index` 映射。 | 1. `findJoint(string_view)` 构造了临时 `std::string`；<br>2. 不支持 Custom Rig 动态挂载点（Socket/Attachment）与命名空间隔离（防止服装/配饰骨骼重名）。 | 支持透明哈希查找（C++20 `transparent` hasher）及 Custom 骨骼命名空间前缀规则。 |
| [HumanoidMapping.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/HumanoidMapping.hpp) | 固定 `std::array<JointIndex, Count>`。 | 1. 仅支持已知枚举骨，无法记录 **Custom Rig 骨骼** 与 **源格式原始骨骼名/未映射骨骼保留表**；<br>2. 缺少源姿态到 Canonical Bind Pose 的对齐旋转（Pose Alignment Delta）记录，跨格式（如 A-Pose 源资产）会丢失重定向基准。 | 增加 `unmappedJoints`、`customBones` 及每个映射骨的 `sourceToCanonicalRotation` 校准四元数。 |
| [BindPose.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/BindPose.hpp) | 计算 `localTransforms`、`modelMatrices`、`inverseBindMatrices`。 | 1. 仅支持单套静态 BindPose，未区分 **网格蒙皮用 IBM（Skinning IBM）** 与 **动画重定向用 Canonical T-Pose（Canonical Reference Pose）**；<br>2. 缺乏全局尺度校准（单位换算后）。 | 保留 `BindPose` 职责不变，新增 `CanonicalReferencePose` 保存校准后的标准 T-Pose 局部旋转。 |
| [PoseBuffer.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/PoseBuffer.hpp) | FK 级联与 `M_skin = M_model * IBM`。 | 尚未支持分层姿态混合（Layer Blending）、Body Morph 骨骼长度缩放叠加与局部轴向重定向输出。 | 后续以组合方式在 `PoseBuffer` 之上增加 `PoseBlender` 与 `MorphEvaluator`。 |
| [MathTypes.hpp](file:///K:/UVW/source/avatar_core/include/uvw/avatar/MathTypes.hpp) | `QuatXYZW`, `Transform (T*R*S)`。 | 缺少面向序列化/导出层的 `Vec3XYZ`、`Mat4ColMajor` 显式 POD 转换及坐标系右手/左手翻转辅助函数（供外部导入器使用）。 | 增量补充导入器辅助变换函数，不改变现有 `Transform` 语义。 |

---

## 第二部分：Canonical Rig 三层骨架体系设计

**核心原则**：所有外部格式（VRM 0.x/1.0、glTF、SL Bento、SL Classic）在导入阶段统一映射至同一套 UVW 运行时骨架，**绝不为不同格式建立多套独立运行时**。

### 2.1 三层骨架分层与稳定 BoneID 注册表

**核心承诺（BoneID 稳定性与 Custom 扩展规则）**：
- 已发布 `BoneID`（`uint32_t`）**永久稳定**，永不因数组排序、导入顺序、版本升级或修改显示名称而改变；已废弃 `BoneID` 永久封存不复用；新增骨骼仅向后追加新 ID。
- **Custom Rig**：合法区间 `0x1000–0xFFFF`（未来保留 `0x10000+` 32 位扩展）；同 Avatar 内严禁重复 `BoneID` 或 `JointIndex`；多模块/服装扩展建议使用 `<namespace>:<boneName>`（如 `hair:tail_01`、`cloth:tail_01`）避免命名冲突。
- **左右对称边界**：Canonical 标准 T-Pose 定义左右参考对称关系，但**严禁将对称规则误用为实际导入 Avatar 的强制几何约束**（实际资产允许合理左右不对称）。

| 层级 | ID 区间 | 定位 | 约束与可选性 |
| :--- | :--- | :--- | :--- |
| **1. Core Rig** | `0x0001 – 0x00FF` | 基础人体骨骼（**共 22 根**：15 必选 + **7 可选**） | **必选骨（15）**：`Hips(1)`, `Spine(2)`, `Head(6)`, `LeftUpperArm(10)`, `LeftLowerArm(11)`, `LeftHand(12)`, `RightUpperArm(14)`, `RightLowerArm(15)`, `RightHand(16)`, `LeftUpperLeg(18)`, `LeftLowerLeg(19)`, `LeftFoot(20)`, `RightUpperLeg(22)`, `RightLowerLeg(23)`, `RightFoot(24)`。<br>**核心可选（7）**：`Chest(3)`, `UpperChest(4)`, `Neck(5)`, `LeftShoulder(9)`, `RightShoulder(13)`, `LeftToes(21)`, `RightToes(25)`。 |
| **2. Extended Rig** | `0x0100 – 0x0FFF` | 精细交互、30 指骨、面部辅助与奇幻扩展 | **30 根手指骨（连续 ID `0x0100–0x011D`，`0x011E` 起保留）**：左手 15 根 `Left{Thumb,Index,Middle,Ring,Little}{Proximal,Intermediate,Distal}`（`0x0100–0x010E`）；右手 15 根 `Right{Thumb,Index,Middle,Ring,Little}{Proximal,Intermediate,Distal}`（`0x010F–0x011D`）。<br>**面部辅助骨**：`LeftEye(0x0200)`, `RightEye(0x0201)`, `Jaw(0x0202)`, `Tongue(0x0203)`。<br>**奇幻/非人扩展**：`LeftEar(0x0300)`, `RightEar(0x0301)`, `Tail1..5(0x0310..0x0314)`, `LeftWing1..4(0x0320..0x0323)`, `RightWing1..4(0x0324..0x0327)`。 |
| **3. Custom Rig** | `0x1000 – 0xFFFF` | 用户与游戏创作者自定义骨骼 | 挂接在任意 Core/Extended 骨骼之下（如物理链 `Hair_*`、`Skirt_*`、武器挂点 `Weapon_*`）。必须声明 `parentStableId`（或父节点名称）及用途标签（`Spring` / `Socket` / `CustomAnim`）。 |

#### 骨骼能力声明（`RigCapabilities`）与兼容性规则
- `hasCoreComplete`（15 必选骨齐全，**加载阻断门禁**）、`hasUpperChest`、`hasNeck`、`hasShoulders`、`hasToes`、`hasLeftFingers`、`hasRightFingers`、`hasEyes`、`hasJaw`、`hasSpringBones`、`hasCustomBones`。
- **兼容性原则**：Extended Rig 任意/全部缺失时，运行时**必须正常加载**，仅关闭对应精细驱动（如无手指骨时手部保持整体抓握，无胸骨时 Spine 直接连 Head），绝不因兼容旧资产（如 SL Classic 21 骨）而削减未来扩展能力。

### 2.2 运行时三骨架分层与 `Neck` 缺失处理规范

必须严格区分以下三个概念，严禁混为一谈：
1. **Canonical Semantic Rig（规范语义骨架）**：平台统一的逻辑骨架视图（用于动画重定向、IK 求解、Head Tracking 与行为驱动）。
2. **Actual Deform Skeleton（实际变形骨架）**：网格顶点权重实际绑定的运行时骨骼树（用于 FK 与 `M_skin` 蒙皮矩阵计算）；**绝不因缺失可选骨而强行篡改原始网格或骨骼树**。
3. **Source Skeleton（源资产骨架）**：导入前外部格式（VRM/glTF/Bento）的原始节点树，保留于 `sourceProvenance` / `unmappedData`。

#### 缺失物理 `Neck` 骨骼时的标准处理（保持 15 根必选骨基线）
1. **Neck 语义锚点（位置、旋转与枢轴）**：
   - **枢轴与语义位置**：虚拟 `Neck` 节点位于 `Head` 局部原点（即 `Head` 关节枢轴处，`offset = (0, 0, 0)`），不分配实际 `JointIndex`，不生成 `IBM`，不参与顶点蒙皮。
   - **语义旋转**：虚拟 `Neck` 在静态 Bind Pose 下语义局部旋转为单位四元数 $(0,0,0,1)$。
2. **Head 位置补偿原则**：
   - **严禁修改原始网格顶点或篡改 `Head` 实际局部绑定位置**；`Head` 保持源模型原有的骨骼长度与父级偏移（直接挂接于实际最上层脊柱节点 `UpperChest`/`Chest`/`Spine`）。
   - 若动画重定向需要颈部长度参考，仅在**语义层**使用 `Head` 与脊柱顶端的几何距离作为等效颈长，不向蒙皮骨骼注入额外虚拟位移。
3. **动画重定向时的旋转与位移处理**：
   - 当源动画同时包含 `Neck` 与 `Head` 旋转 $(R_{\text{neck}}, R_{\text{head}})$ 时，将二者合成后作用于实际 `Head` 骨骼：
     $$R_{\text{head,deform}} = \text{clampAngle}(R_{\text{neck}} \cdot R_{\text{head}})$$
   - `Neck` 上的微调平移（若有）默认忽略；仅当源/目标骨架均启用根部/脊柱伸缩重定向时，才按比例折算进 `Head` 局部平移。
4. **IK 降级策略（仅规范定义）**：
   - UpperBody / Head-LookAt IK 链自动跳过虚拟 `Neck`，从实际 `Head` 直接连接至实际脊柱父骨骼（`UpperChest` / `Chest` / `Spine`），并将原分配给 `Neck` 的转动权重（约 35%–40%）按阻尼系数回退给 `Head`（主）与 `UpperChest/Spine`（辅）。
5. **语义变换 vs 实际蒙皮变换**：
   - **语义变换（Semantic Transform）**：存在于 `Canonical Semantic Rig` 中，供逻辑层、Gaze、Head Tracking 与动画图查询（可查询虚拟 `Neck` 姿态）。
   - **实际蒙皮变换（Actual Skinning Transform）**：存在于 `PoseBuffer` 与 `Actual Deform Skeleton` 中，仅包含真实存在的 `JointIndex`，保证 $M_{\text{skin}} = M_{\text{model}} \cdot \text{IBM}$ 与顶点权重严格对应。
6. **仅能近似保持动画效果的边界场景**：
   - 源动画中 `Neck` 与 `Head` 存在大幅**反向扭转**（如颈部前倾同时头部后仰）或颈部专有伸长动画时，由于缺失物理颈部关节自由度，合成后的单关节旋转**只能近似保持头部最终朝向，无法还原颈部中段的 S 形曲率**。

---

## 纠错与验证记录（Milestone 1B 冻结前核验）

- **纠错 1**：Core Rig 可选骨骼清单实为 **7 根**（原误写为 6 根），总计 **22 根**（15 必选 + 7 可选）。
- **纠错 2**：Extended Rig 30 根手指骨连续 ID 修正为 **`0x0100–0x011D`**（原误写到 `0x011E` 且跳过 `0x010F`），`0x011E` 及以后保留。
- **纠错 3**：通过 [verify_coord_transforms.py](file:///K:/UVW/tests/verify_coord_transforms.py) 实测验证 VRM 0.x 与 SL Bento 坐标转换矩阵与 XYZW 四元数一致性，修正 SL Bento 四元数为 `(-0.5, -0.5, -0.5, 0.5)`。
- **质量审查（1C-0.1）**：区分外部映射（`rig_mapping` 允许显式 `approximate + mergePolicy` 多对一动画合并，禁止 1 对多）与 Runtime 拓扑要求（输入图允许乱序无环树/多根，Runtime 强制 `parentIndex < index`），13/13 自动化测试通过。

### 2.2 标准父子层级（Core + 主要 Extended）
```text
Root (Model Origin 0,0,0)
 └── Hips (1)
      ├── Spine (2)
      │    └── [Chest (3)] -> [UpperChest (4)]
      │         ├── [Neck (5)] -> Head (6) [-> LeftEye, RightEye, Jaw, Tongue]
      │         ├── [LeftShoulder (9)] -> LeftUpperArm (10) -> LeftLowerArm (11) -> LeftHand (12) [-> 15 Finger Bones]
      │         └── [RightShoulder (13)] -> RightUpperArm (14) -> RightLowerArm (15) -> RightHand (16) [-> 15 Finger Bones]
      ├── LeftUpperLeg (18) -> LeftLowerLeg (19) -> LeftFoot (20) [-> LeftToes (21)]
      └── RightUpperLeg (22) -> RightLowerLeg (23) -> RightFoot (24) [-> RightToes (25)]
```
*(方括号 `[]` 为可选骨；若缺失可选骨，IK 与 Retargeting 自动跳过并沿父级链路连接)*

### 2.3 坐标系、局部轴向、默认姿态与 Bind Pose

#### 三重映射架构（Semantic vs Animation Retarget vs Deformation）
严禁将以下三类映射强行混用同一套 1:1 规则：
1. **Semantic Mapping（骨骼语义映射）**：将骨骼绑定至平台逻辑身份（如 `Head`, `LeftHand`），供 IK 末端、Gaze、UI 挂点查询。支持 **1:1**，**禁止 1:N**；缺失可选骨（如 `Neck`）时使用虚拟语义锚点。
2. **Animation Retarget Mapping（动画重定向映射）**：将源动画轨道（BVH/VRM/Bento）转换到目标骨架动作。
   - **1:1**：标准对应骨直接旋转重定向；
   - **N:1 合并映射（多骨骼动画合并）**：如将源 `Neck` + `Head` 合并至缺失 Neck 的目标 `Head`，或将 `Chest` + `UpperChest` 合并至 `Chest`（需显式 `approximate + mergePolicy`）；**禁止**在无合并策略时静默覆盖；
   - **1:N 分配映射（如 Twist 骨骼分配）**：允许将单个前臂旋转按权重分配给 `LowerArm`（主体）与 `LowerArmTwist`（30%–70% 扭转），**禁止**将单个物理关节同时声明为两个不同的 Core 语义骨；
   - **近似/有损映射**：如 SL Bento `mFace*` 骨骼转 BlendShape 权重。
3. **Deformation Mapping（蒙皮变形骨骼映射）**：网格顶点 `JOINTS_0`/`WEIGHTS_0` 绑定的实际变形骨骼索引与 `IBM`。严格 **1:1** 对应 `Actual Deform Skeleton` 中的 `JointIndex`，**未映射骨骼**（如 Twist/装饰骨）在变形层必须保留并透传 FK，绝不丢弃。

#### Bind Pose vs CanonicalReferencePose 严格区分
- **`BindPose`（蒙皮绑定姿态）**：保存网格绑定时刻的局部变换与逆绑定矩阵 $\text{IBM}[i] = (M_{\text{bind\_model}}[i])^{-1}$，**仅用于蒙皮矩阵计算**（$M_{\text{skin}} = M_{\text{model}} \cdot \text{IBM}$），忠实保留源资产自带的 A-Pose 等原始蒙皮基准。
- **`CanonicalReferencePose`（标准参考姿态）**：标准 T-Pose 基准（右手系 `+Y` 上、`+Z` 前、`+X` 左、左右对称），保存 `LocalReferenceTransform`、`ModelReferenceTransform`、骨骼参考方向与左右对称配对，**仅用于骨骼语义、动画重定向与骨架校准**。

1. **全局/模型空间**：右手坐标系，`+Y` 向上，`+Z` 朝前（Avatar 正面），`+X` 为 Avatar 左侧（`-X` 为右侧），单位米（m），角度弧度（rad），Root 原点位于地面脚底中心 `(0, 0, 0)`。
2. **局部坐标系与关节轴向（Canonical T-Pose 下）**：
   - 躯干/头颈（`Hips`→`Head`）：局部 `+Y` 沿骨骼指向上方，`+Z` 朝前，`+X` 朝左；
   - 左臂（`LeftUpperArm`→`LeftHand`）：骨骼沿局部 `+X` 水平伸展，`+Y` 朝上，`+Z` 朝前；
   - 右臂（`RightUpperArm`→`RightHand`）：骨骼沿局部 `-X` 水平伸展，`+Y` 朝上，`+Z` 朝前；
   - 双腿（`UpperLeg`→`Foot`）：骨骼沿局部 `-Y` 垂直向下，`+Z` 朝前，`+X` 朝左；
   - 旋转方向：严格遵循围绕局部正轴的**右手定则**。
3. **默认姿态（Default Pose）vs Bind Pose**：
   - **Skinning Bind Pose**：保留网格蒙皮时对应的 `localBindTransform` 与 `IBM`（支持导入源模型自带的 A-Pose 蒙皮，不强行破坏蒙皮顶点）。
   - **Canonical Reference Pose**：标准 T-Pose；导入器计算每个映射骨骼从源姿态到标准 T-Pose 的校准旋转 $\Delta R_{\text{align}}$，使所有动画与 IK 均在统一的 Canonical T-Pose 空间求解，再反算回目标骨骼局部空间。

### 2.4 版本兼容与自定义扩展规则
- **版本兼容**：Schema 采用 `SemVer`（`major.minor.patch`）。`Core Rig` 与 `Extended Rig` 已分配的 `uint32_t` ID **永久不可复用或更改语义**；新增标准骨仅能追加新 ID；旧资产缺失新增可选骨时运行时自动降级忽略。
- **自定义扩展**：`Custom Rig` 骨骼在序列化时必须携带 `parentStableId`（或父节点名称）与 `role`（`spring` / `socket` / `custom_anim`），核心 FK/蒙皮管线无条件透传其变换，不参与通用人形重定向。

---

## 第三部分：真实外部格式映射矩阵

| 源格式 | 源坐标系与特性 | 直接映射（Direct） | 需坐标/姿态转换（Converted） | 近似映射（Approximate） | 无法直接映射（Unmappable） | 必须保留的原始数据 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **VRM 1.0** (`VRMC_vrm`) | 右手系 Y-Up，**+Z 朝前**（与 UVW 一致），规范 T-Pose，55 骨标准 Humanoid。 | Core 21 骨、30 指骨、EyeL/R、Jaw；`VRMC_springBone` 映射至 Custom(`spring`)。 | 仅当源局部轴向非正交或非单位缩放时做 Bind 校准。 | `MToon` 专有轮廓线/边缘光参数近似映射至平台 PBR/Toon 材质。 | 自定义脚本扩展字段（非标准 glTF 扩展）。 | 原始 `VRMC_vrm` 元数据（作者/许可协议 `licenseUrl`/允许商用/暴力色情分级标志）、`FirstPerson` 网格标记。 |
| **VRM 0.x** (`VRM`) | 右手系 Y-Up，但**正面朝 -Z**（面向 Unity 相机）！ | Humanoid 骨骼名称与层级关系。 | **必须绕 Y 轴旋转 180°**（将 `-Z` 前向转为 UVW `+Z` 前向），并重算局部绑定旋转与 IBM。 | VRM 0.x `BlendShapePreset`（如 `Joy`/`Fun`）映射至 UVW `happy`/`relaxed`；旧版 `secondaryAnimation` 转 `SpringBone`。 | 旧版 Unity 特定 Shader 自定义属性。 | `VRM.meta` 版权与使用权限、`blendShapeMaster` 原始绑定表。 |
| **glTF 2.0 Skin** | 右手系 Y-Up，单位米，无强制前向与统一命名。 | 标准 `skin.joints` 树、父子层级、`inverseBindMatrices`（与 UVW 列主序一致）。 | 若源模型朝 `-Z` 或为 A-Pose，需检测前向并计算 $\Delta R_{\text{align}}$ 对齐至 Canonical T-Pose；非米单位缩放至米。 | 基于骨骼名称字典（Mixamo/UE/Rigify）启发式匹配 HumanoidBone。 | 无明确语义的辅助控制骨/IK 控制器（归入 Custom 或透传）。 | 原始 `node` 名称、原始 `IBM`（用于无损蒙皮）。 |
| **SL Bento** | **Z-Up**，X 朝前（典型 SL 面向 `+X`），130+ 骨骼（含 `mFace*`、`mWing*`、`mTail*`、`mHindLimb*`）。 | 躯干、四肢、手指（`mHand*`）通过 `bento_to_canonical.json` 映射到 Core/Extended；`mWing*`/`mTail*` 进 Extended。 | **Z-Up → Y-Up** 坐标系旋转（绕 X 轴 `-90°` + 朝向旋转至 `+Z`），并统一局部轴向。 | `mFace*` 骨骼动画（如 `mFaceLip*`）近似转换为 UVW `BlendShape` 权重或叠加层；`mHindLimb*` 归入扩展/自定义。 | SL 专有 `Attachment Point` 挂点逻辑（如 HUD 挂点）、LSL 脚本绑定。 | 原始 Bento 骨骼名、Slider 骨骼偏置数据（`bone_offset`）。 |
| **SL Classic Avatar** | Z-Up，约 26 根基础骨（`mPelvis`..`mToeRight`），固定网格 + 20+ 形体滑块 + 烘焙多层贴图。 | 21 根基础人体骨直接映射到 Core Rig（无手指骨、无面部骨）。 | **Z-Up → Y-Up** 与朝向转换。 | 经典体型滑块（Height/Torso/Arms）映射为 UVW `BodyMorph` 参数；经典表情贴图/形变转基础 Blendshape。 | SL 系统级 Baked Texture 烘焙管线与旧版 Alpha 通道约定。 | 经典 XML Shape 参数表、历史 UUID 资产引用。 |

---

## 第四部分：`.uvwa`（Universal Avatar）主数据结构设计

> **说明**：注意到您的消息在第四部分 `- Skin Weights` 处被截断，以下已为您完整补全 `.uvwa` 核心主结构各模块（含 `Identity`、`Canonical Rig`、`Geometry`、`Skin Weights` 及后续必需的 `BlendShapes`、`Materials/USUV`、`Morphs`、`Physics/Attachments`、`Metadata`）。

```text
UVWAvatarAsset (.uvwa = manifest.json + binary buffers / .glb)
├── 1. Identity & Compliance
│   ├── avatarUuid          (UUIDv4 / Content-Addressed Hash)
│   ├── schemaVersion       ("1.0.0")
│   ├── displayName, author, licenseInfo (继承自 VRM/用户授权合规字段)
│   └── sourceOrigin        (native | vrm1 | vrm0 | gltf | bento | classic)
│
├── 2. Canonical Rig & Mapping
│   ├── skeleton            (SkeletonDefinition: Core + Extended + Custom 拓扑)
│   ├── mapping             (HumanoidMapping + CustomBones + UnmappedPreserved)
│   ├── bindPose            (Skinning BindPose + InverseBindMatrices[mat4])
│   └── canonicalRefPose    (Canonical T-Pose 校准旋转 delta)
│
├── 3. Geometry (Mesh & LODs)
│   ├── lodLevels[]         (LOD0..LOD3 网格引用)
│   ├── primitives[]        (Positions[vec3], Normals[vec3], Tangents[vec4], UV0, UV1_USUV)
│   └── firstPersonFlags[]  (Head/Hair 第一人称视角剔除掩码)
│
├── 4. Skin Weights
│   ├── influenceCount      (4 或 8 骨骼影响上限)
│   ├── jointIndices[]      (uint16[4/8] 指向 SkeletonDefinition 索引)
│   └── jointWeights[]      (float[4/8] 归一化权重，和为 1.0)
│
├── 5. BlendShapes & Facial Expressions
│   ├── morphTargets[]      (deltaPos, deltaNormal, deltaTangent; ARKit 52 命名规范)
│   └── expressionPresets[] (VRM Expressions / 情绪预设 -> 加权 Blendshape 组合)
│
├── 6. Body & Face Morph Parameters
│   ├── bodySliders[]       (骨骼缩放/偏移曲线 + 体型 Morph 驱动权重)
│   └── faceSliders[]       (静态捏脸基准 Morph，与表情动画正交叠加)
│
├── 7. Materials & USUV Skin Layers
│   ├── materials[]         (PBR / Toon 参数表)
│   ├── usuvLayout          (标准头模 UV 语义分区与皮肤合成层：底色/妆容/纹身)
│   └── clothingMaskSlots[] (多层穿戴 Alpha 遮罩与网格隐藏组)
│
└── 8. Secondary Physics & Attachments
    ├── springChains[]      (头发/裙摆/饰品物理链参数)
    └── attachmentSockets[] (手部/背部/头部规范挂点局部变换)
```

---

### 下一步确认

1. 您的上一条指令在 **第四部分 `- Skin Weights`** 处发生了截断，请确认是否还有补充要求（例如第五部分或具体的 Milestone 1B 编码任务）？
2. 若以上 **Milestone 1B 架构与规范** 审阅通过，请指示下一步是进入 **Milestone 1B 增量编码实现**（扩展 `HumanoidBone` 稳定 ID + 30 指骨 + `BoneTier` + `CanonicalReferencePose` + 映射表/单元测试），还是先补充/调整上述规格？
