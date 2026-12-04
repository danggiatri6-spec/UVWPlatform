# UVW Motion Compatibility 规范 (`UVW_MOTION_COMPATIBILITY_SPEC.md`)

- **状态**：Milestone B 架构规范
- **核心原则**：BVH、SL `.anim`、MPFB2 与 HiFi/Overte FBX 均为**外部兼容输入/输出格式**，统一先转换至 `Motion IR`（并保留来源与许可证元数据），绝不污染 UVW 原生运行时。

---

## 一、BVH 导入与导出规范

1. **导入（BVH → `SourceSkeletonProfile` → `Motion IR`）**：
   - 解析 `HIERARCHY`、`ROOT`、`JOINT`、`OFFSET`、`CHANNELS`（严格按声明顺序右乘合成 Euler 旋转）、`End Site`、`MOTION`；
   - 经 `CanonicalBoneMapper`（去前缀 + 确定性别名表 + 手动覆盖）映射至 `BoneID`，未知辅助骨发射 `MOT-COMPAT-BVH-UNMAPPED`；
   - `referencePose` 默认 `FirstKeyDelta`（配合 `RestPose` 校准器消除源/目标 T-Pose vs A-Pose 差异）；
   - **SL 风格 BVH 首帧语义注意**：当检测到 BVH 标记或来源于 SL 规范时，帧 0 视作受控关节参考基线，不将未变化骨骼误判为错误。
2. **导出（`Motion IR` → BVH）**：
   - 根据目标 `AvatarAsset` 的 `SkeletonDefinition` + `BindPose` 生成 `HIERARCHY` 与米制/厘米制 `OFFSET`；
   - 按固定采样率（如 `30` 或 `60 Hz`）重采样 `Motion IR` 为 Euler `Zrotation Xrotation Yrotation`；
   - **已知有损项**：BVH 无法保存逐关节 `priority`、`Ease In/Out`、`Loop In/Out`、`Additive`、`SyncMarkers` 与 `Constraints`，导出时必须输出兼容性损失清单。

---

## 二、Second Life `.anim`（`LLKeyframeMotion`）兼容边界与待核实项

> **重要诚实声明**：本机未包含 SL `llkeyframemotion.cpp` / `llbvhloader.cpp` 原始源码。以下设计基于公开已知格式语义制定，**在 Milestone D 获取真实 `.anim` 样本与开源参考解析器实测前，所有无损细节均列为“待核实事项”，不得宣称为已验证无损兼容**。

1. **能力映射设计（目标）**：
   - `.anim` `base_priority` / per-joint `joint_priority` → `SparseJointTrackIR::priority`
   - `loop` / `loop_in_point` / `loop_out_point` → `MotionIR::loopEnabled` / `loopInSeconds` / `loopOutSeconds`
   - `ease_in_duration` / `ease_out_duration` → `MotionIR::easeInSeconds` / `easeOutSeconds`
   - `hand_pose` & `emote_name` → `ExtensionChannelTrackIR`（或展开为手指/表情宏）
   - `constraints` → `MotionSpec::constraints`（待运行时 IK/地面约束支持）
2. **明确列为待核实的 SL `.anim` 语义**：
   - **待核实 1**：`llkeyframemotion` 中 16-bit 量化四元数（3×uint16 还原第 4 分量符号与打包精度）的精确解码公式；
   - **待核实 2**：`llkeyframemotion` 局部骨骼旋转相对 SL 骨骼静止坐标系（SL `mPelvis`/`mTorso` 轴向）到 UVW Canonical 坐标系的准确矩阵变换；
   - **待核实 3**：SL `.anim` 与 `.bvh` 互转时 `FirstKey` 与 `Constraint` 权重衰减的实际边界行为。

---

## 三、MakeHuman / MPFB2 与 HiFi / Overte FBX 接入

1. **MakeHuman / MPFB2 动作接入**：
   - 直接复用 Stage G-2 验证的 53 骨 `game_engine` Rig 映射表（`Root` 非变形、`pelvis -> Hips`、`spine_01..03 -> Spine/Chest/UpperChest`、完整 30 根手指、`ball_l/r -> LeftToes/RightToes`）；
   - 通过 `CanonicalBoneMapper` 的 `mpfb2` 预设规则无损进入 `Motion IR`。
2. **HiFi / Overte FBX 接入预留（仅设计接口，暂不实现）**：
   - 预留 `IOverteHfmMotionAdapter` 接口：输入 Overte `HFMModel::animationFrames`（`1/30 s` 采样帧与 `HFMJoint` 名称表）→ 经 `CanonicalBoneMapper` 转出 `MotionIR`；
   - 不在 `source/avatar_runtime` 引入 `HFM` 或 Qt 依赖，适配器保留在 `integrations/overte/` 或独立 `motion_io` 桥接层。

---

## 四、许可证与授权强制条款

- 所有第三方动作导入结果必须在 `MotionSpec::provenance` / `NativeMotionAsset` 元数据中保留原始 `sourceType`、`author`、`license` 与来源 URL/UUID；未提供合法许可声明的第三方资源不得进入默认内置资产包。
