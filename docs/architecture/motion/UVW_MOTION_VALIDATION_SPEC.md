# UVW Motion Validation 规范 (`UVW_MOTION_VALIDATION_SPEC.md`)

- **状态**：Milestone B 架构规范
- **定位**：独立质量门禁，所有导入动作与 AI 生成动作**必须通过 Static + Kinematic 验证**后才允许编译为 `NativeMotionAsset`。

---

## 一、验证分层（严格区分三类检查）

| 验证层次 | 执行环境 | 检查内容 |
| :--- | :--- | :--- |
| **1. Static Data Checks（静态数据检查）** | 纯内存（无骨架求解） | 版本号、Rig ID、合法 `BoneID`、时间轴单调递增、`[0, duration]` 边界、有限数值、四元数非零、Loop In/Out 范围、许可证字段 |
| **2. Kinematic Checks（运动学检查）** | 结合目标 `AvatarAsset`（FK + 比例） | 关节旋转角度超限、角速度/角加速度突变、相邻帧符号反转、循环首尾跳变、与 `MotionLayerMixer` 优先级冲突、跨体型比例位置异常 |
| **3. Live Scene Checks（真实场景验证）** | 需真实 Viewer / 物理地面 | 实际地面高度下的脚底滑动视觉表现、环境物体/家具接触约束、多人同屏蒙皮穿模 |

---

## 二、验证规则、错误代码与严重程度

| 错误码 | 级别 | 层次 | 触发条件与语义 |
| :--- | :--- | :--- | :--- |
| **`MOT-VAL-RIG-MISMATCH`** | `Error` | Static | `rigId` 不匹配或 `rigMajorVersion` 不兼容 |
| **`MOT-VAL-BONE-UNKNOWN`** | `Error` | Static | 存在未在 `CanonicalBoneRegistry` 中注册的 `BoneID` |
| **`MOT-VAL-TIME-INVALID`** | `Error` | Static | 非有限时间戳、负时间、非严格递增或超出 `durationSeconds` |
| **`MOT-VAL-QUAT-INVALID`** | `Error` | Static | 非有限四元数或模长平方 `<= 1e-12` |
| **`MOT-VAL-POS-EXTREME`** | `Error/Warn` | Static | 局部位置非有限或单步/绝对偏移超出阈值（如非根骨 > `2.0 m`） |
| **`MOT-VAL-ANGVEL-SPIKE`** | `Warning/Error` | Kinematic | 相邻帧局部角速度 > `1800°/s`（典型抖动或翻帧）或角加速度异常尖峰 |
| **`MOT-VAL-CONTINUITY-GAP`** | `Warning` | Kinematic | 帧间四元数点积 `< 0`（未最短弧归一化）或时间空洞位置突跳 |
| **`MOT-VAL-LOOP-SEAM`** | `Warning/Error` | Kinematic | `loopEnabled == true` 时，`loopIn` 与 `loopOut` 姿态差超过阈值（如旋转差 `> 5°` 或非根位置差 `> 0.02 m`） |
| **`MOT-VAL-JOINT-LIMIT`** | `Warning` | Kinematic | 超出人体解剖合理角域（如肘/膝反向弯曲超过 `-10°`） |
| **`MOT-VAL-FOOT-SLIDE`** | `Warning` | Kinematic / Scene | `footContacts` 锁定窗口内脚踝/脚趾世界水平位移速率 `> 0.05 m/s` |
| **`MOT-VAL-CONTACT-MISS`** | `Warning` | Kinematic / Scene | 约束窗口内接触目标距离偏差超出容差 |
| **`MOT-VAL-BLEND-CONFLICT`** | `Warning` | Kinematic | 同优先级 `Override` 层控制重叠骨骼且未声明混合权重 |
| **`MOT-VAL-PROPORTION-RISK`** | `Warning` | Kinematic | 目标骨架肢体比例与源偏差过大（`< 0.5x` 或 `> 2.0x`）且缺少 IK/FootLocking |

---

## 三、数据结构、测试要求与未决问题

```cpp
struct MotionValidationIssue {
    DiagnosticSeverity severity = DiagnosticSeverity::Warning;
    std::string code;
    std::string message;
    uvw::avatar::BoneID boneId = uvw::avatar::kInvalidBoneID;
    float timeSeconds = 0.0f;
};

struct MotionValidationReport {
    bool passedStatic = false;
    bool passedKinematic = false;
    std::vector<MotionValidationIssue> issues;
};
```

- **测试要求**：针对全部 13 类 `MOT-VAL-*` 错误码构造正/反例单测（包括故意造出肘部反弯、循环首尾跳变、脚底滑动与同优先级冲突）。
- **尚未确定的技术问题**：`MOT-VAL-ANGVEL-SPIKE` 与 `MOT-VAL-JOINT-LIMIT` 在卡通/非人型自定义扩展骨骼上的阈值放宽策略。
