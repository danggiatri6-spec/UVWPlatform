# Stage D: 服装兼容性实验报告 (`CLOTHING_COMPATIBILITY_REPORT.md`)

- **实验工具**：Blender `4.2.9 LTS` + MPFB2 `v2.0.18`（脚本：`scripts/stage_d_clothing.py`，数据：`stage_d_clothing.json`）
- **基线网格**：已装配 `UVMap_Legacy` / `UVMap_Head` / `UVMap_Body` 三通道 UV 的 `MPFB_Female_Base` 与 `MPFB_Male_Base`（均保持 `19,158` 顶点不变）

---

## 一、测试服装资产与许可证逐项核查

三套测试服装均来自 `K:\makeskinexe\assets\makehuman\packs\makehuman-system-assets\clothes\`，已逐个核查 `.mhclo` 与 `.mhmat` 文件头：

| 服装资产 | 类型 | `.mhclo` / `.mhmat` 头部许可证声明 | `basemesh` |
| :--- | :--- | :--- | :--- |
| **`female_casualsuit01`** | 女性连身休闲装 | `# This asset was explicitly released as CC0 in september 2020.` (Copyright 2020 Data Collection AB / Joel Palmius / Jonas Hauquier) | `hm08` |
| **`female_elegantsuit01`** | 女性连身礼服套装 | `# This asset was explicitly released as CC0 in september 2020.` | `hm08` |
| **`male_worksuit01`** | 男性连身工装 | `# This asset was explicitly released as CC0 in september 2020.` | `hm08` |

*(注：本 PoC 目录中的系统套装主要为连身套装；若需单独上衣/裤子/连衣裙单品验证，可在后续接入 MPFB 官方额外 CC0 服装包，其 `.mhclo` 顶点映射机制与本实验完全一致。)*

---

## 二、`.mhclo` 顶点映射机制与隐藏区域分析

1. **强依赖基础人体顶点索引（与 UV 无关）**：
   - `female_casualsuit01`：`2,197` 个服装顶点全部采用 **3 顶点重心插值映射 (`barycentric_3vert_refs = 2,197`)**，并在文件头通过 `x_scale 5399 11998`、`z_scale 962 5320`、`y_scale 791 881` 引用基础人体索引；
   - `female_elegantsuit01`：`2,205` 个 `barycentric_3vert_refs`；
   - `male_worksuit01`：`3,763` 个 `barycentric_3vert_refs`。
2. **身体隐藏区域 (`delete_verts`)**：
   - `female_casualsuit01` 声明 `304` 个隐藏区 token，`female_elegantsuit01` 声明 `283` 个，`male_worksuit01` 声明 `116` 个（对应 MakeHuman `Delete` / `Mask` 隐藏面，且自身仅使用独立 `UVMap`）。
3. **结论**：新增 `UVMap_Head` / `UVMap_Body` 并保留 `UVMap_Legacy` 后，**基础人体顶点数保持 `19,158`、UV 层保持 `['UVMap_Legacy', 'UVMap_Head', 'UVMap_Body']` 不变，三套 `.mhclo` 服装 100% 正常挂载**。

---

## 三、动作与体态 Morph 穿模实测

| 服装 | 标准站立穿模顶点数 (占比) | 抬臂 + 蹲下 / 行走穿模 (占比) | 体型 Morph (`weight/proportions/cupsize/muscle = 0.85`) + Refit 后穿模 (占比) |
| :--- | :--- | :--- | :--- |
| **`female_casualsuit01`** | `31 / 2,197` (`1.41%`) | `6 / 2,197` (`0.27%`) *(抬臂+蹲下)* | `6 / 2,197` (`0.27%`) |
| **`female_elegantsuit01`** | `7 / 2,205` (`0.32%`) | — | — |
| **`male_worksuit01`** | `0 / 3,763` (`0.00%`) | `0 / 3,763` (`0.00%`) *(行走步态)* | `0 / 3,763` (`0.00%`) |

- 渲染证据：`renders/clothing_standing.png`、`renders/clothing_arms_up_crouch.png`、`renders/clothing_morph_refit.png`。
- **关键结论**：Head/Body UV 分区改造**不会**导致 `.mhclo` 服装失效；但必须严守“不切断 Mesh、不改基础人体顶点索引”红线。
