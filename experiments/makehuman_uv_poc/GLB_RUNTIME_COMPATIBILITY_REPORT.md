# Stage G-1: GLB 运行时兼容性深度检查报告 (`GLB_RUNTIME_COMPATIBILITY_REPORT.md`)

- **检查对象**：
  1. 单材质混合方案：`glb/uvw_female_uv_partitioned.glb`（`14,750,144` 字节）
  2. 双材质分区方案：`glb/uvw_female_head_body_mat.glb`（`14,823,136` 字节）
- **Overte Viewer 运行时检查状态**：**NOT TESTED**（本机无已编译的 `interface.exe` / Overte Viewer 二进制及 Qt/Conan 运行时环境，无法在 Overte 视口中实际加载并对比显示结果）。

---

## 一、GLB JSON 与 UV / Material / Primitive 实测对比

| 检查项目 | `uvw_female_uv_partitioned.glb`（单 Material Mix） | `uvw_female_head_body_mat.glb`（双 Material `HeadMat` + `BodyMat`） |
| :--- | :--- | :--- |
| **`TEXCOORD_0 / 1 / 2`** | 全部写入 `base` Primitive (`TEXCOORD_0`, `TEXCOORD_1`, `TEXCOORD_2`) | 全部写入 `base` 的 2 个 Primitive |
| **Material 数量与绑定** | `2` 个材质（`female_casualsuit01`, `UVW_Skin_Medium_1024`） | **`3` 个材质**（`female_casualsuit01`, `HeadMat`, `BodyMat`） |
| **`HeadMat` / `BodyMat` UV 绑定** | **失效**：单 Material 中 `ShaderNodeMix` 触发导出警告，`uvw_head_albedo_medium_1024` 被丢弃，仅保留 `uvw_body_albedo` (`texCoord: 2`) 与 `uvw_head_normal` (`texCoord: 1`) | **完全正确**：`HeadMat` 的 `baseColorTexture`、`normalTexture`、`metallicRoughnessTexture` 均绑定 **`texCoord: 1`**；`BodyMat` 均绑定 **`texCoord: 2`** |
| **Mesh 与 Primitive 拆分** | `base` 含 `1` 个 Primitive | `base` 仍为 **`1` 个 Mesh**，内部拆分为 **`2` 个 Primitive**（`prim[0] -> HeadMat` `5,310` 四边形，`prim[1] -> BodyMat` `13,176` 四边形） |
| **顶点重复 / 接缝拆分** | Blender 源 `19,158` 顶点 -> GLB `21,990` 顶点 / `36,972` 三角形（glTF 导出三角化与 UV 接缝拆分所致，属正常行为） | 同左，且 `targets_count = 8` Morph Targets 在两个 Primitive 上均完整保留 |
| **纹理引用与参数** | `5` 张内嵌 PNG，`metallicFactor=0` | `8` 张内嵌 PNG（Head/Body 独立贴图 + 服装贴图），`metallicFactor=0` |

---

## 二、结论与 Overte 兼容性边界

1. **Blender GLB 导出关键结论**：标准 glTF 2.0 不支持在单一 Material 中混合 `Head` 与 `Body` 两套 Albedo 贴图；生产级 GLB 必须采用 **`uvw_female_head_body_mat.glb` 的双 Material (`HeadMat` `texCoord:1` + `BodyMat` `texCoord:2`)**，确保不丢失贴图。
2. **Overte Viewer 对比**：**NOT TESTED**（本机无 Overte Viewer 可执行程序，待宿主环境就绪后在 `UVW-P1.1` 中补充实际加载截图与显示对比）。
