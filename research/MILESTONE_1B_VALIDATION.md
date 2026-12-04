# Milestone 1B 自动化验证规则设计 (`MILESTONE_1B_VALIDATION.md`)

**目标**：为后续 **JSON Schema** 与 **Python 3.12 自动化校验工具**（以及 C++ 运行时 `SkeletonValidator`）定义可执行、零歧义的检查规则。本阶段仅完成规则设计，不编写大规模 C++ 导入器代码。

---

## 1. Canonical Rig 与 BoneID 校验规则

| 规则 ID | 检查对象 | 校验逻辑 | 严重度 |
| :--- | :--- | :--- | :--- |
| **VAL-RIG-01** | Core 必选骨骼完整性 | 15 个 Core 必选 BoneID（`Hips`, `Spine`, `Head`, `L/R UpperArm/LowerArm/Hand`, `L/R UpperLeg/LowerLeg/Foot`）必须在 `mapping` 中全部存在且指向有效 `jointIndex`；`Neck` 等 7 根 Core 可选骨缺失时允许通过并生成虚拟语义锚点。 | **ERROR**（阻断） |
| **VAL-RIG-02** | BoneID 唯一性与稳定性 | `Core` (`0x0001–0x00FF`, 15 必选 + 7 可选) 与 `Extended` (`0x0100–0x0FFF`, 其中 30 指骨连续占用 `0x0100–0x011D`，`0x011E` 起保留) ID 不可重复映射同一 `jointIndex`；静态注册表测试校验已知 ID 不得跨提交漂移。 | **ERROR**（阻断） |
| **VAL-RIG-03** | 父子拓扑合法性 | 对所有关节 `i`：`parentIndex == -1` 或 `0 <= parentIndex < i`（严格父先于子、无环路、无自引用）；且每根骨骼名称非空且唯一。 | **ERROR**（阻断） |
| **VAL-RIG-04** | Extended Rig 独立缺省 | 任意或全部 Extended 骨骼（如 30 指骨、Eye/Jaw/Wing/Tail）缺失时，校验器必须返回 **PASS**，仅在 `capabilities` 中标记对应能力为 `false`。 | **INFO** |
| **VAL-RIG-05** | Custom Rig 安全扩展 | `Custom` 骨骼（`0x1000+`）必须满足：`parentIndex` 指向已存在的 Core/Extended/Custom 骨骼；具备有效 `role`（`spring` / `socket` / `custom_anim`）；不得覆盖或劫持 Core/Extended BoneID。 | **ERROR**（阻断） |

---

## 2. 外部格式映射与坐标转换校验规则

| 规则 ID | 检查对象 | 校验逻辑 | 严重度 |
| :--- | :--- | :--- | :--- |
| **VAL-MAP-01** | 1 对多映射与索引越界 | **禁止** 1 个 `sourceJointIndex` 同时映射到多个 `canonicalBoneId`（1:N 禁止）；不允许 `jointIndex >= skeleton.jointCount()`。 | **ERROR**（阻断） |
| **VAL-MAP-02** | 多对一映射与动画合并策略 | 多对一（N:1，多个源骨映射同一 `canonicalBoneId`）仅在外部导入映射中当**所有碰撞项均声明 `mappingQuality == "approximate"` 且提供显式 `mergePolicy`**（`additive_rotation`/`weighted_blend`/`proxy_target`）时允许（触发 `VAL-MAP-03` 提示）；`direct` 映射碰撞或缺失 `mergePolicy` 则阻断。区分**动画合并**（多轨道旋转叠加至单一目标骨）与**近似映射**（有损语义降级）。 | **ERROR / WARN** |
| **VAL-MAP-03** | 未映射数据保留 | 源骨架中未进入 Core/Extended 映射的骨骼，必须出现在 `unmappedJoints` 或 `customBones` 中，禁止静默丢弃；`sourceProvenance` 必须记录源格式与原始元数据。 | **WARN / ERROR** |
| **VAL-XFM-01** | 坐标转换矩阵正交性与手性 | 对任意导入转换矩阵 $C$：验证 $|\det(C_{3\times3}) - 1.0| < 10^{-5}$ 且 $\|C_{3\times3}^T C_{3\times3} - I_3\|_\infty < 10^{-5}$（禁止意外镜像反射）。 | **ERROR**（阻断） |
| **VAL-XFM-02** | IBM 与蒙皮恒等校验 | 构建 BindPose 后校验 $\|M_{\text{bind}}[i] \cdot \text{IBM}[i] - I_4\|_\infty < 10^{-4}$；在 Bind Pose 下所有蒙皮矩阵必须近似 $I_4$。 | **ERROR**（阻断） |
| **VAL-XFM-03** | 蒙皮权重归一化 | 每个顶点的 `jointWeights` 之和必须满足 $|\sum w_k - 1.0| < 10^{-3}$，且所有非零权重的 `jointIndices` 均在有效范围内。 | **ERROR**（阻断） |

---

## 3. `.uvwa` 封装与版本兼容性校验规则

| 规则 ID | 检查对象 | 校验逻辑 | 严重度 |
| :--- | :--- | :--- | :--- |
| **VAL-PKG-01** | SemVer 版本兼容性 | 检查 `schemaVersion`（`major.minor.patch`）：主版本号高于当前运行时支持的最高主版本时拒绝加载并报错；次版本/修订号兼容时允许加载。 | **ERROR**（主版本不匹配） |
| **VAL-PKG-02** | 相对路径与路径穿越防护 | 所有外部资源引用必须为规范化相对路径，严禁绝对路径、`..` 越界或外部网络 URL 直连绕过。 | **ERROR**（阻断） |
| **VAL-PKG-03** | 资源完整性（SHA-256） | 对 Manifest 中声明的每个二进制块（`.bin`/`.glb`/`.ktx2`），校验文件存在性、字节长度与 SHA-256 哈希值。 | **ERROR**（阻断） |
| **VAL-PKG-04** | 未知扩展保留（Round-Trip） | 读取含未知 `extensions` 字段的 `.uvwa` 后再写回，验证未知扩展字段内容与结构完整保留不丢失。 | **PASS 门禁** |
| **VAL-PKG-05** | ZIP 容器路径安全与防炸弹 | ZIP 归档内禁止 `..` 路径穿越、绝对路径、符号链接及反斜杠 `\`；校验单文件与总解压体积/文件数上限。 | **ERROR**（阻断） |

---

## 4. 纠错与数学/自动化验证记录

- 已通过 [verify_coord_transforms.py](file:///K:/UVW/tests/verify_coord_transforms.py) 实测验证 `VAL-XFM-01` 所要求的 VRM 0.x 与 SL Bento 转换矩阵正交性、$\det(C)=+1$、逆矩阵及 XYZW 四元数一致性（并同步修正了骨骼数量 `15+7` 与指骨连续 ID `0x0100–0x011D`）。
- 本规则集已在 Milestone 1C-0 / 1C-0.1 落地为 JSON Schema（`K:\UVW\source\avatar_core\schema\`）与 Python 3.12 校验器（`K:\UVW\tests\avatar_validator\`，`requirements.txt` 锁定 `jsonschema==4.26.0`），并区分了**输入图无环合法性**（允许非父先于子顺序与多根节点森林）与**Runtime 内部拓扑序**（强制 `parentIndex < index`）；全部 **13 项自动化测试实测通过**（`Ran 10+3=13 tests in 0.201s — OK`），详见 [AVATAR_VALIDATION_SPEC.md](file:///K:/UVW/docs/AVATAR_VALIDATION_SPEC.md)。
