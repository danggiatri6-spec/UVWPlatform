# `.uvwa`（Universal Virtual World Avatar）文件格式规范 (`UVWA_FORMAT_SPEC.md`)

**版本**：`1.0.0-draft`（Milestone 1B/1C-0/1D-1.1 规范，**内存数据模型 `uvw_avatar_asset`（含 CSR 变长蒙皮、多 Layout/UV1、`LogicalExpression` 与资源引用校验）、JSON Schema 与 Python 校验器已就绪**，见 [AVATAR_ASSET_DATA_MODEL.md](file:///K:/UVW/docs/AVATAR_ASSET_DATA_MODEL.md) 与 [AVATAR_VALIDATION_SPEC.md](file:///K:/UVW/docs/AVATAR_VALIDATION_SPEC.md)；ZIP 二进制读写与导入器属 Planned 后续里程碑）  
**首期封装决策**：首期仅支持两种官方形态——**解包目录格式**（用于编辑、调试与 Game Studio）与 **标准 ZIP 容器格式**（`.uvwa` 本质为 ZIP 归档，用于上传、下载与 CDN 分发），**暂不开发自研单文件偏移容器**。

---

## 1. 封装结构、相对路径与 ZIP 安全规则

```text
<avatar_package>/ (解包目录 或 标准 ZIP 归档 .uvwa)
├── avatar.uvwa.json              # 主 Manifest（UTF-8 JSON，核心元数据与索引）
├── buffers/
│   ├── skeleton.bin              # BindPose, IBM, CanonicalRefPose 二进制块
│   ├── mesh_lod0.glb             # 几何网格、蒙皮权重与 BlendShapes（标准 glTF2 二进制）
│   ├── mesh_lod1.glb             # (可选) 低模 LOD
│   └── morph_deltas.bin          # (可选) 体型/捏脸静态 Morph 差分数据
├── textures/
│   ├── skin_base.ktx2            # USUV 标准皮肤贴图
│   └── ...
└── animations/
    └── custom_idle.bin           # (可选) 专属待机/表情动画片段
```

- **资源相对路径规则**：Manifest 中所有外部引用必须使用以 `/` 分隔的**规范化相对路径**（如 `buffers/mesh_lod0.glb`），禁止绝对路径（`C:\...`）、禁止盘符、禁止路径穿越（`..`）与硬编码外部 URL（由 JSON Schema `pattern` 与 Python `VAL-PKG-02` 双重拦截）。
- **ZIP 容器路径安全与防炸弹规则**：
  - 解压/读取 ZIP 条目时必须校验路径不含 `..`、不以 `/` 或 `\` 开头、不含 Windows 盘符、**禁止符号链接（Symlink）条目**；
  - 强制限制单个资源与总解压体积上限及最大条目数，防止 ZIP 炸弹攻击。
- **Manifest 与 SHA-256 完整性校验**：每个外部资源块在 `resources[]` 索引表中必须声明 `uri`、`byteLength`、`sha256`（64 位十六进制）与 `mediaType`，加载器在解析/缓存前校验存在性、字节数与哈希一致性。

---

## 2. 主 Manifest 16 项逻辑结构

`avatar.uvwa.json` 必须完整覆盖以下 16 个顶层/核心域（明确区分**必选核心域**与**可按需缺省域**）：

| 编号 | 逻辑域 | 必选/可选 | 核心字段与职责 |
| :--- | :--- | :--- | :--- |
| **1** | `identity` | **必选** | `avatarUuid`、`schemaVersion`（SemVer `1.0.0`）、`displayName`、`author`、`license`（商用/修改/年龄分级合规声明）。 |
| **2** | `canonicalRig` | **必选** | `joints[]`（`name`, `parentIndex`, `localBindTransform` 含显式 `QuatXYZW`）、`mapping`（`Core` + `Extended` + `Custom` 稳定 `BoneID`）、`capabilities`（`hasFingers`, `hasEyes`, `hasFaceMorphs`, `hasSpringBones`）、`canonicalRefPose`。 |
| **3** | `geometry` | **必选** | `lods[]`（LOD0–LOD3 网格资源引用、顶点数/面数预算、包围盒）、`firstPersonMask`（头/发剔除组）。 |
| **4** | `skinWeights` | **必选** | `maxInfluences`（4 或 8）、指向 `mesh_lod*.glb` 的 `JOINTS_0`/`WEIGHTS_0` 访问器校验摘要。 |
| **5** | `appearance` | 可选 | `heightMeters`、`eyeHeightMeters`、默认身材比例摘要与渲染可见性规则。 |
| **6** | `materials` | **必选** | `materials[]`（PBR 参数、可选 Toon/MToon 扩展参数、纹理槽位引用）。 |
| **7** | `morph` | 可选 | `bodySliders[]`（骨骼缩放/偏移曲线 + 体型 Morph）、`faceSliders[]`（静态捏脸基准 Morph）。 |
| **8** | `animation` | 可选 | 内置基础动画片段引用（Idle/Walk/Custom）与重定向配置（`hipsHeightMeters`）。 |
| **9** | `facial` | 可选 | `blendShapeStandard`（`ARKit52`）、`blinkConfig`（程序化眨眼曲线）、`gazeConfig`（眼球偏转限位与眼睑联动）、`lipSyncMap`（Viseme 15 音素映射）。 |
| **10** | `expressions` | 可选 | VRM Expressions 与情绪预设（`happy`, `angry`, `sad`, `relaxed`, `surprised` 等）到 BlendShape/材质动画的加权组合。 |
| **11** | `clothing` | 可选 | `slots[]`（上衣/下装/鞋/饰品槽位）、`alphaMasks[]`（防穿模遮罩纹理与隐藏顶点组）。 |
| **12** | `secondaryPhysics` | 可选 | `springChains[]`（刚度、阻尼、重力、碰撞球体组）。 |
| **13** | `attachments` | 可选 | `sockets[]`（`LeftHandGrip`, `RightHandGrip`, `BackSocket`, `HeadTop` 等规范挂点局部变换）。 |
| **14** | `customExtensions` | 可选 | 结构化第三方/创作者扩展块（如 `uvw.usuv.v1`、`vendor.custom.*`）。 |
| **15** | `sourceProvenance` | **必选** | `sourceFormat`（`native`/`vrm1`/`vrm0`/`gltf`/`bento`/`classic`）、`sourceSpecVersion`、`appliedCoordTransform`（记录导入时应用的 $4\times4$ 转换矩阵）、原始授权元数据备份。 |
| **16** | `unmappedData` | 可选 | 源资产中未进入 Core/Extended 的原始骨骼列表、未映射 BlendShape 名称与保留动画轨道引用（防止二次编辑丢失数据）。 |

---

## 3. 版本号、向后兼容与未知扩展保留规则

1. **SemVer 兼容策略**：
   - `MAJOR` 变更：破坏性结构变更（如坐标系或必选域语义变化），低版本运行时拒绝加载并提示升级；
   - `MINOR` 变更：向后兼容的新增可选域或新 `Extended BoneID`，旧运行时忽略不认识的新增可选字段即可正常加载；
   - `PATCH` 变更：仅文档或校验修复。
2. **迁移策略（Migration）**：当加载旧 `MAJOR` 版本资产时，由独立离线/导入迁移器（`uvwa_migrator`）显式升级并重新计算校验和，不在主运行时热路径混入多版本兼容分支。
3. **未知扩展字段保留（Unknown Extension Preservation）**：
   - `customExtensions` 与各对象内的 `extras` 允许存放运行时当前不识别的 JSON 字段；
   - Studio/编辑器执行 **Read → Edit → Write** 往返保存时，必须原样保留所有未修改的未知扩展字段，严禁静默丢弃。
