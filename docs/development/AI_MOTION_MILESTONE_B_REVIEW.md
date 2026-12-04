# UVW AI-Ready Motion Architecture — Milestone B 独立设计审查与 Milestone C 实施顺序

- **审查日期**：2026-12-05
- **审查对象**：`docs/architecture/motion/` 下 6 份正式规范文档
- **代码基线**：`feature/overte-live-animation-integration`（`d9c8547`，零 Runtime 源码修改）

---

## 一、独立设计审查结论（六项核心核查）

| 审查维度 | 审查结论 | 依据与设计检查结果 |
| :--- | :--- | :--- |
| **1. 是否重复实现现有能力** | **通过（无重复）** | 复用 `PoseBuffer`、`RuntimePoseState`、`AvatarInstance` 与 `AnimationGraphPlayer`；不新建平行 `AvatarRuntime`，`MotionLayerMixer` 仅作为 `AnimationGraphPlayer` 的上层逐关节优先级混合扩展，`OvertePoseBridge` 保持现有线程与生命周期边界不变。 |
| **2. 是否与 Canonical Rig 冲突** | **通过（零冲突）** | 全链路统一使用 `uvw::avatar::BoneID`（`CanonicalBoneTable.generated.hpp`）及显式 `CanonicalRigId + RigVersion`；第三方命名（BVH / SL / MPFB2 / Overte FBX）全部隔离在导入兼容层。 |
| **3. 是否能兼容大规模现有动作资源** | **通过（边界明确）** | `Motion IR` 原生支持稀疏轨道、逐关节优先级（0..7）、`Loop In/Out`、`Ease In/Out`、`Additive` 与 `FirstKeyDelta`/`RestPose` 双参考模式；且诚实将 SL `.anim` 16-bit 量化解码与局部轴系标为 Milestone D 待实测核验项。 |
| **4. 是否为 AI 生成留下足够扩展能力** | **通过** | `IMotionGenerator` 支持 `FullGenerate`、`PartialRegenerate`、`Retime`、`StyleTransfer`、`BlendCompose` 五种模式，与特定模型及 Runtime 内存解耦，强制经 `MotionValidator` 门禁后才可编译。 |
| **5. 是否考虑大量 Avatar 并发播放性能** | **通过** | `NativeMotionAsset` 采用 SOA 连续数组与只读 `shared_ptr` 缓存共享，运行时零文本/JSON 解析；无 Overlay 层时 `AnimationGraphPlayer` 零额外开销（实测基线 30 Avatar `~0.11 ms/帧`）。 |
| **6. 是否避免不必要的格式和模块复杂度** | **通过** | 暂不冻结 `.uvwm` 二进制字节格式，先锁定逻辑数据模型；暂不开发 Avatar Forge 或接入大型 AI 模型；`HiFi/Overte FBX` 仅预留 `IOverteHfmMotionAdapter` 接口。 |

---

## 二、审查发现的待收敛细节（进入 Milestone C 前注意）

1. **`AnimationClip` 与 `MotionIR` 的关系**：Milestone C 实现时应提供轻量零拷贝视图或转换器（`toAnimationClip(const MotionIR&)`），避免在内存中长期同时维护两套关键帧副本。
2. **PR #9 缺陷联动**：`CanonicalBoneMapper`（解决 PR #9 `DEF-01` / `DEF-04`）应作为 Milestone C/D 共享前置组件，避免 BVH 与 GLB 各自维护映射表。

---

## 三、Milestone C 推荐实施顺序（等待批准后启动）

每一步均包含独立单元测试与 Debug/Release CTest 回归，不一次性生成空占位类：

1. **Step C1**：`MotionSpec` 数据模型与 JSON Schema 校验/解析器（含 `provenance` 许可证检查）。
2. **Step C2**：`MotionIR` 数据模型、稀疏轨道排序验证与 `toAnimationClip` 桥接。
3. **Step C3**：`MotionValidator`（先实现全部 Static Data Checks + Kinematic 角速度/循环首尾/关节限位/脚底滑动检测，`MOT-VAL-*` 错误码全覆盖）。
4. **Step C4**：轨道采样与插值（`Step`、`Linear`、最短弧 `SLERP`、`CubicHermite`）。
5. **Step C5**：`Loop In/Out` 与 `Ease In/Out` 包络权重计算。
6. **Step C6**：逐关节优先级仲裁与 `MotionLayerMixer`（`Override` + `Additive` 与 `AnimationGraphPlayer` 共存）。
7. **Step C7**：`RootMotion` 提取与 `none` / `planar_xz` / `full_3d` 应用。
8. **Step C8**：`NativeMotionAsset` 逻辑序列化/反序列化与 `MotionAssetCache`（暂用版本化内部流验证往返精度与损坏恢复，暂不冻结 `.uvwm` 终版格式）。

---

## 四、交付文档清单

- [UVW_MOTION_SYSTEM_ARCHITECTURE.md](file:///K:/UVW/docs/architecture/motion/UVW_MOTION_SYSTEM_ARCHITECTURE.md)
- [UVW_MOTIONSPEC_SPEC.md](file:///K:/UVW/docs/architecture/motion/UVW_MOTIONSPEC_SPEC.md)
- [UVW_MOTION_IR_SPEC.md](file:///K:/UVW/docs/architecture/motion/UVW_MOTION_IR_SPEC.md)
- [UVW_NATIVE_MOTION_ASSET_SPEC.md](file:///K:/UVW/docs/architecture/motion/UVW_NATIVE_MOTION_ASSET_SPEC.md)
- [UVW_MOTION_VALIDATION_SPEC.md](file:///K:/UVW/docs/architecture/motion/UVW_MOTION_VALIDATION_SPEC.md)
- [UVW_MOTION_COMPATIBILITY_SPEC.md](file:///K:/UVW/docs/architecture/motion/UVW_MOTION_COMPATIBILITY_SPEC.md)
- [AI_MOTION_MILESTONE_B_REVIEW.md](file:///K:/UVW/docs/development/AI_MOTION_MILESTONE_B_REVIEW.md)
