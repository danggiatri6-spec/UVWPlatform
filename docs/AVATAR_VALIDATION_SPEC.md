# Canonical Avatar 自动化验证规范 (`AVATAR_VALIDATION_SPEC.md`)

**里程碑**：Milestone 1C-0 / 1C-0.1（质量审查通过）  
**状态**：JSON Schema 与 Python 3.12 自动化校验器已通过深度审查与全部 13 项测试（环境依赖锁定于 [requirements.txt](file:///K:/UVW/tests/avatar_validator/requirements.txt)：`Python 3.12.8`, `jsonschema==4.26.0`）

---

## 1. JSON Schema 与 Python 验证器的职责边界

JSON Schema (Draft 2020-12) 擅长静态结构、类型与局部约束，但**无法表达跨数组引用、有向无环拓扑与跨字段语义**。二者分工如下：

| 检查维度 | JSON Schema (`K:\UVW\source\avatar_core\schema\`) | Python 3.12 验证器 (`K:\UVW\tests\avatar_validator\validator.py`) |
| :--- | :--- | :--- |
| **结构与必填字段** | ✅ 校验 `identity`, `canonicalRig`, `geometry`, `skinWeights`, `materials`, `sourceProvenance` 与 15 根 Core 必选属性键 | 调用 `Draft202012Validator` 统一执行 |
| **BoneID 数值范围** | ✅ Core `1..255`、Extended `256..4095`、Custom `4096..65535` | 校验固定注册表（如 `Head == 6`, 指骨 `0x0100–0x011D`）与保留区间 `0x011E–0x01FF` |
| **BoneID 跨层级唯一性** | ❌ 无法跨 `coreMapping`/`extendedMapping`/`customBones` 去重 | ✅ `VAL-RIG-02` 全局去重校验 |
| **父子拓扑与无环顺序** | ❌ 无法校验环路与拓扑序 | ✅ `VAL-RIG-03` 区分**输入图合法性**（禁止环路/自引用/越界/负父索引 `<-1`，允许多根 `VAL-RIG-06` 与乱序无环树）与**Runtime 拓扑序**（`require_topological_order=True` 强制 `parentIndex < index`） |
| **映射策略（1:1 / N:1 / 1:N）** | ✅ `rig_mapping` 约束 `mergePolicy` 枚举 | ✅ 禁止 1:N（`VAL-MAP-01`）；N:1 仅在 `approximate + mergePolicy` 时允许（`VAL-MAP-03`），禁止无策略碰撞（`VAL-MAP-02`） |
| **jointIndex 越界与冲突** | ❌ 无法对照 `joints.length` 校验索引上界 | ✅ `VAL-MAP-01` / `VAL-RIG-05` 校验越界与多对一碰撞 |
| **Custom Rig 父骨骼存在性** | ❌ 无法校验 `parentBoneId` 是否已在当前骨架中映射 | ✅ `VAL-RIG-05` 校验 `parentBoneId` 存在性 |
| **SemVer 主版本兼容性** | ❌ 正则仅校验格式，不校验主版本策略 | ✅ `VAL-PKG-01` 校验 `major == 1` |
| **未知扩展保留** | ✅ `additionalProperties: true` + `customExtensions`/`extras` 允许未知字段 | ✅ `roundtrip_manifest()` 实测读写保留 |

---

## 2. 自动化测试结果与失败样例说明

- **运行命令**：`python K:\UVW\tests\avatar_validator\test_validator.py`
- **实测结果**：`Ran 15 tests in 0.232s — OK`（15/15 全部通过，含 `test_13` 交叉校验与 `test_14` 确定性代码生成校验）
- **覆盖样本与审查项**（`K:\UVW\tests\avatar_validator\fixtures\`）：
  - `test_00`：3 份 Schema 通过 `Draft202012Validator.check_schema`；
  - `01–04`：最小 Core、完整 Core+Extended、Custom Rig、缺失 Neck 全部 **PASS**；
  - `05–07, 09`：缺必选骨、重复 BoneID、父子环路、不兼容 SemVer 全部按预期 **FAIL**；
  - `08`：深层 JSON Round-Trip（不修改输入对象、嵌套数组、浮点精度 `0.1234567890123456`/`-1e-7`、中文/日文/Emoji Unicode）全部 **PASS**；
  - `test_10`：1:N 禁止（`VAL-MAP-01`）、N:1 无策略禁止（`VAL-MAP-02`）、N:1 显式 `approximate + mergePolicy` 允许（`VAL-MAP-03`）；
  - `test_11`：自引用/越界/负父索引拦截、多根森林允许（`VAL-RIG-06`）、乱序无环树区分输入合法性（PASS）与 Runtime 拓扑序（FAIL）；
  - `test_12`：非法资源路径（`../`、`/etc/passwd`、`C:\`）被 Schema 正则与 `VAL-PKG-02` 双重拦截。

---

## 3. 已知限制

1. 当前 Python 验证器聚焦于 Manifest JSON 与骨架拓扑/映射规则，尚未对实际 `.glb` 二进制网格缓冲区或真实 ZIP 文件体执行二进制解析（属后续导入器/打包器里程碑）。
2. 静态注册表当前覆盖 22 Core + 30 指骨 + 4 面部骨；奇幻扩展（`Ear`/`Tail`/`Wing`）在 Schema 中已预留 `0x0300+` 区间，待后续按需补入 `EXTENDED_BONE_IDS`。
