# Stage F: GLB 导出与兼容验证报告 (`GLB_EXPORT_VALIDATION.md`)

- **导出工具**：Blender `4.2.9 LTS` glTF 2.0 导出器（脚本：`scripts/stage_f_glb_export.py`，数据：`stage_f_glb.json`）
- **导出产物**：`glb/uvw_female_uv_partitioned.glb`（`14,750,144` 字节 / `14.07 MB`，含 `5` 张内嵌图像与 `5` 个纹理）

---

## 一、GLB 结构与回环导入核验（`stage_f_glb.json`）

| 检查项 | 导出前源模型 (`.blend`) | GLB 内部结构 (`stage_f_glb.json`) | Blender 回环导入结果 | 验证结论 |
| :--- | :--- | :--- | :--- | :--- |
| **人体 Mesh 拓扑** | `19,158` 顶点 / `18,486` 四边形 | `base` 网格（三角化 + UV 接缝拆分） | `21,990` 顶点 / `36,972` 三角形 | 正常（glTF 2.0 必须三角化并在 UV 接缝处拆分顶点） |
| **UV Channel** | `UVMap_Legacy`, `UVMap_Head`, `UVMap_Body` | `TEXCOORD_0`, `TEXCOORD_1`, `TEXCOORD_2` | `UVMap`, `UVMap.001`, `UVMap.002`（3 层完整保留） | **3 套 UV 均成功写入 GLB**（注：glTF 不保留 UV 层名称，仅保留索引顺序 `0/1/2`） |
| **骨骼与权重** | `53` 骨骼 `game_engine` Rig | `1` 个 Skin，`56` 节点，`JOINTS_0` + `WEIGHTS_0`（4 权重归一化） | `MPFB_Female_Base.rig`（`53` 骨骼），`53` 顶点组 | **通过** |
| **Morph Target** | `Basis` + `UVW_MorphTest` + 宏细节 Shape Keys | `targets_count = 8` | `shape_key_count = 9` | **通过** |
| **服装导出** | `Cloth_female_casualsuit01`（`2,197` 顶点） | `female_casualsuit01`（`TEXCOORD_0`、`JOINTS_0`、`WEIGHTS_0`、`Material 0`） | `Cloth_female_casualsuit01`（`2,377` 顶点 / `4,236` 三角形） | **通过** |
| **Material 与贴图引用** | 1 个自定义 `ShaderNodeMix` 皮肤材质 + 1 个服装材质 | `2` 个 Material，`5` 张内嵌纹理 | `2` 个 Material | **发现关键差异（见下文）** |

---

## 二、发现的真实兼容性问题（Blender 与标准 GLB Viewer 差异）

1. **标准 glTF 2.0 PBR 不支持单材质内多贴图混合节点**：
   - 导出时 Blender glTF 导出器输出警告：`WARNING: More than one shader node tex image used for a texture. The resulting glTF sampler will behave like the first shader node tex image.`
   - **原因**：glTF 2.0 标准 `pbrMetallicRoughness` 每个 Material 只能绑定 1 张 `baseColorTexture` 与 1 张 `normalTexture`。因此，若在单 Material 中用 `ShaderNodeMix` + `UVW_NeckBlend` 混合 Head 与 Body 两张贴图，通用 GLB Viewer 只会显示第一张贴图，无法显示出颈部混合效果！
2. **对 UVW 现有 `GlbVrmImporter` 的兼容性提示**（仅静态核对，未修改 `source/avatar_import/**`）：
   - `GlbVrmImporter` 需能读取 `TEXCOORD_1`/`TEXCOORD_2`（或按双 Material Slot `HeadMat`/`BodyMat` 绑定不同 `TEXCOORD`），并在未来扩展 `sparse` accessor 与内嵌纹理加载，才能完整消费此 GLB。
