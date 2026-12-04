# UVW Motion IR 规范 (`UVW_MOTION_IR_SPEC.md`)

- **状态**：Milestone B 架构规范
- **定位**：与所有第三方格式及 AI 模型解耦的 UVW 统一内部动作表示，直接服务于 `MotionValidator`、动作编译器与 `AnimationGraphPlayer`。

---

## 一、核心数据结构（C++20 逻辑模型）

```cpp
namespace uvw::motion {

struct CanonicalRigBindingHeader {
    std::string rigId = "uvw.canonical.humanoid";
    std::uint32_t rigMajorVersion = 1;
    std::uint32_t rigMinorVersion = 0;
};

enum class TrackInterpolation : std::uint8_t {
    Step = 0,
    Linear = 1,
    CubicHermite = 2
};

enum class MotionBlendMode : std::uint8_t {
    Override = 0,
    Additive = 1
};

enum class MotionReferencePose : std::uint8_t {
    RestPose = 0,       ///< 相对目标 Avatar 的 BindPose/RestPose 绝对局部姿态
    FirstKeyDelta = 1,  ///< 以第 0 帧为参考的增量（BVH 兼容）
    AdditiveBase = 2    ///< 纯增量四元数/平移（用于 Additive 层）
};

struct MotionChannelMask {
    bool rotation = true;
    bool translation = false;
    bool scale = false;
};

struct SparseJointTrackIR {
    uvw::avatar::BoneID boneId = uvw::avatar::kInvalidBoneID;
    std::uint8_t priority = 2; // 0 (lowest) .. 7 (highest), 对齐并扩展 SL 0..6 优先级
    MotionBlendMode blendMode = MotionBlendMode::Override;
    MotionChannelMask channelMask{};
    TrackInterpolation interpolation = TrackInterpolation::Linear;

    std::vector<uvw::runtime::avatar::KeyframeQuat> rotations;
    std::vector<uvw::runtime::avatar::KeyframeVec3> translations;
    std::vector<uvw::runtime::avatar::KeyframeVec3> scales;
};

struct SyncMarker {
    std::string name;       // e.g. "LeftFootDown", "RightFootDown", "Apex"
    float timeSeconds = 0.0f;
};

struct ExtensionChannelTrackIR {
    std::string targetDomain; // "Facial" | "Finger" | "Morph"
    std::string targetName;   // e.g. "jawOpen", "mouthSmile"
    std::vector<std::pair<float, float>> scalarKeys;
};

struct MotionIR {
    CanonicalRigBindingHeader rig;
    std::string motionId;
    float durationSeconds = 0.0f;
    MotionReferencePose referencePose = MotionReferencePose::RestPose;

    bool loopEnabled = false;
    float loopInSeconds = 0.0f;
    float loopOutSeconds = 0.0f;
    float easeInSeconds = 0.0f;
    float easeOutSeconds = 0.0f;

    // Root Motion
    bool hasRootMotion = false;
    uvw::avatar::BoneID rootBoneId = uvw::avatar::CanonicalBones::Hips;

    std::vector<SparseJointTrackIR> jointTracks;     // 按 boneId 升序稀疏存储
    std::vector<SyncMarker> syncMarkers;
    std::vector<ExtensionChannelTrackIR> extensions; // Facial / Morph 预留
};

} // namespace uvw::motion
```

---

## 二、逐关节优先级与 `AnimationGraphPlayer` 共存机制

这是兼容 SL `.anim` 局部覆盖（如坐姿上叠加挥手、打字、持物）与 UVW 现有 `AnimationGraph` 的核心设计：

1. **层模型（Layer Stack）**：
   - **Base Layer（底层）**：继续由现有 `AnimationGraphPlayer`（`Clip` / `Blend` / `Output`）评估全身基础状态机动作（Idle/Walk/Run），默认赋予基础优先级（如 `priority = 1`）。
   - **Overlay Layers（叠加层）**：由 `MotionLayerMixer` 管理多个活跃 `MotionIR` / `NativeMotionAsset`（如上半身挥手 `priority = 4`、表情/头部注视 `priority = 5`）。
2. **逐关节仲裁算法（Per-Joint Priority Arbitration）**：
   - 对每根骨骼 `b`（`BoneID`）：
     - 若仅存在 `Override` 层，选取**当前活跃权重 > 0 且 `track.priority` 最高**的层；若同一优先级存在多个活跃层，按预设权重归一化混合（`Transform::blend`）；
     - 叠加上层 `Ease In / Ease Out` 包络权重 `alpha(t) ∈ [0, 1]`：当 `alpha < 1.0` 时，将下层次高优先级结果与当前层按 `alpha` 球面插值（SLERP），实现平滑淡入淡出而不突跳；
     - `Additive` 层不参与 `Override` 抢占，而是在 `Override` 胜出姿态基础上乘以增量四元数：`q_final = normalize(q_override * slerp(I, q_add, alpha))`。
3. **不破坏现有接口**：无 Overlay 层时，`AnimationGraphPlayer` 零额外开销直接输出到 `RuntimePoseState::applyLocalPose()`；存在 Overlay 时由 `MotionLayerMixer` 输出最终完整局部姿态给同一 `RuntimePoseState::applyLocalPose()`。

---

## 三、插值、时间精度、错误处理与未决问题

- **时间精度**：`float` 秒级（`1e-5 s` 容差），要求每条轨道时间戳严格递增且均位于 `[0, durationSeconds]`。
- **插值规则**：旋转采用最短弧 SLERP（`dot(q0, q1) < 0` 先取反 `q1`），位置/缩放采用线性插值（`Step` 用于离散状态，`CubicHermite` 预留）。
- **错误处理**：重复 `boneId` 轨道、非有限四元数或越界 `loopIn/Out` 返回 `MOT-IR-*` 错误并拒绝进入资产编译。
- **测试要求**：逐关节优先级抢占、Ease In/Out 淡入淡出平滑度、`Additive` 叠加与 `AnimationGraphPlayer` 并存单测。
- **尚未确定的技术问题**：相同最高优先级的两个 `Override` 层是“后启动者胜出（LIFO）”还是“等权混合”，需在运行时配置策略中固化。
