# UVW Motion System Architecture (`UVW_MOTION_SYSTEM_ARCHITECTURE.md`)

- **状态**：Milestone B 架构规范（未修改 Runtime 源码）
- **版本**：`0.1.0-draft`
- **基准约束**：复用 `uvw_avatar_core`（64 骨 Canonical Rig）、`uvw_avatar_runtime`（`AnimationClip` / `AnimationGraphPlayer` / `RuntimePoseState` / `AvatarInstance`）与 `integrations/overte`（`OvertePoseBridge`）；不引入 Unity/Unreal/VRM 运行时依赖，不将第三方骨骼作为 UVW 原生依赖。

---

## 一、三层动作架构规范条款

1. **层间严格单向编译与解耦**：
   - `MotionSpec`（创作/AI 语义层）→ `Motion IR`（统一内部动作表示）→ `Native Motion Asset`（运行时编译资产）→ `AvatarRuntime`（播放与姿态求值）。
   - **禁止** Runtime 直接解析文本 JSON / BVH，**禁止** AI 生成器直接读写 `PoseBuffer` 或 `AvatarInstance` 内部内存。
2. **Canonical Rig 单一真相源**：
   - 所有层仅通过 `uvw::avatar::BoneID`（`CanonicalBoneTable.generated.hpp`）与 `CanonicalRigId + RigVersion` 寻址骨骼。

```text
[Text / Video / Reference / Editor]
               │
               ▼
   ┌───────────────────────┐
   │  IMotionGenerator     │  (Model-agnostic AI/Procedural Interface)
   └───────────┬───────────┘
               ▼
   ┌───────────────────────┐      ┌──────────────────────────┐
   │      MotionSpec       │      │ BVH / SL .anim / FBX(HFM)│
   └───────────┬───────────┘      └────────────┬─────────────┘
               │ Compile                       │ Compatibility Import
               └──────────────┬────────────────┘
                              ▼
                  ┌───────────────────────┐
                  │       Motion IR       │  (Rig-bound, Sparse, Layered, Priority)
                  └───────────┬───────────┘
                              ▼
                  ┌───────────────────────┐
                  │   Motion Validator    │  (Static + Kinematic Checks)
                  └───────────┬───────────┘
                              ▼
                  ┌───────────────────────┐
                  │  Native Motion Asset  │  (Logical Runtime Asset Model)
                  └───────────┬───────────┘
                              ▼
                  ┌───────────────────────┐
                  │  AnimationGraphPlayer │  (Coexists via Priority Mixer)
                  │  -> RuntimePoseState  │
                  │  -> OvertePoseBridge  │
                  └───────────────────────┘
```

---

## 二、AI 动作生成接口（`IMotionGenerator`）

### 2.1 数据结构与接口定义

```cpp
namespace uvw::motion {

enum class MotionGenerationMode : std::uint8_t {
    FullGenerate = 0,       ///< 从自然语言/提示生成完整 MotionSpec 或 Motion IR
    PartialRegenerate = 1,  ///< 仅重生成指定 BoneMask / 时间区间轨道
    Retime = 2,             ///< 重定时与节奏调整
    StyleTransfer = 3,      ///< 风格迁移（保留基础运动学与接触约束）
    BlendCompose = 4        ///< 多参考动作融合
};

struct MotionGenerationRequest {
    MotionGenerationMode mode = MotionGenerationMode::FullGenerate;
    std::string naturalLanguagePrompt;
    std::string styleTag;
    float targetDurationSeconds = 0.0f;
    float tempoScale = 1.0f;
    std::vector<std::string> targetBodyRegions; // e.g. {"UpperBody", "LeftArm"}
    std::optional<MotionIR> referenceMotion;    // 已有参考动作（只读输入）
    std::optional<MotionSpec> seedSpec;         // 局部修改或约束种子
    std::string preferredOutputFormat = "MotionIR"; // "MotionSpec" | "MotionIR"
};

struct MotionGenerationResult {
    bool success = false;
    std::optional<MotionSpec> spec;
    std::optional<MotionIR> ir;
    std::string modelName;
    std::string modelVersion;
    std::vector<std::string> diagnostics;
};

class IMotionGenerator {
public:
    virtual ~IMotionGenerator() = default;
    [[nodiscard]] virtual MotionGenerationResult generate(
        const MotionGenerationRequest& request) = 0;
};

} // namespace uvw::motion
```

### 2.2 语义、边界与错误处理
- 生成器**不得**直接访问 `AvatarInstance` / `PoseBuffer` / `RuntimePoseState` 指针；
- 无论输出 `MotionSpec` 还是 `MotionIR`，**必须先通过 `MotionValidator`（Static + Kinematic）**，才能编译为 `NativeMotionAsset`；
- 错误码前缀 `MOT-GEN-*`（如 `MOT-GEN-UNSUPPORTED-MODE`、`MOT-GEN-EMPTY-PROMPT`、`MOT-GEN-VALIDATION-FAILED`）。

---

## 三、现有模块到新架构的精确对应关系

| 现有模块 | 在新架构中的定位 | 决策（不变 / 扩展 / 新增） | 具体说明 |
| :--- | :--- | :--- | :--- |
| **`PoseBuffer`** (`avatar_core`) | 最终局部/模型/蒙皮矩阵存储 | **保持不变** | 继续作为底层连续矩阵数组，不引入 `MotionSpec` 或动画层状态 |
| **`AnimationClip`** (`avatar_runtime`) | 基础关键帧轨道运行时载体 | **保持或轻量扩展** | 现有 `BoneTrack` 已支持稀疏 T/R/S；后续可由 `NativeMotionAsset` 视图或增加逐关节优先级/LoopInOut/EaseInOut 元数据扩展 |
| **`AnimationGraphPlayer`** (`avatar_runtime`) | Graph 评估与播放时钟 | **扩展（非重写）** | 在保持 `Clip`/`Blend`/`Output` 基础上，新增 `MotionLayerMixer` 接入点以支持 SL 式逐关节优先级仲裁与 Ease In/Out |
| **`RuntimePoseState`** (`avatar_runtime`) | 事务式局部姿态应用与 FK/Skin 计算 | **保持不变** | 继续通过 `applyLocalPose` 接收最终混合后的完整局部姿态 |
| **`AvatarInstance`** (`avatar_runtime`) | 单角色状态与能力门禁 | **保持核心不变（可选挂接层管理器）** | 能力门禁 `canUseAnimation()` 继续生效 |
| **`OvertePoseBridge`** (`integrations/overte`) | 跨线程校验与 Overte Joint State 输出 | **保持不变（局部扩展逐关节优先级透传）** | 当前 `applyPose` 使用单一 `priority`；后续可透传 `MotionIR` 计算后的每关节有效优先级 |
| **`MotionSpec` / `MotionIR` / `MotionValidator` / `IMotionGenerator` / `NativeMotionAsset`** | 三层动作管线与验证器 | **新增独立模块**（建议 `source/motion_core` + `source/motion_io`） | 与 `avatar_core` 单向依赖，不反向污染核心骨架定义 |

---

## 四、测试要求与尚未确定的技术问题

- **测试要求**：验证 `MotionSpec -> MotionIR -> MotionValidator -> NativeMotionAsset -> AnimationGraphPlayer -> RuntimePoseState -> OvertePoseBridge` 端到端数据流；`IMotionGenerator` 使用确定性 Mock 生成器验证局部轨道重生成与非法输出拦截。
- **尚未确定的技术问题**：
  1. `source/motion_core` 是作为独立 CMake Target 还是合入 `uvw_avatar_runtime` 子目录（建议独立 `uvw_motion_core` 以避免扩大最小运行时体积）；
  2. 多人同屏下 `MotionLayerMixer` 的 LOD 降频策略（如远距离跳过次要优先级层仅求值主循环层）。
