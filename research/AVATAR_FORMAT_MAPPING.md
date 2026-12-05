# 外部 Avatar 格式映射与坐标转换研究 (`AVATAR_FORMAT_MAPPING.md`)

**状态**：Milestone 1B 规范核验研究文档  
**目标基准**：UVW Canonical Coordinate System（右手系、`+Y` 向上、`+Z` 前方、`+X` 左侧、单位米、角度弧度、列主序 `mat4`、列向量右乘 $v' = M \cdot v$、`Local = T * R * S`）。

---

## 1. 官方规范依据与版本基准

| 外部格式 | 引用官方规范与版本 | 原生坐标系 | 原生朝向 | 单位 |
| :--- | :--- | :--- | :--- | :--- |
| **VRM 0.x** | VRM 0.x Specification (`VRM` glTF 2.0 扩展，v0.x) | 右手系 `+Y` Up | **正面朝 `-Z`**，左侧为 `-X` | 米 (m) |
| **VRM 1.0** | VRM 1.0 Specification (`VRMC_vrm-1.0`, `VRMC_springBone-1.0`, `VRMC_materials_mtoon-1.0`) | 右手系 `+Y` Up | **正面朝 `+Z`**，左侧为 `+X` | 米 (m) |
| **glTF 2.0 Skin** | Khronos glTF 2.0 Specification (Section 3.2 Coordinate System & 3.7.3 Skins) | 右手系 `+Y` Up | 规范建议 `+Z` 前（实际资产可能朝 `-Z` 或 A-Pose） | 米 (m) |
| **SL Bento** | Second Life `avatar_skeleton.xml` (Project Bento) | 右手系 **`+Z` Up** | **正面朝 `+X`**，左侧为 `+Y` | 米 (m) |
| **SL Classic Avatar** | Second Life Legacy `avatar_skeleton.xml` (26 骨基础体系) | 右手系 **`+Z` Up** | **正面朝 `+X`**，左侧为 `+Y` | 米 (m) |

---

## 2. 完整 4×4 坐标转换矩阵与作用范围

设源坐标系到 UVW 目标坐标系的列主序 $4 \times 4$ 刚体基底变换矩阵为 $C$（均满足 $\det(C) = +1$，为纯旋转变换，保持右手系手性不变）。

### 2.1 VRM 0.x $\to$ UVW（绕 `+Y` 轴旋转 $180^\circ$）
$$C_{\text{VRM0}\to\text{UVW}} = R_y(\pi) = \begin{bmatrix} -1 & 0 & 0 & 0 \\ 0 & 1 & 0 & 0 \\ 0 & 0 & -1 & 0 \\ 0 & 0 & 0 & 1 \end{bmatrix}, \quad q_{C} = (x=0, y=1, z=0, w=0)$$

### 2.2 VRM 1.0 / 标准 `+Z` 前向 glTF 2.0 $\to$ UVW
$$C_{\text{VRM1}\to\text{UVW}} = I_4$$
*(注：若 glTF 2.0 资产实测朝向 `-Z`，则同样应用 $C = R_y(\pi)$；若非米单位则附加均匀缩放 $S_u$。)*

### 2.3 Second Life Bento / Classic $\to$ UVW（`+X` 前、`+Y` 左、`+Z` 上 $\to$ `+Z` 前、`+X` 左、`+Y` 上）
源基向量映射：$\hat{x}_{\text{sl}} \mapsto \hat{z}_{\text{uvw}}$，$\hat{y}_{\text{sl}} \mapsto \hat{x}_{\text{uvw}}$，$\hat{z}_{\text{sl}} \mapsto \hat{y}_{\text{uvw}}$：
$$C_{\text{SL}\to\text{UVW}} = \begin{bmatrix} 0 & 1 & 0 & 0 \\ 0 & 0 & 1 & 0 \\ 1 & 0 & 0 & 0 \\ 0 & 0 & 0 & 1 \end{bmatrix}, \quad q_{C} = \left(x=-0.5, y=-0.5, z=-0.5, w=+0.5\right)$$
*(注：早先草稿中曾误记为 `(+0.5, +0.5, +0.5, +0.5)`，经 Python 数学验证程序 `tests/verify_coord_transforms.py` 实测，该四元数对应转置矩阵 $C^T$，现已纠正为 XYZW 顺序 `(-0.5, -0.5, -0.5, 0.5)`。)*

### 2.4 转换矩阵作用的数据对象（必须逐项执行）

| 数据项 | 转换公式 | 说明 |
| :--- | :--- | :--- |
| **网格顶点位置 $p$** | $p_{\text{uvw}} = C \cdot p_{\text{src}}$ | 直接左乘转换矩阵。 |
| **法线 $n$ / 切线 $t$** | $n_{\text{uvw}} = C_{3\times3} \cdot n_{\text{src}}$，$t_{\text{uvw}}.xyz = C_{3\times3} \cdot t_{\text{src}}.xyz$ | 因 $\det(C)=+1$，切线副法线手性符号 $t.w$ 保持不变。 |
| **Bind Pose 局部矩阵** | $M_{\text{local,uvw}}[i] = C \cdot M_{\text{local,src}}[i] \cdot C^{-1}$ | 全骨架统一基底相似变换，保持父子连乘一致性。 |
| **Inverse Bind Matrix** | $\text{IBM}_{\text{uvw}}[i] = C \cdot \text{IBM}_{\text{src}}[i] \cdot C^{-1}$ | 验证：$M_{\text{uvw}} \cdot \text{IBM}_{\text{uvw}} \cdot (C p) = C (M_{\text{src}} \cdot \text{IBM}_{\text{src}} \cdot p)$。 |
| **动画平移与旋转** | $T_{\text{uvw}} = C_{3\times3} \cdot T_{\text{src}}$；$q_{\text{uvw}} = q_C \cdot q_{\text{src}} \cdot q_C^{-1}$ | 等价于将旋转轴向量左乘 $C_{3\times3}$，$w$ 分量不变。 |
| **Skin Weights** | **不转换（直接保留）** | 骨骼索引（拓扑映射）与标量权重（和为 1.0）与坐标系无关。 |

---

## 3. 五类格式详细映射矩阵

| 源格式 | 直接映射（Direct） | 坐标/姿态转换（Converted） | 近似/有损映射（Approximate / Lossy） | 无法映射（Unmappable） | 必须保留的原始数据（Provenance & Unmapped） |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **VRM 1.0** | 15 必选 + 7 核心可选 + 30 指骨 + Eye/Jaw；`VRMC_springBone` $\to$ Custom(`spring`) | 仅在源局部骨轴非标准或非单位缩放时记录 $\Delta R_{\text{align}}$ | `VRMC_materials_mtoon` 专有轮廓线/MatCap 近似至 UVW PBR/Toon | 非标准第三方私有 glTF 扩展脚本 | `VRMC_vrm.meta`（作者、许可 URL、商用/年龄分级）、`FirstPerson` 掩码、原始 JSON 扩展块 |
| **VRM 0.x** | 17 必选（含 `chest`, `neck`）+ 可选肩/趾/眼/指骨 | 全资产应用 $C_{\text{VRM0}\to\text{UVW}} = R_y(\pi)$ | `BlendShapePreset`（`Joy`/`Fun`/`Sorrow`）$\to$ `happy`/`relaxed`/`sad`；`secondaryAnimation` $\to$ SpringBone | Unity 旧版专有 Shader 属性 | `VRM.meta` 权限字段、`blendShapeMaster` 原始绑定表 |
| **glTF 2.0 Skin** | `skin.joints` 树、父子索引、`weights` | 检测朝向（`+Z` 或 `-Z`）与 A-Pose $\to$ 计算 $\Delta R_{\text{align}}$ | 基于名称字典启发式匹配 HumanoidBone | 无语义的绑定辅助骨/IK 控制柄（归入 Custom 或透传） | 原始 `node` 名称、原始 `IBM`、未映射骨骼列表 |
| **SL Bento** | 躯干/四肢/`mHand*` 30 指骨 $\to$ Core+Extended；`mWing*`/`mTail*` $\to$ Extended | 全资产应用 $C_{\text{SL}\to\text{UVW}}$ + 局部骨轴对齐 $\Delta R_{\text{align}}$ | **`mFace*` 面部骨骼动画**有损/近似转为 `BlendShape` 或面部叠加层；`mHindLimb*` 归入 Extended/Custom | SL 专有 Attachment Point 枚举语义（如 HUD 挂点）、LSL 脚本事件 | 原始 Bento 骨骼名、Slider `bone_offset`、原始未映射面部/附着骨骼动画轨道 |
| **SL Classic** | 21 基础人体骨（`mPelvis`..`mToeRight`）$\to$ Core Rig（无指骨/面部骨） | 全资产应用 $C_{\text{SL}\to\text{UVW}}$ | 经典形体滑块（Shape Sliders）有损映射为 `BodyMorph` 参数 | SL 服务端 Baked Texture 烘焙管线与旧 Alpha 约定 | 经典 XML Shape 参数表、历史 UUID 引用 |

---

## 4. 纠错原因与数学验证程序实测结果

- **验证脚本**：[verify_coord_transforms.py](file:///K:/UVW/tests/verify_coord_transforms.py)（Python 3.12.8 实测通过）。
- **纠错说明**：
  1. 纠正 SL Bento 转换四元数为 XYZW `(-0.5, -0.5, -0.5, +0.5)`；原 `(+0.5, +0.5, +0.5, +0.5)` 实测生成 $C^T$（`R(q) == C3: False`）。
  2. 纠正 VRM 1.0 / Core Rig 可选骨数量为 **7 根**（非 6 根）。
- **实测结果**：VRM 0.x `q_xyzw=(0,1,0,0)` 与 SL Bento `q_xyzw=(-0.5,-0.5,-0.5,0.5)` 均满足 `det(C)=1.0`、`C^T*C == I3`、`C*C_inv == I4`、`R(q) == C3: True`，且基向量、点、方向、法线及切线 `w` 符号转换完全一致。
