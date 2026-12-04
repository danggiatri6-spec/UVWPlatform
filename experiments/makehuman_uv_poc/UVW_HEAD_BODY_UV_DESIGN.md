# Stage B: UVW Head / Body UV 分区设计报告 (`UVW_HEAD_BODY_UV_DESIGN.md`)

- **实验工具**：Blender `4.2.9 LTS` + MPFB2 `v2.0.18`（脚本：`scripts/stage_be_uv_and_seam.py`，数据：`stage_be_metrics.json`）
- **基线网格**：`MPFB_Female_Base` & `MPFB_Male_Base`（均为 `19,158` 顶点，`13,380` `body` 皮肤顶点）

---

## 一、三通道 UV 布局设计（不切断 Mesh、不改顶点索引）

保留 MakeHuman 原始拓扑与顶点索引完全不变，在 Mesh 上建立 3 个逻辑 UV Channel：

1. **UV Set 0 (`UVMap_Legacy`)**：100% 原样保留 MakeHuman 原始 UV，用于：
   - 兼容历史 MakeHuman 皮肤资产；
   - 作为 **Clothing Mask UV** 兼容 `.mhclo` / `.mhmat` 服装隐藏面与遮罩。
2. **UV Set 1 (`UVMap_Head`)**：覆盖 **Face、Ears、Scalp、Neck Upper**（`z_norm >= 0.815`，共 `4,496` 面），重打包至 `[0.04, 0.96]^2`（主头颈 `[0.04, 0.78]×[0.04, 0.96]` + 双耳 `[0.80, 0.96]×[0.48, 0.94]`）。
3. **UV Set 2 (`UVMap_Body`)**：覆盖 **Neck Lower、Torso、Arms、Hands、Legs、Feet**（`z_norm <= 0.855`，共 `9,156` 面），重打包至 `[0.02, 0.98]^2`。
4. **颈部过渡带（Neck Transition Band）**：`z_norm ∈ [0.815, 0.855]` 区域共 **`274` 个重叠四边形** 同时存在于 `UVMap_Head` 与 `UVMap_Body` 中，并配合顶点属性 `UVW_NeckBlend`（`0.0 -> 1.0` 线性渐变）实现跨分区无缝融合。

---

## 二、UV 质量实测指标（`stage_be_metrics.json`）

| UV Channel | 覆盖面数 | 3D 表面积 (m²) | UV 空间利用率 | 面积拉伸变异系数 (`stretch_cv`, 越低越均匀) |
| :--- | :--- | :--- | :--- | :--- |
| **`UVMap_Legacy`（整身）** | `13,378` | `1.6097` | `62.41%` | `1.3619` |
| **`UVMap_Head`** | `4,496` | `0.2244` | `48.01%` | **`0.8235`** |
| **`UVMap_Body`** | `9,156` | `1.4505` | `46.65%` | **`0.5133`** |

- **关键观察**：分区后拉伸变异系数显著降低（Body 降至 `0.5133`，降低约 62%），且面部独立占用整张 `1024×1024` 贴图后，有效像素密度约为原 `2048×2048` 整体图集（头部仅占 ~23.5% 面积）的 **~2.1 倍**；未出现跨岛非法重叠。

---

## 三、多 UV Channel vs 独立 Mesh Material 布局成本对比

| 维度 | 方案 A：3 个 UV Channel + 单 Material (`UVW_NeckBlend`) | 方案 B：2 个独立 Material Slot (`HeadMat` / `BodyMat`) |
| :--- | :--- | :--- |
| **Draw Call 成本** | **1 次/角色**（单材质合批友好） | **2 次/角色**（多角色同屏 Draw Call 翻倍） |
| **颈部接缝控制** | **平滑梯度混合**（`274` 面过渡带可消除硬边） | 硬多边形边界，转头或纹理微差易现接缝（除非加第 3 个过渡材质） |
| **glTF / GLB 兼容性** | glTF 2.0 支持 `TEXCOORD_0/1/2`，但部分轻量查看器只读前 2 套 UV；且自定义顶点属性混合需扩展 Shader | **100% 原生兼容标准 glTF/PBR 查看器**，无需自定义多 UV 混合 Shader |
| **动态换肤/换头** | 需绑定两套贴图到同一材质槽 | 可直接独立替换 `HeadMat` 贴图，解耦最彻底 |

**设计建议**：**运行期资产层保留 `UVMap_Legacy` + `UVMap_Head` + `UVMap_Body` 三通道元数据**；若导出给不支持 `TEXCOORD_2` 或自定义混合 Shader 的通用 GLB 查看器（如 Stage F 验证），**物理渲染材质可采用 `HeadMat` + `BodyMat`（各使用 `TEXCOORD_0`/`TEXCOORD_1`）**，并在 UVW 自研/Overte 定制皮肤 Shader 中再启用单材质 `UVW_NeckBlend` 过渡。
