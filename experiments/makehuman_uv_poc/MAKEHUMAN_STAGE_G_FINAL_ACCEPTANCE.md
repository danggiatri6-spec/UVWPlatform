# MakeHuman / MPFB2 PoC Stage G 最终验收报告 (`MAKEHUMAN_STAGE_G_FINAL_ACCEPTANCE.md`)

- **验收日期**：2026-12-05
- **约束遵守**：未修改 `source/avatar_core/**`、`source/avatar_asset/**`、`source/avatar_runtime/**`、`source/avatar_import/**`；未开发完整 Avatar Editor；未虚构 Overte 场景测试。

---

## 一、七项最终验收结论

### 1. 哪些结果已被真实验证（跨工具/代码/实测）
- **男女基础人体拓扑 100% 一致性**（Stage G-3）：`19,158` 顶点、`18,486` 四边形、`0` 面索引差异、`0.0` UV 坐标差、`0` 权重成员差异、`9` 个同名 ShapeKey。
- **MPFB2 53 骨 Rig 接入 UVW Runtime 驱动**（Stage G-2）：通过外部 C++20 Harness 将 MPFB2 骨骼结构导入 `AvatarAsset` + `AvatarInstance`，以真实 CMU `01_01.bvh` 驱动 60 帧，所有蒙皮矩阵有限且无 NaN（`MPFB2_RUNTIME_DRIVE_OK`）。
- **6 套 CC0 `.mhclo` 服装 × 7 种动作/极端体型 Morph**（Stage G-5）：全部在 Blender BVH 穿模检测下实测通过，穿模率 `0.00%–0.59%`。
- **双材质 `HeadMat` + `BodyMat` GLB 导出与 UV 绑定**（Stage G-1）：`uvw_female_head_body_mat.glb` 正确输出 `TEXCOORD_0/1/2`、`HeadMat (texCoord:1)`、`BodyMat (texCoord:2)`、53 骨 Skin 与 8 个 Morph Targets。

### 2. 哪些结果只有 Blender 内部验证
- **颈部接缝动态渲染**（Stage G-4）：抬头、低头、60° 转头、肩/躯干弯曲、体型/头部 Morph 与深色肤色 5 组测试均在 Blender `BLENDER_EEVEE_NEXT` 内部渲染验证（`renders/g4_neck_*.png`），尚未在第三方引擎中对比。
- **纹理预算实测**（Stage G-6）：PNG 大小与生成耗时由 Blender 实测，GPU BC5/BC7 与 ASTC/ETC2 显存为按标准块压缩公式核算值。

### 3. 哪些结果已在 Overte 验证
- **无（NOT TESTED）**。本机无已编译的 Overte Viewer（`interface.exe`）与 Qt/Conan 运行时环境，无法在 Overte 中加载 `uvw_female_head_body_mat.glb` 并对比显示效果。

### 4. 哪些项目仍有风险
- **高风险**：`uvw::import::GlbImporter` 目前无法识别 MPFB2 `game_engine` 骨骼命名（`pelvis`, `upperarm_l` 等），需在 `avatar_import` 补充别名映射后才能直接消费导出的 `.glb`。
- **中风险**：真实照片级皮肤若由不同画师分绘 Head/Body，双材质下需配套边缘色彩对齐烘焙；且当前未验证 Overte 宿主中 `TEXCOORD_1`/`TEXCOORD_2` 的实际材质采样行为。

### 5. MakeHuman / MPFB2 是否适合作为 UVW 基础人体生产管线
- **适合（CONDITIONAL GO）**。其 CC0 基础拓扑极其规整、男女索引完全共享、`.mhclo` 服装生态成熟；前提是严格保留 `19,158` 顶点拓扑并只引入 CC0 资产。

### 6. 哪些模块应该由 UVW 自己实现
- **使用 MPFB2**：基础人体网格、宏细节 ShapeKey、53 骨 Rig 模板、`.mhclo` 服装生成与 Refit 工具链。
- **由 UVW 自己实现**：`UVMap_Head` / `UVMap_Body` 标准化打包管线、颈部边缘对齐烘焙器、Skin Region Schema、`GlbImporter` 多 `TEXCOORD` 与别名导入、运行期 KTX2 转码与 LOD 调度、以及 Overte 渲染桥接。

### 7. 是否可以进入 Avatar Editor 开发
- **暂不建议直接开发完整 Avatar Editor（有条件就绪）**。应先完成以下两项前置工作后再启动 Avatar Editor UI/交互开发：
  1. 在 `source/avatar_import` 补齐 MPFB2/Mixamo 别名映射与多 `TEXCOORD` 消费（解决 `DEF-01`）；
  2. 在 `UVW-P1.1` 宿主环境中完成至少 1 个双材质分区 GLB 在 **Overte Viewer** 中的实际加载与渲染验收。
