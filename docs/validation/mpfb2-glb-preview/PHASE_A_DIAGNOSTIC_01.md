# UVW 阶段 A — 第一轮定点诊断报告 (`PHASE_A_DIAGNOSTIC_01.md`)

- **诊断时间**：2026-12-05 (UTC+8)
- **目标分支**：`feature/mpfb2-glb-morph-import`
- **基线 Commit SHA**：`382e2b378c8e3d3f505566a0b669083a7816e8a2`（`Correct morph tangent expectation and expose GLB import diagnostics`）
- **Worktree**：`K:\UVW_worktrees\mpfb2-glb-preview`（干净 fast-forward 更新，未修改任何源码）

---

## 1. 定点运行 `uvw_avatar_import_tests.exe "[glb]"` 诊断

### 1.1 命令与退出码
- 构建：`cmake --build J:/uvw_build/mpfb2_preview_rel --target uvw_avatar_import_tests`（退出码 `0`）
- 运行：`J:\uvw_build\mpfb2_preview_rel\avatar_import\uvw_avatar_import_tests.exe "[glb]"`（退出码 **`42`**，`1 failed`）
- 现象说明：`AvatarImportTests.cpp:423-425` 中新增的 `INFO(...)` 位于 `for` 循环局部作用域内，在执行第 426 行 `REQUIRE(res.success)` 前已离开作用域，因此 Catch2 默认输出未打印 `INFO` 内容；通过独立 scratch 诊断程序复现同一二进制 GLB 输入后取得完整诊断明细。

### 1.2 完整诊断数据
- **`ImportResult.success`**：`0`（`false`，`res.asset == nullptr`）
- **所有 `Diagnostic`**：
  1. `severity = Info (0)` | `code = IMP-OPT-NECK` | `message = Optional Core bone 'Neck' is absent; runtime will use virtual Neck anchor at Head pivot.`
  2. `severity = Error (2)` | `code = IMP-VAL-ERR` | `message = MorphTarget Body::TestSmile::0 has normalDeltas but its mesh has no base normals.`
  3. `severity = Error (2)` | `code = IMP-VAL-ERR` | `message = MorphTarget Body::TestSmile::0 has tangentDeltas but its mesh has no base tangents.`
- **最终 `AvatarAssetValidator` 失败原因**：
  - `MorphTarget Body::TestSmile::0` 含有 `normalDeltas` 与 `tangentDeltas`，但其目标 `Mesh[0]`（`Body`）未成功导入基础 `normals` 与 `tangents`。
- **失败对应的合成 GLB 测试数据根因**（`source/avatar_import/tests/AvatarImportTests.cpp:340-380`）：
  - `bufferViews` 共 15 项（索引 `0..14`），其中 `bufferView[8]` 为嵌入 PNG 图像，`bufferView[13]` 为 `baseNormals`（36 字节），`bufferView[14]` 为 `baseTangents`（48 字节）。
  - `accessors` 仅定义了 14 项（索引 `0..13`），跳过了 `bufferView[8]`，导致 `accessors[12]` 指向 `bufferView[13]`（`baseNormals`），`accessors[13]` 指向 `bufferView[14]`（`baseTangents`）。
  - 第 380 行测试 JSON 却写成了 `"NORMAL": 13, "TANGENT": 14`（错位 +1）：`NORMAL` 读到了 `VEC4` 的 `baseTangents` 而被丢弃，`TANGENT: 14` 越界不存在，最终导致 `Mesh[0]` 缺少基础法线与切线，触发 `IMP-VAL-ERR`。

---

## 2. SkinPackage 材质串扰诊断（真实 MPFB2 GLB）

测试文件：`K:\UVW\experiments\makehuman_uv_poc\glb\uvw_female_head_body_mat.glb` + `BodySkin` Override（`uvw_body_albedo_dark_1024.png`）

### 2.1 材质与语义角色表

| Material Index | Material Name | Semantic Role | `baseColorTexture.resourceId` | `texCoordSet` |
| :--- | :--- | :--- | :--- | :--- |
| `0` | `MPFB_Female_Base.female_casualsuit01` | `Clothing` | `glb.image.1` | `0` |
| `1` | `HeadMat` | `HeadSkin` | `glb.image.3` | `1` |
| `2` | `BodyMat` | `BodySkin` | `glb.image.6` | `2` |

### 2.2 Mesh / Submesh / Material / SkinOverride 命中表

| Mesh | Submesh | Material Index | Material Name | Hit `SkinOverride` |
| :--- | :--- | :--- | :--- | :--- |
| `Mesh[0]` (`female_casualsuit01`) | `Submesh[0]` | `0` | `MPFB_Female_Base.female_casualsuit01` | **NO** |
| `Mesh[1]` (`base`) | `Submesh[0]` | `1` | `HeadMat` | **NO** |
| `Mesh[2]` (`base`) | `Submesh[0]` | `2` | `BodyMat` | **YES** |

- **`BodySkin` override 的 `targetMaterialIndex`**：`2`（仅命中 `BodyMat`）。
- **Clothing mesh 使用的 `Material Index`**：`0`（`MPFB_Female_Base.female_casualsuit01`）。
- **Clothing `drawRange` 是否命中 `SkinOverride`**：**否**（`avatar.appearanceState().findSkinOverride(0) == nullptr`）。
- **几何穿插实测数据**：
  - `Mesh[0]`（`female_casualsuit01`）Bounding Box：`min=(-0.2824, 0.0769, -0.0973)`，`max=(0.2787, 1.4122, 0.1527)`，`MorphCount = 0`。
  - `Mesh[2]`（`base` Body）Bounding Box：`min=(-0.5267, -0.0273, -0.1002)`，`max=(0.5267, 1.4340, 0.3387)`，`MorphCount = 6`（每项 `defaultWeight = 0.1650`）。
  - 在躯干/胯部高度带 `y ∈ [0.65, 1.35]` 内，`Mesh[2]` 共 `9,876` 个顶点，其中 **`7,524` 个顶点（`76.2%`）在径向上位于最近 `Mesh[0]` 服装表面之外**。

### 2.3 串扰归因结论（区分 A / B / C）
- **A. 服装错误使用 `BodySkin` 纹理**：**否**。Clothing (`MatIdx = 0`) 未命中 `SkinOverride`，材质绑定与纹理查找隔离正确。
- **B. 身体网格穿过服装表面，导致看到身体皮肤**：**是（主因）**。`Mesh[2]`（Body）在默认 `0.1650 × 6` Morph 权重下发生变形膨出，而 `Mesh[0]`（Clothing）无对应 Morph Targets 保持原形，导致 `76.2%` 的躯干/胯部身体顶点穿透连衣裙表面；`10-body-skin-override.png` 中呈现的深棕色主要是穿出服装外的 `BodyMat` 皮肤本身。
- **C. UV 或纹理映射错误**：未发现因 `SkinOverride` 引起的 UV 错绑；`BodyMat` 使用 `TEXCOORD_2`、`HeadMat` 使用 `TEXCOORD_1`、`Clothing` 使用 `TEXCOORD_0`（且 `SkinPackage` 覆盖时在 `MpFb2Preview.cpp:186` 固定回退为 `texCoordSet = 0`，需注意若后续对 `HeadMat`/`BodyMat` 使用 `TEXCOORD_1`/`TEXCOORD_2` 布局的外部皮肤包时需确认 `texCoordSet` 策略）。

---

## 3. `uvw_v0_viewer.exe` 动态 DLL 依赖检查

使用 `K:\UVW\tools\llvm-mingw\bin\llvm-objdump.exe -p` 检查 `J:\uvw_build\mpfb2_preview_rel\v0_viewer\uvw_v0_viewer.exe` 与 `J:\uvw_build\mpfb2_preview_dbg\v0_viewer\uvw_v0_viewer.exe`：

- **实际列出的全部动态 DLL 依赖**（Debug 与 Release 完全一致）：
  - `OPENGL32.dll`
  - `GDI32.dll`
  - `USER32.dll`
  - `ole32.dll`
  - `KERNEL32.dll`
  - `api-ms-win-crt-stdio-l1-1-0.dll`
  - `api-ms-win-crt-string-l1-1-0.dll`
  - `api-ms-win-crt-runtime-l1-1-0.dll`
  - `api-ms-win-crt-locale-l1-1-0.dll`
  - `api-ms-win-crt-math-l1-1-0.dll`
  - `api-ms-win-crt-heap-l1-1-0.dll`
  - `api-ms-win-crt-private-l1-1-0.dll`
  - `api-ms-win-crt-convert-l1-1-0.dll`
  - `api-ms-win-crt-time-l1-1-0.dll`
  - `api-ms-win-crt-multibyte-l1-1-0.dll`
  - `api-ms-win-crt-environment-l1-1-0.dll`
  - `api-ms-win-crt-filesystem-l1-1-0.dll`
- **重点确认项**：
  - `libunwind.dll`：**不存在**
  - `libgcc_s` 系列：**不存在**
  - `libstdc++` 系列：**不存在**
  - 其他 LLVM-MinGW 运行库（如 `libc++.dll`）：**不存在**
- **结论**：当前分支 `source/v0_viewer/CMakeLists.txt:37` 已启用 `-static`，`uvw_v0_viewer.exe` 已无任何 LLVM-MinGW 动态运行库依赖。
