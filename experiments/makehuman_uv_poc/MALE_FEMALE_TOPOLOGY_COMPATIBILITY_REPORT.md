# Stage G-3: 男女基础网格一致性验证报告 (`MALE_FEMALE_TOPOLOGY_COMPATIBILITY_REPORT.md`)

- **验证脚本**：`scripts/stage_g3_male_female_consistency.py`
- **实测数据**：`stage_g3_consistency.json`
- **对比对象**：`MPFB_Female_Base` vs `MPFB_Male_Base`（`assets/uvw_uv_partitioned.blend`）

---

## 一、七项逐项核验结果

| 验证维度 | `MPFB_Female_Base` | `MPFB_Male_Base` | 差异统计 | 结论 |
| :--- | :--- | :--- | :--- | :--- |
| **1. 顶点数量** | `19,158` | `19,158` | `0` | **100% 一致** |
| **2. 边 / 面数量** | `37,364` 边 / `18,486` 面 | `37,364` 边 / `18,486` 面 | `0` | **100% 一致** |
| **3. Face Index 与顶点元组顺序** | `18,486` 四边形 | `18,486` 四边形 | `poly_vertex_tuple_mismatch_count = 0` | **所有面的顶点索引元组完全一致** |
| **4. UV Index 与 UV 坐标** | `UVMap_Legacy`, `UVMap_Head`, `UVMap_Body` | `UVMap_Legacy`, `UVMap_Head`, `UVMap_Body` | 三通道最大坐标差 **`0.0`** | **100% 一致** |
| **5. Bone Weight（204 顶点组）** | `204` 组（含 53 骨骼） | `204` 组（含 53 骨骼） | 成员差异顶点数 **`0`**，最大权重差 **`0.0`** | **100% 一致** |
| **6. Morph Target (Shape Keys)** | `9` 个（`Basis` + 8 个宏细节 Key） | `9` 个（完全同名） | `0` | **名称与结构 100% 一致** |
| **7. 材质分区 (`Head` vs `Body`)** | 按一致的 `z_norm` 划分 | 按一致的 `z_norm` 划分 | 拓扑索引共享 | **可直接复用同一套 UV 与材质分区规则** |

---

## 二、关键技术说明

- MakeHuman/MPFB 男女基础人体在底层共享完全一致的 `19,158` 顶点索引、面索引、UV 索引、骨骼权重与 ShapeKey 结构，性别与体型差异通过宏细节 Morph Delta 表达。因此 **UVW 只需维护一套标准化分区 UV 与 `.mhclo` 服装映射规范即可同时覆盖男女基础人体**。
