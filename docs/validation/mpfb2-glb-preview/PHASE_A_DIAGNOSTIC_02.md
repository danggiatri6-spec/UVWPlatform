# UVW 阶段 A — 第二轮定点验证与服装几何诊断 (`PHASE_A_DIAGNOSTIC_02.md`)

- **诊断时间**：2026-12-05 (UTC+8)
- **目标分支**：`feature/mpfb2-glb-morph-import`
- **基线 Commit SHA**：`bd45d213ec3a1d0bd2fd282de965280df107669c`（`Fix GLB test fixture accessor indices and diagnostics scope`）
- **Worktree**：`K:\UVW_worktrees\mpfb2-glb-preview`（干净 fast-forward 更新，未修改任何源码）

---

## 一、GLB 测试夹具修复验证（`uvw_avatar_import_tests.exe "[glb]"`）

- **构建命令**：`cmake --build J:/uvw_build/mpfb2_preview_rel --target uvw_avatar_import_tests`（退出码 `0`）
- **运行命令**：`J:\uvw_build\mpfb2_preview_rel\avatar_import\uvw_avatar_import_tests.exe "[glb]"`
- **实际退出码**：**`42`**（`1 failed`：`6 passed`, `1 failed` out of `7 assertions`）
- **验证结果明细**：
  1. **`ImportResult.success`**：已通过（`res.success == true`）。
  2. **Diagnostic 输出作用域**：已修复！失败时 Catch2 正确打印了 `IMP-OPT-NECK: Optional Core bone 'Neck' is absent; runtime will use virtual Neck anchor at Head pivot.`。
  3. **当前失败点**（`source/avatar_import/tests/AvatarImportTests.cpp:435`）：
     ```text
     REQUIRE( res.asset->skinning[0].vertexInfluences(0).size() == 2 )
     with expansion:
       1 == 2
     ```
     - **原因**：`bd45d21` 修复了第 380 行 `"NORMAL": 12, "TANGENT": 13`，但同一 `accessors` 数组因跳过 `bufferView[8]`（PNG 图像）造成的偏移仍影响第 380 行 `"JOINTS_1": 9, "WEIGHTS_1": 10`——实际 `accessors[8]` 对应 `bufferView[9]` (`JOINTS_1`)、`accessors[9]` 对应 `bufferView[10]` (`WEIGHTS_1`)，导致 `JOINTS_1` 读到了 `WEIGHTS_1`、`WEIGHTS_1` 读到了 `IBM`（`MAT4`），第二组蒙皮权重被丢弃。
  4. **基础 `NORMAL`/`TANGENT` 与 Morph `POSITION`/`NORMAL`/`TANGENT`**：由于测试在第 435 行提前中止，第 448–466 行的相关断言尚未执行；但从 `res.success == true`（通过了 `AvatarAssetValidator`，不再报 `IMP-VAL-ERR`）可知基础 `NORMAL`/`TANGENT` 已成功导入。

---

## 二、服装与身体几何关系重新审查（`uvw_female_head_body_mat.glb`）

### 2.1 Morph 权重来源与语义
直接解析 GLB 原始 JSON（未修改任何默认值）：
- **`Mesh[0]` (`female_casualsuit01`)**：`weights = None`，`targetNames = None`，`targets = 0`。
- **`Mesh[1]` (`base`，含 `Prim[0]` `HeadMat` 与 `Prim[1]` `BodyMat`)**：
  - `mesh.weights`：`[0.16500000655651093, 0.16500000655651093, 0.16500000655651093, 0.16500000655651093, 0.16500000655651093, 0.16500000655651093, 0.5, 0.5]`
  - `extras.targetNames`：
    1. `$md-$as-$fe-$yn` (`0.165`)
    2. `$md-$as-$ma-$yn` (`0.165`)
    3. `$md-$ca-$fe-$yn` (`0.165`)
    4. `$md-$ca-$ma-$yn` (`0.165`)
    5. `$md-$af-$fe-$yn` (`0.165`)
    6. `$md-$af-$ma-$yn` (`0.165`)
    7. `$md-universal-$fe-$yn-$av$mu-$av$wg` (`0.5` — 无 `POSITION` 增量，被 `GlbVrmImporter` 过滤)
    8. `$md-universal-$ma-$yn-$av$mu-$av$wg` (`0.5` — 无 `POSITION` 增量，被 `GlbVrmImporter` 过滤)
  - **Node 权重与变换**：`Node[53]` (`Cloth_female_casualsuit01`) 与 `Node[54]` (`MPFB_Female_Base`) 均无 `node.weights`（不覆盖 `mesh.weights`），且 `T=None, R=None, S=None`。
  - **`AvatarInstance` 最终生效权重**：前 6 个 Morph 均以 `defaultWeight = 0.1650` 同时生效。这 6 项是 MakeHuman 的**亚/欧/非 × 女/男青年宏观体型混合基**（权重和 `6 × 0.165 = 0.99 ≈ 1.0`，属于同一体型空间的凸组合权重，而非互斥开关）。

### 2.2 三角形表面最近点几何测量
- **测量方法**：
  - 统一在模型空间下使用 Ericson 点到三角形最近点算法计算 `Mesh[2]`（`base` Body）顶点到 `Mesh[0]`（`female_casualsuit01`）全部 `4,236` 个三角形的最短带符号距离 `signedDist = dot(p_body - q_closest, n_pseudo)`（面内取面法线、边上取邻接面平均法线、顶点取角度加权伪法线）。
  - 范围限定在连衣裙覆盖的躯干/胯部区间 `y ∈ [0.15, 1.38]` 且 `|x| <= 0.20`（排除头部、前臂、手部及裙摆以下小腿/脚部）。
  - **拓扑与边界说明**：`Mesh[0]` 存在 **`506` 条开放边界边**（领口、无袖袖笼、裙摆底边）以及 **`716 / 4,236`（`16.9%`）个内向/双层折边面**（`outwardFaces = 3,520`）。为避免开放边界导致内外侧符号翻转，最近点落在开放边界边/边界顶点上的 Body 顶点已单独剔除（`skipBnd`）。即使如此，无袖袖笼边缘附近仍包含少量肩/腋下裸露皮肤顶点（造成 `maxOut ≈ 0.16–0.17m` 的边界极值）。

| 测试状态 | 有效检测顶点数 (`skipBnd`) | 穿出表面顶点数及比例 (`> +1mm`) | 表面附近 (`±1mm`) | 服装内侧 (`< -1mm`) | 最大突出距离 | 穿出区域分布 (`chest / torso / hip`) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Default (`6 × 0.165`)** | `5,434` (`175`) | **`2,278 (41.9%)`** | `757` | `2,399` | `0.1695 m` | `626 / 365 / 1,287` |
| **BindPose (全 `0.0`)** | `5,343` (`116`) | `2,541 (47.6%)` | `260` | `2,542` | `0.1682 m` | `590 / 550 / 1,401` |
| `$md-$as-$fe-$yn` `@0.165` | `5,586` (`158`) | `2,290 (41.0%)` | `297` | `2,999` | `0.1644 m` | `318 / 427 / 1,545` |
| `$md-$as-$fe-$yn` `@1.000` | `5,809` (`232`) | `3,066 (52.8%)` | `160` | `2,583` | `0.1625 m` | `265 / 820 / 1,981` |
| `$md-$as-$ma-$yn` `@0.165` | `5,428` (`125`) | `2,354 (43.4%)` | `282` | `2,792` | `0.1684 m` | `468 / 476 / 1,410` |
| `$md-$as-$ma-$yn` `@1.000` | `5,598` (`137`) | `2,693 (48.1%)` | `152` | `2,753` | `0.1617 m` | `711 / 476 / 1,506` |
| `$md-$ca-$fe-$yn` `@0.165` | `5,444` (`157`) | `2,436 (44.7%)` | `359` | `2,649` | `0.1647 m` | `502 / 469 / 1,465` |
| `$md-$ca-$fe-$yn` `@1.000` | `5,692` (`228`) | `2,803 (49.2%)` | `290` | `2,599` | `0.1716 m` | `511 / 322 / 1,970` |
| `$md-$ca-$ma-$yn` `@0.165` | `5,175` (`146`) | `2,560 (49.5%)` | `197` | `2,418` | `0.1674 m` | `660 / 583 / 1,317` |
| `$md-$ca-$ma-$yn` `@1.000` | `4,615` (`220`) | `2,914 (63.1%)` | `152` | `1,549` | `0.1700 m` | `1,086 / 786 / 1,042` |
| `$md-$af-$fe-$yn` `@0.165` | `5,365` (`124`) | `2,582 (48.1%)` | `261` | `2,522` | `0.1647 m` | `618 / 537 / 1,427` |
| `$md-$af-$fe-$yn` `@1.000` | `5,410` (`189`) | `2,954 (54.6%)` | `297` | `2,159` | `0.1740 m` | `642 / 426 / 1,886` |
| `$md-$af-$ma-$yn` `@0.165` | `5,054` (`159`) | `2,548 (50.4%)` | `153` | `2,353` | `0.1675 m` | `652 / 618 / 1,278` |
| `$md-$af-$ma-$yn` `@1.000` | `4,242` (`169`) | `2,587 (61.0%)` | `125` | `1,530` | `0.1721 m` | `932 / 780 / 875` |

- **几何结论**：在 `Default (6 × 0.165)` 下，有 `757` 个身体顶点贴合在服装表面 `±1mm` 内（是 `BindPose` `260` 个的近 3 倍），说明 `female_casualsuit01` 原本就是贴近中性混合体型制作的超紧身网格，且本身在胸、腹、胯部存在大量与身体表面紧贴/微穿插的顶点；在渲染器未做遮挡剔除（Body Mask）的情况下，直接绘制两层紧贴网格必然导致身体穿出与 Z-fighting 斑块。

### 2.3 服装适配方案评估（本轮不实施）

| 方案 | 变形质量 | 运行性能 | 资源制作成本 | 未来服装兼容性 |
| :--- | :--- | :--- | :--- | :--- |
| **A. 为服装生成匹配的 Morph Targets** | 高（与身体严格同源） | 极高（直接复用现有 Morph 管线） | 高（每件新服装都需预烘焙全套体型 Morph） | 较差（第三方非 MakeHuman 服装无对应 Morph） |
| **B. 根据身体 Morph 对服装做表面适配 (`.mhclo` Refit / 绑定)** | 高（MakeHuman `.mhclo` 原生即三顶点质心绑定） | 中（加载/换装时 CPU Refit 一次，或需预计算绑定表） | 低（直接复用现有 `.mhclo` 生态） | 好（适合所有 `.mhclo` 服装） |
| **C. 使用服装遮挡区域隐藏身体内部面 (Alpha/Body Mask)** | 高（彻底消除躯干穿模与 Z-fighting） | 极高（减少内部被遮挡三角形光栅化，或仅需 1D/掩码） | 低（按服装预设或 UV 掩码标记） | **最好**（正交于 Morph，可与 B 组合使用） |
| **D. 身体与服装标准体型参数统一适配系统** | 最高（长期工程方案） | 高 | 最高（需建立 UVW 统一参数化标准与编译管线） | 最好（UVW 长期官方路线，但当前阶段过重） |

- **综合建议**：短期/中期推荐 **B（加载期/编译期 `.mhclo` 适配）+ C（Body Mask 隐藏被遮挡身体内面）** 组合。

---

## 三、SkinPackage UV 检查

- **`HeadMat` (`Material[1]`)**：
  - 原始 `texCoordSet`：**`1`**（`TEXCOORD_1`）
  - `Mesh[1]` (`6,121` 顶点) UV 通道存在性与范围：
    - `TEXCOORD_0`：`6,121` 个，`min=(0.0118, 0.0124)`，`max=(0.9935, 0.9881)`（MakeHuman 原始全图 UV）
    - `TEXCOORD_1`：`6,121` 个，`min=(0.0000, 0.0400)`，`max=(0.9479, 1.0000)`（UVW Head 分区 UV）
    - `TEXCOORD_2`：`6,121` 个，`min=(0.0000, 0.0200)`，`max=(0.5735, 1.0000)`
- **`BodyMat` (`Material[2]`)**：
  - 原始 `texCoordSet`：**`2`**（`TEXCOORD_2`）
  - `Mesh[2]` (`15,991` 顶点) UV 通道存在性与范围：
    - `TEXCOORD_0`：`15,991` 个，`min=(0.0092, 0.0078)`，`max=(0.9909, 0.9904)`（MakeHuman 原始全图 UV）
    - `TEXCOORD_1`：`15,991` 个，`min=(0.0000, 0.0805)`，`max=(0.9600, 1.0000)`
    - `TEXCOORD_2`：`15,991` 个，`min=(0.0000, 0.0219)`，`max=(0.8600, 1.0000)`（UVW Body 分区 UV）
- **`MpFb2Preview.cpp:186` 覆盖行为检查**：
  - `MpFb2Preview.cpp:186` 在命中 `SkinOverride` 时硬编码 `texCoordSet = 0;`（注释称 `SkinPackage v1 uses the target Head/Body material's primary UV layout`）。
  - **核查结论**：对遵循 MakeHuman 原始 `TEXCOORD_0` 的旧皮肤包，使用 `0` 符合预期；但对于 UVW 专属分区皮肤包（`uvw_head_albedo_*` / `uvw_body_albedo_*`，按 `TEXCOORD_1` / `TEXCOORD_2` 烘焙），强行切回 `TEXCOORD_0` 会导致 UV 采样错位（纯色皮肤包掩盖了该问题，五官/细节纹理会立即暴露）。建议后续由 `SkinPackage` 元数据或材质原始 `texCoordSet` 决定采样通道。

---

## 四、本轮未完成事项

1. `AvatarImportTests.cpp:380` 仍存在 `"JOINTS_1": 9, "WEIGHTS_1": 10` 索引错位，待 ChatGPT 修复（本轮按要求未修改源码）。
2. 本轮未执行全量构建、全量 CTest 及 Viewer 截图回归。
