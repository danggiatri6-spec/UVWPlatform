# Milestone C — Stage C1 (`MotionSpec`) 设计与实施审查报告

- **阶段**：C1（`MotionSpec` 数据模型、JSON Schema、解析与校验）
- **日期**：2026-12-05
- **范围控制**：仅实现 C1，未提前实现 C2–C8；未修改 `source/avatar_core/**`、`source/avatar_asset/**`、`source/avatar_runtime/**`、`source/avatar_import/**`、`main` 或任何 PR 状态。

---

## 一、实施前设计说明

- **模块归属**：新增独立纯 C++20 静态库 `uvw::motion_core`（`source/motion_core/`），仅单向依赖 `uvw::avatar_core`（用于 `CanonicalBoneRegistry::findByName` 解析 `BoneID`），零第三方 JSON 库依赖（内嵌确定性递归下降 JSON 解析器）。
- **Schema 约束**：使用 JSON Schema Draft 2020-12 正式定义 `MotionSpec v1.0.0`，强制要求 `specVersion`、`motionId`、`canonicalRigRef`（锁定 `uvw.canonical.humanoid`）、`semantics`、`timeline`（含 `loop` 与 `easeIn`/`easeOut`）、`tracks` 与 `provenance.license`。

---

## 二、修改与新增文件清单

- 新增：`schemas/motion_spec.schema.json`
- 新增：`source/motion_core/CMakeLists.txt`
- 新增：`source/motion_core/include/uvw/motion/MotionSpec.hpp`
- 新增：`source/motion_core/src/MotionSpec.cpp`
- 新增：`source/motion_core/tests/MotionSpecTests.cpp`
- 新增：`tests/motion_validator/test_motion_spec.py`
- 修改：`source/CMakeLists.txt`（通过 `UVW_BUILD_MOTION_CORE` 选项接入 `motion_core`，+5 行）
- 新增报告：`docs/development/AI_MOTION_C1_REVIEW.md`

---

## 三、核心数据结构与接口说明

- **核心结构**（`uvw::motion`）：`MotionSpec`、`CanonicalRigRef`、`MotionSemantics`、`MotionTimeline`、`MotionLoopSpec`、`RootMotionSpec`、`MotionTrackSpec`、`MotionKeyframeSpec`、`MotionConstraintsSpec`（`FootContactConstraint` / `BodyContactConstraint`）、`PartialEditSpec`、`MotionProvenance`（含 `AiModelMetadata`）。
- **核心接口**：
  - `parseMotionSpecJson(std::string_view)` → 解析 JSON 并自动调用 `validateMotionSpec`；
  - `validateMotionSpec(MotionSpec&)` → 解析 `BoneID` 并校验版本、Rig、优先级 `[0, 7]`、单调递增时间、非零四元数、正缩放、接触窗口、`partialEdit` 与许可证（发射 `MOT-SPEC-*` 诊断）；
  - `serializeMotionSpecJson(const MotionSpec&)` → 往返序列化。

---

## 四、测试与构建实测结果

- **Debug (`J:\uvw_build\phase1_clang_dbg`)**：编译通过（零警告），CTest **`7/7` 通过**（`0.38 sec`，含 `uvw_motion_core_tests` `0.29 sec`）。
- **Release (`J:\uvw_build\phase1_clang_rel`)**：编译通过（零警告），CTest **`7/7` 通过**（`0.09 sec`，含 `uvw_motion_core_tests` `0.02 sec`）。
- **Python 验证器**：
  - `tests/motion_validator/test_motion_spec.py`：**`2/2` 通过**（`0.044s`，Draft 2020-12 Schema + 正/反例校验）；
  - `tests/avatar_validator/test_validator.py`：**`15/15` 通过**（`0.217s`）。
- **Viewer / 真实场景播放**：**未执行**（C1 为纯数据模型与校验阶段，不涉及渲染视口播放）。

---

## 五、与现有 Runtime 兼容性及未完成事项

- **与现有 Runtime 兼容性**：`uvw::avatar_runtime`、`PoseBuffer`、`AnimationClip`、`AnimationGraphPlayer`、`RuntimePoseState` 与 `AvatarInstance` 保持 **100% 未修改且全量回归通过**。
- **未完成事项（待后续阶段）**：
  - `MotionIR` 编译与桥接（**C2**，待批复）；
  - 静态/运动学 `MotionValidator`（**C3a / C3b**）、轨道插值（**C4**）、Loop/Ease（**C5**）、`MotionLayerMixer`（**C6**）、`RootMotion`（**C7**）、`NativeMotionAsset` 序列化与缓存（**C8**）。
- **已知限制**：`serializeMotionSpecJson` 当前按规范核心字段输出；`constraints` 与 `partialEdit` 的 JSON 序列化将在需要编辑器写回时按需补充。
