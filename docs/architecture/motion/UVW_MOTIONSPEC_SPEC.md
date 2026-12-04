# UVW MotionSpec 规范 (`UVW_MOTIONSPEC_SPEC.md`)

- **状态**：Milestone B 架构规范
- **定位**：面向 AI 模型、动作编辑器与创作工具的结构化、可读、可验证动作描述接口。

---

## 一、规范条款与字段定义

1. **格式**：UTF-8 JSON（`specVersion: "1.0.0"`），坐标采用 UVW 标准 **Y-up 右手米制**，时间单位为 **秒（seconds）**，旋转采用四元数 `[w, x, y, z]`。
2. **核心分区**：
   - `semantics`：`actionType`（`locomotion` / `gesture` / `idle` / `emote` / `interaction`）、`tags`、`bodyRegions`、`style`、`speedMultiplier`、`rhythmBpm`。
   - `timeline`：`durationSeconds`、`sampleRateHz`、`loop`（`enabled`, `inPointSeconds`, `outPointSeconds`）、`easeInSeconds`、`easeOutSeconds`。
   - `rootMotion`：`mode`（`none` / `planar_xz` / `full_3d`）、`totalDisplacementMeters`。
   - `boneMask` & `tracks`：支持 `targetBoneName`（Canonical 名称）、`priority`（`0..7`，对标并扩展 SL 优先级）、`blendMode`（`override` / `additive`）、`keyframes`（`time`, `rotationWxyz`, `translationMeters`, `scale`, `interpolation`）。
   - `constraints`：`footContacts`（脚底接触窗口 `bone`, `startTime`, `endTime`, `lockPosition`）、`bodyContacts`（身体/手部接触目标）。
   - `partialEdit`：局部修改与重生成范围（`lockedBones`, `editableTimeRange`）。
   - `provenance`：`sourceType`（`ai_generated` / `bvh_import` / `sl_anim` / `authored`）、`license`、`author`、`aiModel`（`provider`, `modelId`, `prompt`, `seed`）。

---

## 二、JSON Schema（精简可执行定义）

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "title": "UVW MotionSpec v1.0.0",
  "type": "object",
  "required": ["specVersion", "motionId", "canonicalRigRef", "semantics", "timeline", "tracks", "provenance"],
  "properties": {
    "specVersion": { "const": "1.0.0" },
    "motionId": { "type": "string", "minLength": 1 },
    "canonicalRigRef": {
      "type": "object",
      "required": ["rigId", "rigVersion"],
      "properties": {
        "rigId": { "const": "uvw.canonical.humanoid" },
        "rigVersion": { "type": "string" }
      }
    },
    "semantics": {
      "type": "object",
      "required": ["actionType"],
      "properties": {
        "actionType": { "enum": ["locomotion", "gesture", "idle", "emote", "interaction", "custom"] },
        "bodyRegions": { "type": "array", "items": { "type": "string" } },
        "style": { "type": "string" },
        "speedMultiplier": { "type": "number", "exclusiveMinimum": 0 },
        "rhythmBpm": { "type": "number", "minimum": 0 }
      }
    },
    "timeline": {
      "type": "object",
      "required": ["durationSeconds", "loop", "easeInSeconds", "easeOutSeconds"],
      "properties": {
        "durationSeconds": { "type": "number", "minimum": 0 },
        "loop": {
          "type": "object",
          "required": ["enabled", "inPointSeconds", "outPointSeconds"],
          "properties": {
            "enabled": { "type": "boolean" },
            "inPointSeconds": { "type": "number", "minimum": 0 },
            "outPointSeconds": { "type": "number", "minimum": 0 }
          }
        },
        "easeInSeconds": { "type": "number", "minimum": 0 },
        "easeOutSeconds": { "type": "number", "minimum": 0 }
      }
    },
    "tracks": { "type": "array", "minItems": 1 },
    "provenance": {
      "type": "object",
      "required": ["sourceType", "license"],
      "properties": {
        "sourceType": { "enum": ["ai_generated", "bvh_import", "sl_anim", "mpfb2", "fbx_import", "authored"] },
        "license": { "type": "string", "minLength": 1 }
      }
    }
  }
}
```

---

## 三、完整可执行示例（AI 生成挥手+行走复合动作）

```json
{
  "specVersion": "1.0.0",
  "motionId": "wave_walk_001",
  "canonicalRigRef": { "rigId": "uvw.canonical.humanoid", "rigVersion": "1.0.0" },
  "semantics": {
    "actionType": "gesture",
    "bodyRegions": ["RightArm", "Spine"],
    "style": "friendly_casual",
    "speedMultiplier": 1.0,
    "rhythmBpm": 110.0
  },
  "timeline": {
    "durationSeconds": 1.5,
    "loop": { "enabled": true, "inPointSeconds": 0.2, "outPointSeconds": 1.3 },
    "easeInSeconds": 0.2,
    "easeOutSeconds": 0.25
  },
  "rootMotion": { "mode": "none", "totalDisplacementMeters": [0.0, 0.0, 0.0] },
  "tracks": [
    {
      "boneName": "RightUpperArm",
      "priority": 4,
      "blendMode": "override",
      "keyframes": [
        { "time": 0.0, "rotationWxyz": [1.0, 0.0, 0.0, 0.0], "interpolation": "linear" },
        { "time": 0.5, "rotationWxyz": [0.866, 0.0, 0.0, -0.5], "interpolation": "linear" },
        { "time": 1.5, "rotationWxyz": [1.0, 0.0, 0.0, 0.0], "interpolation": "linear" }
      ]
    }
  ],
  "constraints": {
    "footContacts": [
      { "boneName": "LeftFoot", "startTime": 0.0, "endTime": 1.5, "lockPosition": true },
      { "boneName": "RightFoot", "startTime": 0.0, "endTime": 1.5, "lockPosition": true }
    ]
  },
  "partialEdit": { "lockedBones": ["Hips", "LeftUpperLeg", "RightUpperLeg"], "editableTimeRange": [0.2, 1.3] },
  "provenance": {
    "sourceType": "ai_generated",
    "license": "CC0-1.0",
    "aiModel": { "provider": "external_diffusion", "modelId": "motion-v1", "prompt": "friendly right hand wave while standing", "seed": 42 }
  }
}
```

---

## 四、边界条件、错误处理与未决问题

- **边界条件**：`inPointSeconds <= outPointSeconds <= durationSeconds`；`easeInSeconds + easeOutSeconds` 若大于 `durationSeconds`，编译器需归一化缩减并发出 `MOT-SPEC-EASE-CLAMPED` 警告。
- **错误处理**：缺少 `license` 或非法 `boneName` 时拒绝编译（`MOT-SPEC-LICENSE-MISSING`、`MOT-SPEC-UNKNOWN-BONE`）。
- **测试要求**：Schema 校验单测 + 正/反例 JSON 解析与局部重生成覆盖测试。
- **尚未确定的技术问题**：`MotionSpec` 中手势（`HandPose` 预设枚举）是直接展开为 30 根手指关键帧还是保留高级语义宏指令。
