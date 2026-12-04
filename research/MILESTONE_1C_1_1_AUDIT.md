# Milestone 1C-1.1 — Canonical Bone Registry 最终审查报告 (`MILESTONE_1C_1_1_AUDIT.md`)

**审查范围**：`CanonicalBoneRegistry`、`CanonicalRigBinding`、`CanonicalReferencePose`、`gen_canonical_registry.py`、`canonical_bones.json` 及 `avatar_validator`  
**审查结论**：发现并修复 2 项真实工程缺陷（非对称实际骨架误拦截、代码生成顺序确定性），全部 C++ 与 Python 自动化测试通过。

---

## 1. 五项核心审查实测结果

### 1.1 BoneID 稳定性
- 已发布 `BoneID`（Core `1..25`、Extended `0x0100–0x011D`, `0x0200–0x0203`）永久固定于 [canonical_bones.json](file:///K:/UVW/source/avatar_core/schema/canonical_bones.json)，**永不重新分配、不复用已废弃 ID、不依赖数组排序、修改显示名不改变 ID**。

### 1.2 Custom Bone ID 与命名空间规则
- **合法范围**：首期分配区间 `0x1000 – 0xFFFF`（`4096 – 65535`，与 16 位蒙皮/索引表兼容）；`BoneID` 本身采用 `uint32_t` 类型，若未来单角色自定义骨骼超过 61,440 根，保留 `0x10000 – 0xFFFFFFFF` 向上扩展而不破坏现有 ID。
- **同 Avatar 冲突检测**：`CanonicalRigBinding::addCustomBone` 与 Python `VAL-RIG-02`/`VAL-RIG-05` 严格拦截重复 `BoneID` 或重复 `JointIndex`。
- **多扩展命名空间**：推荐采用 `<namespace>:<boneName>`（如 `hair:tail_01`、`cloth:tail_01`）隔离不同服装/插件模块的骨骼命名冲突。

### 1.3 Reference Pose 与 Bind Pose 边界
- `BindPose` 保存实际资产蒙皮用的 `localBindTransform` 与 $\text{IBM}$（忠实保留 A-Pose 等原始绑定）；
- `CanonicalReferencePose` 保存标准 T-Pose 参考或从实际骨架捕获的语义方向（`buildFromSkeleton` 仅读取骨架并附加 `referenceDirection`，**绝对不修改或覆盖 `BindPose` 与 `IBM`**）。

### 1.4 左右骨骼对称规则（修复 1 项真实缺陷）
- **发现问题**：原 `ReferencePoseValidator::validate()` 在 `binding != nullptr` 时也强制执行了左右 X 轴镜像对称检查，导致合理左右不对称的实际导入骨架会被误判为非法。
- **已修复**：新增 `bool enforceSymmetry = false` 参数，仅当校验标准 Canonical T-Pose（`binding == nullptr` 或显式开启 `enforceSymmetry == true`）时强制对称；实际 Avatar 骨架允许合理的左右不对称。

### 1.5 代码生成确定性（修复 1 项增强）
- **已增强**：[gen_canonical_registry.py](file:///K:/UVW/tools/gen_canonical_registry.py) 按 `id` 排序后再生成 `CanonicalBoneTable.generated.hpp`，并写入 `kCanonicalRigVersion` 与 `kCanonicalGeneratorVersion = "1.0.0"`。即使 `canonical_bones.json` 中骨骼数组顺序被打乱，重复生成输出仍**逐字节完全一致**。

---

## 2. 实测验证结果

- **C++20 增量构建与 CTest**：
  - `All tests passed (825 assertions in 11 test cases)`（`1/1 Test #1: uvw_avatar_core_tests ... Passed 0.10 sec`，0 Warning）
  - 新增测试用例覆盖：已存在 `BoneID`/`JointIndex` 不可重分配、Custom ID 冲突、多命名空间 Custom 骨骼共存、`ReferencePose` 不篡改 `BindPose/IBM`、非对称实际骨架合法通过。
- **Python 3.12 自动化测试**：
  - `Ran 15 tests in 0.232s — OK`
  - 新增 `test_14_codegen_deterministic_regardless_of_json_order` 验证重复生成及 JSON 乱序生成逐字节一致。

---

## 3. 未解决问题

1. Custom Bone 命名空间前缀（`<namespace>:<name>`）当前在规范中作为推荐约定，尚未在 JSON Schema 中强制加正则限制（避免影响现有无前缀测试命名，待导入器阶段按需开启）。
2. 奇幻扩展骨（`0x0300–0x0327`）仍待后续扩展阶段写入 `canonical_bones.json`。
