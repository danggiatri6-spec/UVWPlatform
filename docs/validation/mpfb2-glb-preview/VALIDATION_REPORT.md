# UVW MPFB2 GLB Preview — 本地验收报告 (`VALIDATION_REPORT.md`)

- **验收分支**：`feature/mpfb2-glb-morph-import`
- **验收 Commit SHA**：`2d34897a5c7718966d3db48fa3b76fc090a10ba6`（`Document 2048px preview texture budget`）
- **独立验证 Worktree**：`K:\UVW_worktrees\mpfb2-glb-preview`（未修改 `K:\UVW` 主工作区，未修改任何源码）
- **Windows 环境与硬件**：
  - OS：Microsoft Windows 10 专业版（`10.0.19041`，64 位）
  - CPU：Intel(R) Core(TM) i7-6700 CPU @ 3.40GHz
  - GPU：NVIDIA GeForce GTX 970（驱动 `32.0.15.6636`）
  - 工具链：`K:\UVW\tools\llvm-mingw\bin\clang++.exe` (Clang 23.1.6) + Ninja + vcpkg (`x64-mingw-static`)

---

## 一、第一阶段：编译与自动化测试结果

| 检查项 | 命令行 | 退出码 | 结果统计 | 日志文件 |
| :--- | :--- | :--- | :--- | :--- |
| Debug 配置与构建 | `cmake -S ... -B J:/uvw_build/mpfb2_preview_dbg ...` + `cmake --build` | `0` / `0` | 编译通过，13 条警告（12 条 `-Wmissing-field-initializers` + 1 条 `u8path` deprecated） | [`BUILD_LOGS/debug-build.txt`](BUILD_LOGS/debug-build.txt) |
| Debug CTest 全量 | `ctest --test-dir J:/uvw_build/mpfb2_preview_dbg --output-on-failure` | **`8`** | **5/7 通过，2/7 失败** | [`BUILD_LOGS/debug-ctest.txt`](BUILD_LOGS/debug-ctest.txt) |
| Release 配置与构建 | `cmake -S ... -B J:/uvw_build/mpfb2_preview_rel ...` + `cmake --build` | `0` / `0` | 编译通过，13 条警告（同上） | [`BUILD_LOGS/release-build.txt`](BUILD_LOGS/release-build.txt) |
| Release CTest 全量 | `ctest --test-dir J:/uvw_build/mpfb2_preview_rel --output-on-failure` | **`8`** | **5/7 通过，2/7 失败** | [`BUILD_LOGS/release-ctest.txt`](BUILD_LOGS/release-ctest.txt) |
| Avatar Import Tests | `J:\uvw_build\mpfb2_preview_rel\avatar_import\uvw_avatar_import_tests.exe` | **`42`** | 9/10 用例通过，**1 失败**（388/389 断言） | [`BUILD_LOGS/avatar-import-tests.txt`](BUILD_LOGS/avatar-import-tests.txt) |
| Avatar Asset Tests | `J:\uvw_build\mpfb2_preview_rel\avatar_asset\uvw_avatar_asset_tests.exe` | `0` | 全部通过 | [`BUILD_LOGS/avatar-asset-tests.txt`](BUILD_LOGS/avatar-asset-tests.txt) |
| Avatar Runtime Tests | `J:\uvw_build\mpfb2_preview_rel\avatar_runtime\uvw_avatar_runtime_tests.exe` | **`42`** | 17/18 用例通过，**1 失败**（279/280 断言） | [`BUILD_LOGS/avatar-runtime-tests.txt`](BUILD_LOGS/avatar-runtime-tests.txt) |
| Python Validator Tests | `K:\UVW\tools\python\python.exe -m unittest test_validator.py -v` | **`1`** | **14/15 通过，1 ERROR** | [`BUILD_LOGS/python-tests.txt`](BUILD_LOGS/python-tests.txt) |

### 失败测试完整信息
1. **`uvw_avatar_runtime_tests`**（Debug & Release 均失败，退出码 `42`）：
   - 用例：`15. Runtime mesh deformation applies morph deltas before multi-influence skinning`
   - 位置：`source/avatar_runtime/tests/AvatarRuntimeTests.cpp:976`
   - 失败详情：`REQUIRE_THAT( bindBuffers.tangents[0].x, WithinAbs(0.995037f, 1e-5f) )` 实际值为 `0.995086014f`（误差约 `4.9e-5f > 1e-5f`）。
2. **`uvw_avatar_import_tests`**（Debug & Release 均失败，退出码 `42`）：
   - 用例：`Real GlbVrmImporter parses binary GLB/VRM with 15 Canonical bones and skinning`
   - 位置：`source/avatar_import/tests/AvatarImportTests.cpp:423`
   - 失败详情：`REQUIRE( res.success )` 展开为 `false`。
3. **Python Validator `test_14_codegen_deterministic_regardless_of_json_order`**：
   - 位置：`tests/avatar_validator/test_validator.py:344`
   - 失败详情：`ModuleNotFoundError: No module named 'gen_canonical_registry'`（`tools/gen_canonical_registry.py` 未提交至该分支）。

---

## 二、第二阶段：真实 MPFB2 GLB 验收（`uvw_female_head_body_mat.glb`）

1. **启动与 DLL 依赖问题**：
   - **重要发现**：当前分支 `uvw_v0_viewer.exe` 未启用静态链接（缺少 `-static`），在未将 `K:\UVW\tools\llvm-mingw\bin` 加入 `PATH` 的环境中启动会弹出系统错误 `找不到 libunwind.dll`。将 `llvm-mingw\bin` 加入 `PATH` 后可正常启动并退出码为 `0`。
2. **GLB 导入与资源统计**（来自 `--verify-screenshots` 实测运行输出）：
   - `[v0_viewer] MpFb2GlbImportSucceeded`
   - `GLB Meshes: 3 | Materials: 3 | MorphTargets: 12 | Joints: 53`
   - `Mesh[0] female_casualsuit01`: `vertices=2377, indices=12708`
   - `Mesh[1] base` (`HeadMat`): `vertices=6121, indices=31860`
   - `Mesh[2] base` (`BodyMat`): `vertices=15991, indices=79056`
   - `Embedded and runtime skin image textures uploaded: 7`
3. **视觉检查与发现的真实问题**：
   - **服装穿插 / 材质串扰问题（明显异常）**：
     - 在 [`SCREENSHOTS/12-viewer-hud.png`](SCREENSHOTS/12-viewer-hud.png) 中，连衣裙（`female_casualsuit01`）表面呈现大面积肤色与蓝色斑块交错，肩部/胸部/腿侧出现明显穿插或纹理错用。
     - 在 [`SCREENSHOTS/10-body-skin-override.png`](SCREENSHOTS/10-body-skin-override.png) 中，使用仅替换 `BodySkin` 的 `SkinPackage` 后，**连衣裙（`Mesh[0]`）也同步变成了深棕色**（正常预期应仅替换 `BodyMat` 皮肤区域，不应影响 `female_casualsuit01` 服装材质）。
   - **Head / Body SkinPackage 分区替换**：
     - [`SCREENSHOTS/09-head-skin-override.png`](SCREENSHOTS/09-head-skin-override.png)：仅替换 `HeadSkin` 后，头部/面部/头发变为深色皮肤而身体保持浅色，证明 `HeadMat`（`TEXCOORD_1`）可独立于 `BodyMat` 替换。
     - [`SCREENSHOTS/10-body-skin-override.png`](SCREENSHOTS/10-body-skin-override.png)：`BodyMat` 变为深色而 `HeadMat` 保持浅色，但连衣裙同时受影响。
   - **Skeleton 与 HUD**：
     - [`SCREENSHOTS/12-viewer-hud.png`](SCREENSHOTS/12-viewer-hud.png) 显示完整 HUD（`FPS: 124.1`、`Mode: T-POSE (BindPose)`、`AvatarInstance=Ready`、53 根骨骼列表、`Morph [1/12]: base::$md-$as-$fe-$yn::1 = 0.17`）以及青色 53 骨骨架叠加。

---

## 三、第三阶段：真实截图对照表

| 编号 | 验收项目 | 截图文件 | 状态 | 说明 |
| :--- | :--- | :--- | :--- | :--- |
| 01–06 | 正面/侧面/近距离/头部纹理/身体纹理/服装特写 | — | **NOT VERIFIED** | `--verify-screenshots` 仅支持默认相机视角；本机后台会话下桌面 `PrintWindow`/`BitBlt` 被系统/前景窗口遮挡，无法在不修改源码的前提下自动截取多角度交互画面；按规范不伪造也不复用截图。 |
| 07–08 | Morph 调节前 / 调节后 | — | **NOT VERIFIED** | 同上，默认 HUD 已显示 `Morph [1/12] = 0.17`，但按键 `+` 调整权重后的实机截图未能脱离遮挡采集，故标记未验证。 |
| 09 | Head Skin 替换 | [`SCREENSHOTS/09-head-skin-override.png`](SCREENSHOTS/09-head-skin-override.png) | **PASS** | 通过 `--skin-package` + `--verify-screenshots` (`glReadPixels`) 实机捕获，Head 区域独立变深。 |
| 10 | Body Skin 替换 | [`SCREENSHOTS/10-body-skin-override.png`](SCREENSHOTS/10-body-skin-override.png) | **PARTIAL** | 实机捕获显示 Body 区域变深且 Head 保持不变，但连衣裙 `female_casualsuit01` 亦同步变深。 |
| 11 | Avatar Skeleton 显示 | — | **NOT VERIFIED** | 53 骨骨架已在 `12-viewer-hud.png` 同屏展示，未单独截取无 HUD/切换骨骼版本。 |
| 12 | Viewer HUD 和运行状态 | [`SCREENSHOTS/12-viewer-hud.png`](SCREENSHOTS/12-viewer-hud.png) | **PASS** | 通过 `--verify-screenshots` (`glReadPixels`) 实机捕获，完整显示 HUD、53 骨与人体。 |

---

## 四、第五阶段：最终验收结论

| 维度 | 结论 | 依据与说明 |
| :--- | :--- | :--- |
| **1. 编译与测试结论** | **FAIL** | Debug/Release 编译通过（`0` 错误，13 警告），但 CTest 仅 `5/7` 通过：`uvw_avatar_runtime_tests`（第 976 行）与 `uvw_avatar_import_tests`（第 423 行）均失败；Python Validator `14/15` 通过（缺 `gen_canonical_registry.py`）。 |
| **2. GLB 导入结论** | **PARTIAL** | 真实 `uvw_female_head_body_mat.glb` 成功导入（3 Mesh、3 Material、12 MorphTargets、53 Joints、7 纹理上传）；但合成 GLB 单测 `AvatarImportTests.cpp:423` 失败，且任一 glTF Node Transform / 多 Skin 支持仍受限。 |
| **3. Head / Body 贴图结论** | **PARTIAL** | 7 张贴图成功解码上传，`HeadMat` 与 `BodyMat` 可分别显示；但 `female_casualsuit01` 连衣裙出现明显穿插/蓝色斑块，且受 `BodySkin` 覆盖串扰。 |
| **4. Morph 变形结论** | **PARTIAL** | 导入器成功导入 12 个 MorphTargets，HUD 正确显示 `[1/12] = 0.17`；但 `AvatarRuntimeTests.cpp:976` 切线容差失败，且缺少 Viewer 中 Morph 权重调节前后对比截图。 |
| **5. SkinPackage 结论** | **PARTIAL** | `HeadSkin` 独立替换正常且未修改共享 `AvatarAsset`；`BodySkin` 替换导致服装 `female_casualsuit01` 一并变色，需排查材质绑定/纹理状态隔离。 |
| **6. Viewer 视觉验收结论** | **PARTIAL** | 实机 OpenGL 窗口可加载真实 MPFB2 女性人体、53 骨与 HUD，但存在无 `llvm-mingw\bin` PATH 时缺 `libunwind.dll` 启动失败、服装穿插/材质串扰、以及多视角/Morph 交互截图未完整覆盖的问题。 |

### 7. 尚未解决的问题
1. 修复 `AvatarRuntimeTests.cpp:976` 切线断言失败（`0.995086` vs `0.995037 ± 1e-5`）。
2. 修复 `AvatarImportTests.cpp:423` 合成 GLB 导入失败（`res.success == false`）。
3. 排查 `uvw_v0_viewer` 中 `female_casualsuit01` 连衣裙与 `BodyMat` 穿插及 `BodySkin` 覆盖串扰问题。
4. 为 `uvw_v0_viewer` 增加 `-static` 链接（或随产物部署 `libc++.dll`/`libunwind.dll`），消除 `libunwind.dll` 缺失弹窗。
5. 将 `tools/gen_canonical_registry.py` 纳入相关分支或修复 `test_14` 依赖。

### 8. 是否具备进入下一阶段开发的条件
- **暂不具备无条件进入下一阶段的条件（NO-GO / 需先修复阻塞项）**。必须先由项目负责人/ChatGPT 修复上述 2 个 C++ 单元测试失败、服装材质串扰与 `libunwind.dll` 运行依赖问题，并在修复后补齐多视角与 Morph 前后对比截图验收。
