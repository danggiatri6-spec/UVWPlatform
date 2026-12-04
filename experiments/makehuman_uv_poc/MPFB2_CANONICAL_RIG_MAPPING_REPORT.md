# Stage G-2: MPFB2 53 骨 Game Engine Rig 与 UVW Canonical Rig 映射报告 (`MPFB2_CANONICAL_RIG_MAPPING_REPORT.md`)

- **提取脚本**：`scripts/stage_g2_rig_mapping.py`（数据：`stage_g2_mpfb_53bones.json`）
- **运行时验证**：`J:\uvw_tools\pr9_audit_harness\g2_mpfb_runtime_test.cpp`（链接 `uvw_avatar_core` / `uvw_avatar_asset` / `uvw_avatar_runtime` / `uvw_avatar_import`，使用真实 CMU `01_01.bvh` 驱动）
- **约束遵守**：未修改或替换 UVW Canonical Rig。

---

## 一、53 骨映射总览与关键结构特征

- **Root Bone**：`0: Root`（`parent = None`，`weighted_vertex_count = 0`，`segment_length = 0.0267 m`）为骨架根锚点；**`1: pelvis`**（`parent = Root`，`weighted_vertex_count = 2,322`）对应 `CanonicalBones::Hips`。
- **Twist Bone**：MPFB2 `game_engine` 53 骨 Rig **不含** 前臂/上臂/大腿 Twist 辅助骨骼（`0` 个）；UVW 64 骨 Canonical Rig 中的 6 个可选 Twist 槽位在本骨架中保持未绑定。
- **Bone Axis**：Blender Armature 中所有骨骼局部主轴为 `+Y`，`pelvis` 至 `spine_01`、`clavicle` 至 `upperarm` 存在非单位 Rest Rotation（如 `pelvis` `rest_local_rotation_wxyz = [0.84763, 0.53059, 0, 0]`，`spine_01` `[0.94241, 0.33446, 0, 0]`）。

---

## 二、完整 53 骨对照映射表

| MPFB2 # | MPFB2 Bone Name | Parent | Segment Length (m) | 加权顶点数 | UVW Canonical BoneID |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0` | `Root` | `None` | `0.0267` | `0` | *（骨架根锚点 / 非变形根）* |
| `1` | `pelvis` | `Root` | `0.0883` | `2,322` | `Hips` |
| `2` | `spine_01` | `pelvis` | `0.0681` | `1,755` | `Spine` |
| `3` | `spine_02` | `spine_01` | `0.0753` | `1,716` | `Chest` |
| `4` | `spine_03` | `spine_02` | `0.1444` | `2,891` | `UpperChest` |
| `5`, `24` | `clavicle_l` / `clavicle_r` | `spine_03` | `0.1490` | `856` / `826` | `LeftShoulder` / `RightShoulder` |
| `6`, `25` | `upperarm_l` / `upperarm_r` | `clavicle_l/r` | `0.2420` | `1,096` / `1,076` | `LeftUpperArm` / `RightUpperArm` |
| `7`, `26` | `lowerarm_l` / `lowerarm_r` | `upperarm_l/r` | `0.2385` | `566` / `570` | `LeftLowerArm` / `RightLowerArm` |
| `8`, `27` | `hand_l` / `hand_r` | `lowerarm_l/r` | `0.0322` | `592` / `595` | `LeftHand` / `RightHand` |
| `9–11`, `28–30` | `index_01..03_l/r` | `hand_l/r` 链 | `0.0231–0.0270` | `165–218` | `LeftIndexProximal..Distal` / `RightIndex...` |
| `12–14`, `31–33` | `middle_01..03_l/r` | `hand_l/r` 链 | `0.0270–0.0338` | `166–246` | `LeftMiddleProximal..Distal` / `RightMiddle...` |
| `15–17`, `34–36` | `pinky_01..03_l/r` | `hand_l/r` 链 | `0.0156–0.0213` | `209–252` | `LeftLittleProximal..Distal` / `RightLittle...` |
| `18–20`, `37–39` | `ring_01..03_l/r` | `hand_l/r` 链 | `0.0248–0.0297` | `161–245` | `LeftRingProximal..Distal` / `RightRing...` |
| `21–23`, `40–42` | `thumb_01..03_l/r` | `hand_l/r` 链 | `0.0280–0.0362` | `115–193` | `LeftThumbProximal..Distal` / `RightThumb...` |
| `43` | `neck_01` | `spine_03` | `0.1082` | `1,160` | `Neck` |
| `44` | `head` | `neck_01` | `0.1481` | `5,757` | `Head` |
| `45`, `49` | `thigh_l` / `thigh_r` | `pelvis` | `0.3947` | `1,520` / `1,519` | `LeftUpperLeg` / `RightUpperLeg` |
| `46`, `50` | `calf_l` / `calf_r` | `thigh_l/r` | `0.4073` | `1,018` / `1,015` | `LeftLowerLeg` / `RightLowerLeg` |
| `47`, `51` | `foot_l` / `foot_r` | `calf_l/r` | `0.1316` | `840` / `714` | `LeftFoot` / `RightFoot` |
| `48`, `52` | `ball_l` / `ball_r` | `foot_l/r` | `0.0662` | `1,064` / `1,064` | `LeftToes` / `RightToes` |

---

## 三、UVW Runtime 驱动实测结果

- 在外部 C++20 Harness（`g2_mpfb_runtime_test.exe`）中以 MPFB2 `game_engine` 骨骼层级与非单位 Rest Rotation 构建 `AvatarAsset`，导入 CMU `01_01.bvh` 并经 `AnimationRetargeter` → `AnimationGraphPlayer` 连续更新 `60` 帧：
  - 输出：`MPFB2_RUNTIME_DRIVE_OK joints=23 retarget_tracks=18 skin_matrices=23 all_finite=1`（全部 FK 与蒙皮矩阵有限、无 NaN/Inf）。
- **已记录限制**：当前 `GlbImporter` 未内置 MPFB2 `pelvis`/`upperarm_l` 等骨骼别名映射，直接读取 MPFB2 导出的 `.glb` 会被 `IMP-VAL-ERR` 拒绝（见 PR #9 审计报告 `DEF-01`）。
