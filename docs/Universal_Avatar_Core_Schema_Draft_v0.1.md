# Universal Avatar Core — 数据结构与接口规范草案（阶段 2）

**日期：2026-12-02**  
**状态：架构草案 v0.1，待原型验证**  
**适用范围：C++ 原生 Runtime、Three.js Creator、Avatar 导入/导出转换器**

---

## 0. 本阶段目标与边界

本规范定义平台内部唯一的 Avatar 语义模型。它不是某个外部文件格式，也不是最终人体网格。

目标：

1. C++ Runtime 与 Three.js Creator 使用同一套字段、ID、参数语义和版本规则。
2. VRM、MakeHuman、Genesis、SL 等外部来源通过 Adapter 转换，不把外部格式字段泄漏到核心运行时。
3. 原生 Avatar 可以使用平台统一拓扑、UV、骨骼和 Morph；外部 Avatar 可在兼容层保留自身拓扑。
4. 身体参数、面部参数、表情、皮肤、服装和 LOD 有稳定的机器可读定义。
5. 创建阶段的静态形体计算与运行时动态表情/动画分离，避免每帧重算全部 Morph。

非目标：

- 本阶段不决定最终人体网格、顶点数、UV 岛布局或纹理分辨率。
- 不承诺任意 VRM/Genesis/SL 模型均可无损转换。
- 不实现布料、头发或面部物理算法。
- 不把具体渲染器、图形 API 或 Three.js 类名写入核心数据规范。

---

## 1. 架构分层

```text
External Sources
  VRM / GLB / MakeHuman / Genesis / SL / custom
                 |
          Import / Export Adapters
                 |
       Validation + Conversion Report
                 |
       Universal Avatar Asset Package
                 |
        Universal Avatar Core Schema
          /         |          \
   Skeleton      Morph/Face    Skin/Clothing
          \         |          /
             Avatar Runtime
              /          \
        C++ Viewer     Three.js Creator
```

### 1.1 必须区分的三种对象

**AvatarDefinition**：描述一个 Avatar 的静态资产与能力，例如网格、骨骼、Morph、材质、UV、服装槽、LOD。

**AvatarProfile**：描述某个用户保存的外观选择，例如身体滑轨值、面部滑轨值、Head Skin、Body Skin、发型、服装和颜色。Profile 不复制网格顶点数据。

**AvatarInstance**：场景中正在运行的角色实例，包含当前骨骼姿态、动态表情权重、注视目标、LOD 状态、动画状态和物理状态。

这三者不能混为一个巨型文件。多人场景中，同一个 Definition 可以被很多 Instance 共用；不同用户只需加载各自 Profile。

---

## 2. 核心数据包

建议一个 Avatar 资产包采用目录结构：

```text
avatar_package/
  avatar.json                 # Definition 主清单
  skeleton/
    canonical_skeleton.json
    retarget_profile.json
  morphs/
    morph_catalog.json
    morph_groups.json
  expressions/
    expression_catalog.json
  skin/
    skin_layout.json
    material_profiles.json
  clothing/
    clothing_slots.json
    body_hide_masks.json
  lod/
    lod_profile.json
  meshes/
    body_lod0.glb
    body_lod1.glb
  textures/
    ...
  adapters/
    source_manifest.json      # 原始来源、版本、许可、转换信息
  validation/
    validation_report.json
```

主清单示意：

```json
{
  "schema": "universal-avatar",
  "schemaVersion": "0.1.0",
  "avatarId": "org.example.avatar.human_base",
  "displayName": "Universal Human Base",
  "assetRevision": "0.1.0",
  "coordinateSystem": {
    "handedness": "right",
    "upAxis": "Y",
    "linearUnit": "meter"
  },
  "skeletonRef": "skeleton/canonical_skeleton.json",
  "morphCatalogRef": "morphs/morph_catalog.json",
  "expressionCatalogRef": "expressions/expression_catalog.json",
  "skinLayoutRef": "skin/skin_layout.json",
  "lodProfileRef": "lod/lod_profile.json",
  "capabilities": [
    "humanoid",
    "body_morph",
    "face_expression",
    "look_at",
    "skin_override"
  ]
}
```

上面只是字段结构示意。正式规范应采用 JSON Schema 或等价强类型 schema 校验，不应只靠文档约定。

---

## 3. Canonical Skeleton：统一骨骼语义

### 3.1 设计原则

- 内部关节使用稳定、与模型来源无关的 ID。
- 外部骨骼名称只存在于 Adapter 的映射表中。
- 必需关节与可选关节分开。
- 支持不同 Avatar 缺少手指、面部或辅助骨骼的情况。
- 骨骼局部变换、绑定姿态和动画姿态分离。
- 坐标、单位、旋转约定必须在 schema 中明确，不允许导入时猜测。

### 3.2 初始关节集合

**核心必需关节（第一版）**

- root、hips、spine、chest、neck、head
- left/right upperLeg、lowerLeg、foot
- left/right shoulder、upperArm、lowerArm、hand

**可选扩展**

- upperChest、toes、jaw
- eyeLeft、eyeRight
- thumb/index/middle/ring/little finger joints
- breast / tail / wing 等扩展骨骼
- cloth / hair secondary bones

不要求所有模型都拥有所有可选骨骼。运行时查询 Capability，而不是通过骨骼名称硬编码分支。

### 3.3 规范化映射

```json
{
  "mappingVersion": "1.0",
  "sourceFormat": "VRM-1.0",
  "joints": {
    "hips": "sourceNode_12",
    "spine": "sourceNode_13",
    "chest": "sourceNode_14",
    "neck": "sourceNode_15",
    "head": "sourceNode_16"
  },
  "missingOptionalJoints": ["upperChest"],
  "conversionWarnings": []
}
```

实际 Adapter 应使用源节点索引或稳定节点标识，不能依赖可能重复的节点名称。

---

## 4. Morph 与滑轨系统

### 4.1 三层结构

**User Parameters**：用户看到的滑轨，例如“脸宽”“眼距”“肩宽”。

**Morph Drivers**：把用户参数映射到一个或多个内部 Morph 的驱动规则。

**Morph Targets**：真正作用于网格的顶点偏移数据。

这三层分离非常重要。将来替换人体网格时，只需要重新建立 Driver 到 Morph 的映射，不需要改变用户 Profile 的参数 ID。

### 4.2 参数定义示例

```json
{
  "parameterId": "face.width",
  "displayName": "Face Width",
  "group": "face",
  "min": -1.0,
  "max": 1.0,
  "default": 0.0,
  "unit": "normalized",
  "driverRefs": [
    "morph.face.width.primary",
    "morph.face.cheek.width.corrective"
  ]
}
```

参数必须有稳定 ID。显示名称可翻译，ID 不得因语言或 UI 改动而变化。

### 4.3 Morph Target 定义

```json
{
  "morphId": "morph.face.width.primary",
  "domain": "face",
  "targetMesh": "body_head",
  "minWeight": -1.0,
  "maxWeight": 1.0,
  "evaluationClass": "static_profile",
  "dependencies": [],
  "correctiveFor": []
}
```

建议的 Evaluation Class：

| 类型 | 计算时机 |
|---|---|
| static_profile | 用户创建/修改外观时计算并缓存 |
| dynamic_expression | 运行时随表情变化 |
| pose_corrective | 特定骨骼姿势下激活 |
| cloth_fit | 服装适配阶段计算 |
| editor_preview | 编辑器预览，可延迟或降级 |

### 4.4 参数驱动规则

第一版支持：

- Linear：线性权重映射。
- PiecewiseLinear：分段线性曲线。
- Curve：可烘焙的一维曲线。
- Combination：多个参数组合触发。
- Corrective：由姿势或其他 Morph 权重驱动。

禁止在每帧运行任意脚本表达式作为 Morph 驱动。规则必须可验证、可缓存、可跨 C++ 与 JavaScript 一致计算。

### 4.5 参数组合与冲突

- 为互相冲突的 Morph 设定互斥组或归一化规则。
- 明确左右对称参数与独立左右参数。
- 记录参数依赖图，拒绝循环依赖。
- 对超出模型能力范围的值进行 clamp 或报告，不得产生 NaN。
- 编辑器与运行时使用同一套数值精度与曲线采样定义。

---

## 5. Expression：统一表情语义

### 5.1 平台标准语义

第一版建议至少定义：

- blink、blink_left、blink_right
- look_up、look_down、look_left、look_right
- jaw_open、mouth_close
- viseme_aa、viseme_ih、viseme_ou、viseme_ee、viseme_oh
- happy、sad、angry、surprised、relaxed

可选扩展：fear、disgust、confused、smirk、squint、brow_raise。

### 5.2 表情定义

```json
{
  "expressionId": "expression.blink",
  "category": "eye",
  "defaultWeight": 0.0,
  "exclusiveGroup": null,
  "morphBindings": [
    {
      "morphId": "morph.face.eye_blink",
      "weightScale": 1.0
    }
  ],
  "materialBindings": []
}
```

### 5.3 混合规则

- 表情输入统一归一化到 0..1，允许特定内部驱动使用有界负值。
- 左右眨眼可独立控制，也可由 blink 同时驱动。
- 口型来自音频分析或语音系统；表情系统不直接依赖某一种语音服务。
- 同一帧的多个表情按确定性顺序合成。
- 表情混合不得覆盖静态身体 Morph 结果。
- 导入 VRM 时将 VRM preset 映射到内部语义，并保留模型原始自定义 Expression ID。

---

## 6. Skin 与 UV：语义分区先于 UV 锁定

### 6.1 关键决策

内部 Skin 系统应先定义**语义区域**，再通过版本化 UV Layout 绑定到具体网格。不要把“Head Skin”硬编码成某个 UV 矩形。

第一版语义区域：

- head_face
- head_scalp
- ears
- neck
- torso
- arms
- hands
- legs
- feet
- optional_detail_regions

不同网格可以有不同 UV Layout，但平台原生人体必须使用经过版本化的原生布局。

### 6.2 Skin Slot

```json
{
  "skinSlotId": "skin.head",
  "regionSet": ["head_face", "head_scalp", "ears"],
  "overridePolicy": "replace_region_materials",
  "blendBoundary": "neck_transition_v1",
  "requiredChannels": ["baseColor"],
  "optionalChannels": ["normal", "roughness", "ao"]
}
```

Body Slot 采用相同机制。Head Skin 和 Body Skin 分别替换，但颈部必须有共享的颜色匹配与过渡规则。

### 6.3 颈部融合

不应只依赖纹理边缘羽化。融合至少考虑：

- 颈部区域的 UV 边界；
- 头部与身体材质的 Base Color 差异；
- 色彩空间一致性；
- 纹理采样和 Mipmap 边界；
- 法线与粗糙度的连续性；
- 不同光照下的接缝测试。

建议在 Skin Layout 中定义 neck transition mask / region mapping，而不是让每个皮肤作者手动猜接缝位置。

### 6.4 Photo-to-Skin 接口

Photo-to-Skin 不直接输出一张“贴到脸上的照片”，而是输出：

1. Face Landmark / Feature Measurements；
2. 推荐的 Face Parameter Profile；
3. 目标网格 UV 空间的 Base Color；
4. 可选的 Normal / Roughness；
5. 置信度和人工修正数据；
6. 生成器版本及源照片处理元数据。

算法必须针对目标 Avatar 的 UV Layout 生成纹理；Morph Profile 和纹理生成必须使用同一组目标面部参数。

---

## 7. Clothing：服装适配接口

服装 Definition 至少包含：

- clothingId、slot、mesh、materials；
- skeleton binding；
- supportedMorphGroups；
- fit profile；
- body hide mask；
- cloth simulation profile；
- LOD variants；
- source license metadata。

身体遮挡区域按语义区域或网格分区定义，不允许依赖不稳定的顶点顺序。

服装适配阶段：

1. 检查目标 Avatar 的骨骼兼容性。
2. 应用支持的静态身体 Morph。
3. 计算服装 Fit Morph 或适配变形。
4. 生成身体隐藏 Mask。
5. 验证姿势下穿模。
6. 运行时仅对允许的服装启用物理。

宽松衣物与贴身衣物必须采用不同 Fit 策略。不能要求所有衣服都通过实时布料模拟解决穿模。

---

## 8. LOD 与运行时调度

LOD 由屏幕占比、距离、角色重要性和设备性能共同决定，不仅依赖世界距离。

| LOD | 建议行为 |
|---|---|
| LOD0 | 近景完整骨骼、必要面部 Morph、完整材质 |
| LOD1 | 简化面部和身体更新，减少头发/衣物物理 |
| LOD2 | 简化网格、关闭大部分表情和次级物理 |
| LOD3 | 低模或 impostor，停止大部分 Avatar 动态更新 |

调度原则：

- 自己的 Avatar、近距离交互对象优先。
- 远处 Avatar 不运行完整面部 Morph。
- 静态 Profile Morph 组合缓存为网格变体或 GPU 可用缓冲。
- 共享同一 Avatar Definition、纹理和材质资源。
- LOD 切换应避免明显跳变。
- 物理更新频率可按重要性降低。

性能数据至少记录 CPU Avatar Update、GPU Skinning、Morph、Draw Calls、纹理显存、系统内存、物理耗时和帧时间。

---

## 9. 导入 Adapter 与转换报告

每个导入 Adapter 必须输出标准化报告：

```json
{
  "sourceFormat": "VRM-1.0",
  "sourceAssetId": "source.asset.id",
  "adapterVersion": "0.1.0",
  "result": "partial",
  "mappedCapabilities": [
    "humanoid",
    "expressions",
    "look_at"
  ],
  "unsupportedCapabilities": [
    "platform_body_sliders"
  ],
  "warnings": [
    "source UV layout differs from native skin layout"
  ],
  "license": {
    "declared": "provided-by-source",
    "verified": false,
    "redistributionAllowed": "unknown"
  }
}
```

转换结果分类：

- exact：可直接映射，未发生语义损失；
- converted：发生格式或坐标转换；
- partial：部分能力无法映射；
- rejected：结构错误或许可/安全策略不允许导入。

必须保存原始来源、版本、许可证声明和转换日志。未知许可证不能自动标记为允许再分发。

---

## 10. C++ Runtime 与 Three.js Creator 的接口边界

核心 API 应围绕数据与命令设计，不暴露渲染器对象。

建议接口：

```cpp
class IAvatarDefinition {
public:
    virtual AvatarCapabilities GetCapabilities() const = 0;
    virtual const SkeletonDefinition& GetSkeleton() const = 0;
    virtual const MorphCatalog& GetMorphCatalog() const = 0;
};

class IAvatarProfile {
public:
    virtual Result SetParameter(ParameterId id, float value) = 0;
    virtual Result SetSkinSlot(SkinSlotId id, AssetId skin) = 0;
    virtual Result SetClothingSlot(ClothingSlotId id, AssetId item) = 0;
};

class IAvatarInstance {
public:
    virtual Result SetExpression(ExpressionId id, float weight) = 0;
    virtual Result SetLookAt(const LookAtTarget& target) = 0;
    virtual void SetLOD(AvatarLOD lod) = 0;
};
```

以上为接口草案，不代表已经编译通过。实际实现应采用项目现有 Result、ID、资源句柄和内存管理规范，避免引入第二套基础设施。

Three.js Creator 应调用相同语义 API 的 JavaScript/TypeScript 绑定或共享 schema 生成代码；不得自己另造滑轨 ID、Morph 规则或表情定义。

---

## 11. 版本兼容与迁移

- schema 使用语义化版本。
- Patch：修复描述或校验，不改变语义。
- Minor：增加可选字段、能力或参数。
- Major：删除、重命名或改变既有语义。
- 每个资源包声明最低 Runtime 版本和 schema 版本。
- 未知可选字段应忽略并保留；未知必需能力应拒绝或降级并报告。
- 用户 Profile 只保存稳定 Parameter ID，不保存网格顶点偏移。
- 人体拓扑升级时，使用 Morph Transfer / Profile Remapping，并生成迁移报告。

---

## 12. 本阶段待验证事项与验收标准

### 必须验证

1. 同一份 Avatar Definition 和 Profile 能被 C++ 与 Three.js 读取。
2. 相同参数输入产生一致的 Morph 权重和最终形体（容许明确规定的浮点误差）。
3. VRM Expression 能映射到内部 Expression Catalog。
4. 缺失可选骨骼不会导致崩溃。
5. Head Skin / Body Skin 能独立覆盖，颈部融合边界有自动化测试。
6. 静态 Morph Profile 修改后能重新生成缓存；运行时不重复计算全部静态 Morph。
7. 服装能读取支持的 Morph Group 和 body hide mask。
8. 未知 schema 版本、无效权重、循环 Driver 依赖均能给出明确错误。
9. 未验证许可证的资产不能被标记为可再分发。

### 本阶段不通过条件

- C++ 和 Three.js 分别维护不同参数 ID。
- 把 VRM 节点名称直接写入核心代码。
- 把 UV 坐标硬编码到 Photo-to-Skin 算法。
- 每帧重算所有身体 Morph。
- 把所有服装穿模都交给实时布料物理。
- 把未知许可证视为默认可商用。

---

## 13. 下一阶段建议

阶段 3 应做一个最小可运行原型，而不是先做完整人体：

**Prototype A**
- 选取 MakeHuman CC0 基础网格；
- 导出 GLB；
- 定义第一版 Canonical Skeleton；
- 定义 10 个身体与 10 个面部参数；
- 建立 Morph Driver；
- C++ 和 Three.js 读取同一 Definition/Profile；
- 验证参数结果一致、静态 Morph 缓存有效；
- 记录拓扑和 UV 缺陷。

**Prototype B**
- 导入一个合法 VRM 1.0 测试模型；
- 验证骨骼、表情、注视、Spring Bone 映射；
- 生成转换报告；
- 不要求把 VRM 网格强制转为原生人体。

阶段 3 的通过标准是证明“统一数据语义与双运行时一致”可行，而不是证明最终 Avatar 视觉质量已经完成。
