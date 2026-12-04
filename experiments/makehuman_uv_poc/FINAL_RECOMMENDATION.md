# MakeHuman / MPFB 基础人体 UVW 皮肤分区与服装兼容性 PoC 总结与建议 (`FINAL_RECOMMENDATION.md`)

- **决策结论**：**CONDITIONAL GO**（有条件通过 — 技术路线可行，但必须满足下方约束后再进入正式 Avatar 资产标准与 Runtime 开发）
- **实验目录**：`experiments/makehuman_uv_poc/`
- **基线验证环境**：Blender `4.2.9 LTS` + MPFB2 `v2.0.18`（所有结论均来自真实 Blender 网格审计、EEVEE Next 渲染截图、BVH 穿模测量与 GLB 导出回环验证）

---

## 一、十项核心架构问题明确回答

1. **MakeHuman 原始人体是否适合建立独立 Head / Body UV？**
   - **适合**。实测男女共享 `19,158` 顶点基线（`13,380` `body` 皮肤顶点），原始 `UVMap` 中头部仅占 ~23.5% 图集面积且整体拉伸变异系数高达 `1.3619`；拆分出 `UVMap_Head` 与 `UVMap_Body` 后，拉伸变异系数分别降至 `0.8235` 与 `0.5133`，`1024×1024` 头部有效像素密度约为原 `2048×2048` 整体图集的 `2.1` 倍。
2. **应采用多 UV Channel，还是独立 Material / 纹理布局？**
   - **推荐“资产层保留三 UV Channel + 渲染层双 Material Slot 过渡”混合方案**：
     - **资产层**：保留 `UVMap_Legacy`（`TEXCOORD_0`）、`UVMap_Head`（`TEXCOORD_1`）、`UVMap_Body`（`TEXCOORD_2`）；
     - **通用 GLB/glTF 渲染兼容**：标准 glTF 2.0 单 Material 无法混合两套 Albedo（Stage F 实测触发警告并退化为单图），因此通用 GLB 导出与标准 Viewer 需使用 **双 Material Slot（`HeadMat` + `BodyMat`）**；在 UVW 自研/Overte 皮肤着色器中再可选升级为单 Material `UVW_NeckBlend` 混合。
3. **能否在不改变人体拓扑和顶点索引的情况下实现？**
   - **可以（100% 实测通过）**。全程未切断 Mesh，男女基础人体保持 `19,158` 顶点与原始索引顺序完全不变。
4. **是否会影响 MHCLO 服装适配？**
   - **不会，前提是不改顶点索引**。实测 3 套 CC0 `.mhclo` 服装全部使用 `barycentric_3vert_refs` 与基础人体索引锚点（如 `5399`、`11998`），挂载、站立、抬臂蹲下、行走与体型 Morph 重适配（`0.00%–1.41%` 穿模率）均正常，且人体三通道 UV 保持完整。
5. **颈部接缝能否可靠解决？**
   - **在着色器混合方案下可靠解决（Stage E 实测通过）**；在通用 GLB 双 Material 方案下，**有条件解决**——必须在资产制作管线中强制执行颈部边缘 `16–32 px` 颜色匹配与羽化烘焙。
6. **1024×1024 的 Head / Body 纹理是否满足实际视觉要求？**
   - **满足桌面端标准社交距离与特写需求**。其面部等效像素密度高于原 `2048×2048` 整体图集，且支持头部独立换肤无需重传身体。
7. **对移动端和桌面端的显存、加载时间分别有什么影响？**
   - **桌面端**：`1024` 分区组约 `26.60 MB` 未压缩 RGBA8（BC7/BC5 压缩后 `~6.65 MB`），比 `2048` 单图集（`47.88 MB` 未压缩）**节省 44.4% 显存**。
   - **移动端**：若误用 `2048` 分区会暴涨至 `90.44 MB`（**+88.9%**），不可接受；移动端必须默认降级为 `512×512`（未压缩 `6.65 MB`，压缩 `~1.66 MB`）并使用 KTX2/ASTC。
8. **是否值得将这套方案作为 UVW 正式 Avatar 资产标准？**
   - **值得（CONDITIONAL GO）**。但需配套 `KTX2` 压缩、颈部边缘烘焙规范与双 Material / 定制 Shader 约定。
9. **是否需要建立独立的 UVW Skin Region Schema？**
   - **需要**。需在 Schema 中显式声明 `UVChannelRole`（`LegacyMask=0`、`Head=1`、`Body=2`）、`NeckTransitionBand`（`z_norm` 或顶点权重属性名）以及分辨率预算档位（`Mobile512` / `Desktop1024`）。
10. **哪些能力需要 UVW 自行开发，哪些可以直接利用 MPFB？**
    - **可直接利用 MPFB**：CC0 基础人体网格（`19,158` 顶点）、宏细节/ShapeKey 体系、`game_engine` 53 骨 Rig、`.mhclo` 重心映射与 `delete_verts` 服装重适配工具链。
    - **需要 UVW 自行开发**：`UVMap_Head` / `UVMap_Body` 自动重映射管线、颈部边缘颜色对齐烘焙工具、Skin Region Schema、`GlbVrmImporter` 对多 `TEXCOORD` 与内嵌纹理的完整支持、运行期 KTX2 转码与 LOD 调度。

---

## 二、进入正式开发前的 4 项前提条件（CONDITIONAL GO 门禁）

1. **禁止使用非 CC0 皮肤资产**：Stage A 核查发现 MakeHuman 部分社区皮肤（如 `blindsaypatten_uniform_skin_texture.mhmat`）为 `AGPLv3` 许可，正式管线必须建立许可证白名单（仅允许 `CC0` / 自研贴图）。
2. **明确 glTF 导出材质策略**：通用 GLB 必须采用 `HeadMat` + `BodyMat`（双材质槽）+ 颈部边缘对齐烘焙，避免单材质 Mix 节点在标准 glTF 查看器中丢失第二张贴图。
3. **锁定 `1024×1024` 桌面默认上限与 `512×512` 移动 LOD**，禁止默认开启双 `2048×2048`。
4. **严格保留 `19,158`（及 `body` `13,380`）基础拓扑与 `UVMap_Legacy`**，确保所有 `.mhclo` 服装零破坏兼容。

---

## 三、交付物索引

- **报告（6+1 份）**：
  - [BASE_MESH_UV_AUDIT.md](file:///K:/UVW/experiments/makehuman_uv_poc/BASE_MESH_UV_AUDIT.md)
  - [UVW_HEAD_BODY_UV_DESIGN.md](file:///K:/UVW/experiments/makehuman_uv_poc/UVW_HEAD_BODY_UV_DESIGN.md)
  - [TEXTURE_BUDGET_BENCHMARK.md](file:///K:/UVW/experiments/makehuman_uv_poc/TEXTURE_BUDGET_BENCHMARK.md)
  - [CLOTHING_COMPATIBILITY_REPORT.md](file:///K:/UVW/experiments/makehuman_uv_poc/CLOTHING_COMPATIBILITY_REPORT.md)
  - [NECK_SEAM_TEST_REPORT.md](file:///K:/UVW/experiments/makehuman_uv_poc/NECK_SEAM_TEST_REPORT.md)
  - [GLB_EXPORT_VALIDATION.md](file:///K:/UVW/experiments/makehuman_uv_poc/GLB_EXPORT_VALIDATION.md)
  - [FINAL_RECOMMENDATION.md](file:///K:/UVW/experiments/makehuman_uv_poc/FINAL_RECOMMENDATION.md)
- **Blender 工程与 GLB**：`assets/base_male_female.blend`、`assets/uvw_uv_partitioned.blend`、`assets/uvw_clothed_for_glb.blend`、`glb/uvw_female_uv_partitioned.glb`
- **自动化脚本与数据**：`scripts/stage_a_audit.py`、`scripts/stage_be_uv_and_seam.py`、`scripts/stage_d_clothing.py`、`scripts/stage_f_glb_export.py` 及对应 JSON 测量结果
- **渲染截图**：`renders/neck_seam_neutral.png`、`renders/neck_seam_head_turn_nod.png`、`renders/neck_seam_dark_tone.png`、`renders/clothing_standing.png`、`renders/clothing_arms_up_crouch.png`、`renders/clothing_morph_refit.png`
