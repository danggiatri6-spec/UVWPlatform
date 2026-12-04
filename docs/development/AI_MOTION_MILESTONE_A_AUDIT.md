# UVW AI-Ready Motion Architecture — Milestone A 现有系统审计报告

- **审计日期**：2026-12-05
- **当前分支**：`feature/overte-live-animation-integration`（`d9c8547`），并对照检查在途 PR #9（`feature/gltf-animation-import` @ `513213a`）及本地参考库 `K:\vr-audit-repos\overte`（`306d7a9`）。
- **审计原则**：只读检查，未修改任何现有源码；严格区分“已实测实现”、“仅设计/在途分支”与“本机无源码参考”。

---

## 一、当前代码结构与构建基线（实测结果）

- **Debug (`J:\uvw_build\phase1_clang_dbg`)**：CTest `6/6` 通过（`0.16 sec`）。
- **Release (`J:\uvw_build\phase1_clang_rel`)**：CTest `6/6` 通过（`0.06 sec`）。
- **Python Validator (`tests/avatar_validator/test_validator.py`)**：`15/15` 通过（`0.250s`）。
- **现有源码模块**：
  - `source/avatar_core/`：64 骨 Canonical Rig（`CanonicalBoneTable.generated.hpp`）、`CanonicalRigBinding`、`SkeletonDefinition`、`BindPose`、`CanonicalReferencePose`、`PoseBuffer`、`Transform`（GLM）。
  - `source/avatar_asset/`：`AvatarAsset`、`SkinningData`、`MorphTargetData`、`AppearanceData`、`AvatarAssetValidator`。
  - `source/avatar_runtime/`：`AnimationClip`（稀疏 `BoneTrack` 含 `translations`/`rotations`/`scales`）、`AnimationGraph`（`Clip`/`Blend`/`Output`）、`AnimationGraphPlayer`（播放/暂停/停止/速度/循环）、`AnimationPlayer`、`RuntimePoseState`、`AvatarInstance`、`FacialAnimator`。
  - `source/avatar_import/`（当前分支）：`GlbVrmImporter`、`ObjImporter`、`AvatarAssetBuilder`；（PR #9 在途新增：`GlbAnimationDecoder`、`BvhAnimationImporter`、`SkeletonProfile`、`AnimationRetargeter`）。
  - `modules/avatar-animation/`：独立早期原型（未接入 `source/CMakeLists.txt` 与 `AvatarInstance`）。
  - `integrations/overte/`：`OvertePoseBridge`、`AvatarModelInstance`（已完成纯 C++20 姿态桥接与 Mock 测试；Overte 宿主构建未在本机执行）。

---

## 二、已有动作功能 vs 缺失功能（严格区分）

| 能力域 | 已实际实现 | 仅格式字段 / 在途 / 设计 | 缺失功能 |
| :--- | :--- | :--- | :--- |
| **骨骼与姿态底座** | 64 骨 Canonical `BoneID`、`CanonicalRigBinding`、`PoseBuffer` FK & SkinMatrices | `avatar_core` 已稳定 | 无 Rig 版本号绑定字段（当前仅 `AvatarAsset` 有 `schemaVersion`） |
| **Clip 与 Graph 播放** | `AnimationClip`、`BoneTrack`、`AnimationGraph` (`Clip`/`Blend`/`Output`)、`AnimationGraphPlayer` | Overte `AnimNode` (`AnimBlendDirectional`, `AnimStateMachine`, `AnimOverlay`, `AnimInverseKinematics`) 仅见于 Overte 参考源码 | **无** `MotionSpec`、**无** `Motion IR`、**无**原生二进制 `Native Motion Asset`、**无**逐关节优先级（仅整体 `AvatarModelInstance::applyPose` 单一 `priority`）、**无** Loop In/Out、Ease In/Out、Additive Layer、骨骼遮罩（Bone Mask）、同步标记（Sync Markers）与事件 |
| **动作导入与重定向** | 当前分支仅静态导入 | PR #9 (`513213a`) 已实现 `BvhAnimationImporter`、`GlbAnimationDecoder` (`LINEAR`)、`SkeletonProfile`、`AnimationRetargeter` | 尚无 **SL `.anim`** 解析/导出、尚无 **BVH 导出**、尚无 **HiFi/Overte FBX** 动画接入；PR #9 存在 `DEF-01..06` 待整改 |
| **质量验证与 AI 接口** | `validateAnimationClip`（时间递增/四元数非零/有限值） | `RETARGETING_DEFECT_REMEDIATION_DESIGN.md` 已设计统一映射与校准 | **无**连续性/角速度/加速度检测、循环首尾连续性检测、脚底滑动/接触约束检测、AI `MotionSpec -> Motion IR` 生成器接口 |

---

## 三、第三方动作参考机制审计结论

1. **Overte Animation Graph 与 FBX 流程（已核验 `K:\vr-audit-repos\overte\libraries\animation\src\`）**：
   - `AnimationCache` / `Animation` 通过 HFM 管线加载 FBX/glTF 动画帧（`QVector<HFMAnimationFrame>`）；
   - `AnimClip` 按 `1/30 s` 帧单位采样并通过 `AnimNode` 树（`AnimBlendLinear`、`AnimBlendDirectional`、`AnimOverlay`、`AnimInverseKinematics`）输出 `AnimPoseVec`；
   - **Overte 中不存在 `LLKeyframeMotion`**（`LLKeyframeMotion` 属于 Second Life Viewer）。
2. **SL `.anim`（`LLKeyframeMotion`）与 SL BVH 语义（参考规范待 Milestone D 样本实测）**：
   - 本机 `K:\SecondLifeMigration` 仅含用户缓存/数据文件，无 `llkeyframemotion.cpp` / `llbvhloader.cpp` 源码；
   - SL `.anim` 核心语义包含：逐关节独立优先级（`joint_priority`）、`loop_in_point` / `loop_out_point`、`ease_in_duration` / `ease_out_duration`、`hand_pose`、量化 16-bit 旋转/位置关键帧及关节约束（Constraints）；
   - SL BVH 第一帧用于界定受控关节参考基准（未相对首帧变化的关节会被剔除），且 `.anim -> BVH` 转换会丢失逐关节优先级、Ease In/Out 与部分约束语义。
3. **MakeHuman / MPFB2 BVH 流程（已核验 Stage G-2）**：
   - MPFB2 `game_engine` 53 骨 Rig 以 `Root` 为非变形根、`pelvis` 对应 `Hips`、无 Twist 骨，可经 `CanonicalBoneMapper`（补齐别名后）无损接入 UVW Canonical Rig。

---

## 四、可复用模块与技术债务 / 风险

- **直接复用**：`uvw_avatar_core`（64 骨 `BoneID`、`Transform`、`PoseBuffer`）、`uvw_avatar_runtime`（`AnimationClip`、`AnimationGraphPlayer`、`RuntimePoseState`、`AvatarInstance`）、`integrations/overte`（`OvertePoseBridge`）。
- **主要风险与技术债务**：
  1. 若不先统一 `MotionSpec -> Motion IR -> Native Motion Asset` 三层边界，后续接入 AI 生成、SL `.anim` 和 BVH 极易在 `AnimationClip` 上堆叠格式特例；
  2. `modules/avatar-animation/` 独立原型若不明确冻结/退役，可能造成第二套动作数据结构回流；
  3. PR #9 的 `DEF-01..05`（GLB 映射、Translation 模式、Rest Pose 对齐）需与 `Motion IR` / `CanonicalBoneMapper` 协同收敛。

---

## 五、Milestone B 具体实现计划（架构规范阶段）

待您确认 Milestone A 审计结论后，按以下顺序编写 6 份可执行架构规范文档（包含完整字段定义、二进制/JSON Schema 示例与错误码，不创建空占位 C++ 类）：

1. **`docs/architecture/motion/UVW_MOTION_SYSTEM_ARCHITECTURE.md`**：三层架构总览（`MotionSpec` → `Motion IR` → `Native Motion Asset` → `Runtime`）、模块依赖图与数据流。
2. **`docs/architecture/motion/UVW_MOTIONSPEC_SPEC.md`**：面向 AI 与创作工具的 JSON Schema（动作语义/风格/节奏、稀疏轨道、Root Motion、Loop/Ease、逐关节优先级/遮罩、脚底/身体接触约束、来源/许可证/AI 元数据、局部重生成字段）。
3. **`docs/architecture/motion/UVW_MOTION_IR_SPEC.md`**：与第三方解耦的内部中间表示（绑定 `CanonicalRigID + Version`、Y-up 右手米制、秒级时间轴、`RestPose`/`FirstKey`/`Additive` 语义、轨道插值、逐关节优先级、混合层、Sync Markers、面部/手指/Morph 扩展槽）。
4. **`docs/architecture/motion/UVW_NATIVE_MOTION_ASSET_SPEC.md`**：UVW 原生二进制 `.uvwm` 资产格式（文件头 Magic/Version/Flags、CRC32/SHA-256 校验、稀疏关节表、四元数 smallest-three 量化压缩、Loop In/Out、Ease In/Out、向后/向前兼容策略）。
5. **`docs/architecture/motion/UVW_MOTION_VALIDATION_SPEC.md`**：独立 Validator 规范（Rig 版本、时间轴、四元数/位置/速度/加速度阈值、循环首尾连续性、脚底滑动、接触约束、局部混合冲突、错误等级与 `MOT-VAL-*` 错误码）。
6. **`docs/architecture/motion/UVW_MOTION_COMPATIBILITY_SPEC.md`**：BVH、SL `.anim`（含逐关节优先级/Ease/Loop/Constraints 无损保留策略与有损降级报告）、MPFB2 及 HiFi/Overte FBX 接口映射规范。
