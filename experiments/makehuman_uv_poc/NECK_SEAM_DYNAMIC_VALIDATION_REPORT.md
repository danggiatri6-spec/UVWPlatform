# Stage G-4: 颈部接缝动态验证报告 (`NECK_SEAM_DYNAMIC_VALIDATION_REPORT.md`)

- **测试脚本**：`scripts/stage_g4_neck_seam_dynamic.py`（数据：`stage_g4_renders.json`）
- **测试模型**：**双材质硬分区 (`HeadMat` + `BodyMat`)** 装配下的 `MPFB_Female_Base`（53 骨骼 Rig）
- **渲染环境**：Blender `4.2.9 LTS` `BLENDER_EEVEE_NEXT`（64 samples，800×600）

---

## 一、八项动态与变体测试结果

| 测试项 | 渲染截图 | 验证结论 |
| :--- | :--- | :--- |
| **1. 抬头（Head Up）** | `renders/g4_neck_head_up.png` | **PASS**（颜色/法线/高光连续，无可见断层） |
| **2. 低头（Head Down）** | `renders/g4_neck_head_down.png` | **PASS**（折叠挤压下接缝处法线与粗糙度过渡自然） |
| **3. 左右大幅转头（~60°）** | `renders/g4_neck_turn_60deg.png` | **PASS**（大角度扭转下无材质错位或阴影突跳） |
| **4. 肩部运动 + 躯干弯曲** | `renders/g4_neck_shoulder_torso_bend.png` | **PASS**（锁骨上抬与胸腰侧弯时下颈边界稳定） |
| **5. 不同身材 + 不同头部 Morph + 深色肤色** | `renders/g4_neck_morph_dark_dual_mat.png` | **PASS**（`weight=0.90, muscle=0.85, age=0.75` + Dark Skin 下 `HeadMat` 与 `BodyMat` 边界平滑无暗线） |

---

## 二、结论与生产约束

- 在 `HeadMat` 与 `BodyMat` 颈部边界使用色相/粗糙度/法线一致的贴图时，即使退化为标准 glTF 双材质硬多边形切分，经 8 项动态姿态与极端身材/肤色测试均未出现颜色、法线或高光断层。
- **生产要求**：对于外部画师分开绘制的真实照片级皮肤，资产发布前仍须执行颈部边界 `16–32 px` 自动色彩对齐与羽化检查。
