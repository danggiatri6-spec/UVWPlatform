# V0 Avatar Viewer 只读状态审计报告

- **审计时间**：2026-12-05 06:16 (UTC+8)
- **工作区与分支**：`K:\UVW`（分支 `feature/overte-live-animation-integration`，基准 `d9c8547`）
- **审计范围**：只读检查构建产物、CTest 结果、进程状态、截图输出目录及 `K:\UVW\source\v0_viewer\main.cpp` 源码；未修改源码、未启动新 Viewer 实例、未执行 Git 提交或推送。

---

## 1. 阶段状态总览（严格区分各环节）

| 环节 | 状态 | 依据与说明 |
| :--- | :--- | :--- |
| **构建成功** | **已确认成功** | Debug 与 Release 最近一次 `cmake --build` 退出码均为 `0`，均生成 `uvw_v0_viewer.exe`。 |
| **测试成功** | **已确认成功（仅核心库单测）** | Debug 与 Release 的 CTest 均 `7/7` 通过、`0` 失败；但 CTest 不涵盖 `uvw_v0_viewer.exe` 窗口、渲染或截图。 |
| **窗口启动成功** | **未验证** | 后台运行任务 `task-2723` 未完成即被取消且日志为空，无运行时输出可证明窗口正常进入主循环。 |
| **OpenGL 渲染成功** | **未验证（仅源码实现存在）** | 源码中有 `wglCreateContext` / `wglMakeCurrent` / `SwapBuffers` 调用，但尚未在运行时实测确认上下文有效与画面输出。 |
| **Avatar 可视化成功** | **未验证（仅源码实现存在）** | 源码 `renderFrame()` 中实现了 CPU 蒙皮、灰色人体代理网格与 Canonical Rig 绘制，但无真实运行截图可验证视觉结果。 |
| **截图成功** | **未成功 / 未生成** | `K:\UVW\experiments\v0_viewer_captures` 目录存在但为空，无 `.png` 也无 `.bmp` 原图。 |

---

## 2. 逐项检查结果

### 2.1 Debug 与 Release 最近一次构建退出码
- **Debug (`cmake --build J:\uvw_build\phase1_clang_dbg`)**：退出码 **`0`**
  - 编译并链接目标：`v0_viewer/CMakeFiles/uvw_v0_viewer.dir/main.cpp.obj` -> `v0_viewer\uvw_v0_viewer.exe`（`[2/2]` 完成）。
- **Release (`cmake --build J:\uvw_build\phase1_clang_rel`)**：退出码 **`0`**
  - 编译并链接目标：`v0_viewer/CMakeFiles/uvw_v0_viewer.dir/main.cpp.obj` -> `v0_viewer\uvw_v0_viewer.exe`（`[2/2]` 完成）。

### 2.2 CTest 完整测试数量、通过数量与失败数量
- **Debug (`ctest --test-dir J:\uvw_build\phase1_clang_dbg --output-on-failure`)**：
  - 总计：**7** | 通过：**7** | 失败：**0**（总耗时 `0.11 sec`）
- **Release (`ctest --test-dir J:\uvw_build\phase1_clang_rel --output-on-failure`)**：
  - 总计：**7** | 通过：**7** | 失败：**0**（总耗时 `0.08 sec`）
- 7 项测试明细（Debug 与 Release 均全部通过）：
  1. `uvw_avatar_core_tests`
  2. `uvw_avatar_asset_tests`
  3. `uvw_avatar_runtime_tests`
  4. `uvw_avatar_import_tests`
  5. `uvw_avatar_render_bridge_tests`
  6. `uvw_overte_adapter_tests`
  7. `uvw_motion_core_tests`

### 2.3 `uvw_v0_viewer.exe` 存在性、文件大小与最后修改时间
- **Debug**：`J:\uvw_build\phase1_clang_dbg\v0_viewer\uvw_v0_viewer.exe`
  - 存在：**是**
  - 文件大小：**12,040,704 字节**（约 11.48 MiB）
  - 最后修改时间：**2026/12/5 06:00:40**
- **Release**：`J:\uvw_build\phase1_clang_rel\v0_viewer\uvw_v0_viewer.exe`
  - 存在：**是**
  - 文件大小：**376,832 字节**（约 368.00 KiB）
  - 最后修改时间：**2026/12/5 06:00:45**

### 2.4 当前是否仍有 `uvw_v0_viewer.exe` 进程
- 检查命令：`Get-Process -Name "uvw_v0_viewer" -ErrorAction SilentlyContinue`
- 结果：**否**（`NO_RUNNING_PROCESS`，当前无残留进程）。

### 2.5 `K:\UVW\experiments\v0_viewer_captures` 目录状态
- 目录是否存在：**是**（`K:\UVW\experiments\v0_viewer_captures` 存在）。
- 目录内容：**为空**（`DIR_EMPTY`）。

### 2.6 `v0_tpose.png` / `v0_animated.png` 与 BMP 原图检查
- `v0_tpose.png`：**不存在**
- `v0_animated.png`：**不存在**
- `v0_tpose.bmp`：**不存在**
- `v0_animated.bmp`：**不存在**
- 说明：此前用于截图的后台命令 `task-2723` 在执行期间被取消，其任务日志为空，目录内未留下任何 `.bmp` 或 `.png` 文件。

### 2.7 `main.cpp` 中 `--verify-screenshots` 与自动退出实现检查
基于对 `K:\UVW\source\v0_viewer\main.cpp`（第 586–723 行）的只读检查：
1. **参数解析**（第 587–597 行）：在 `WinMain` 中从 `cmdLine` 查找 `--verify-screenshots`，跳过空白与引号提取目标目录到 `captureDir`。
2. **截图与状态切换**（第 689–714 行）：当 `!captureDir.empty()` 时，每次主循环渲染后递增 `frameCounter`：
   - `frameCounter == 5`：通过 `GetClientRect` 获取客户区宽高，设置 `glPixelStorei(GL_PACK_ALIGNMENT, 1)`，调用 `glReadPixels(..., GL_RGB, GL_UNSIGNED_BYTE, ...)` 并调用 `saveBmp(captureDir + "\\v0_tpose.bmp", ...)`；随后设置 `gState.motionMode = true; player.play(); player.update(0.55f, avatar);`。
   - `frameCounter == 10`：再次 `glReadPixels` 并调用 `saveBmp(captureDir + "\\v0_animated.bmp", ...)`；随后设置 `gState.running = false;` 结束 `while (gState.running)` 主循环并从 `WinMain` 返回 `0`。
3. **结论**：**源码逻辑上具备截图完成后自动退出机制**；但实际运行时尚未产出任何 BMP 文件（且 `task-2723` 在等待期间超时挂起/被取消），因此该路径**尚未在真实运行环境下验证通过**。

### 2.8 OpenGL 上下文创建与 Avatar 网格绘制检查
基于对 `K:\UVW\source\v0_viewer\main.cpp`（第 359–521 行、第 607–640 行）的只读检查：
1. **OpenGL 上下文创建**（第 607–635 行）：
   - 先创建 Win32 窗口（`CreateWindowA` + `ShowWindow`），随后调用 `GetDC(hwnd)`、`ChoosePixelFormat`、`SetPixelFormat`、`wglCreateContext(hdc)`、`wglMakeCurrent(hdc, hglrc)` 创建并绑定 OpenGL 上下文，并调用 `wglUseFontBitmapsA` 生成 HUD 字体显示列表。
   - 注：源码未检查 `ChoosePixelFormat`、`SetPixelFormat`、`wglCreateContext`、`wglMakeCurrent` 的返回值是否失败。
2. **Avatar 网格与骨骼绘制**（第 359–521 行 `renderFrame`）：
   - **CPU 蒙皮**（第 367–387 行）：读取 `avatar.poseState().poseBuffer().skinMatrices()` 与 `asset.meshes[0]` / `asset.skinning[0]` 计算 `skinnedPos` 与 `skinnedNorm`。
   - **场景与地面网格**（第 389–417 行）：设置 `glViewport`、清屏、设置透视投影与相机矩阵，用 `GL_LINES` 绘制地面参考网格。
   - **灰色代理人体网格**（第 420–440 行）：开启 `GL_DEPTH_TEST`、`GL_LIGHTING`、`GL_LIGHT0`、`GL_COLOR_MATERIAL`，以 `glColor3f(0.68f, 0.70f, 0.73f)` 和 `glBegin(GL_TRIANGLES)` 绘制蒙皮后的三角形网格。
   - **Canonical Rig 叠加层**（第 443–471 行）：在 `gState.showRig` 为真时关闭深度测试，用 `GL_LINES` 绘制骨骼连线、用 `GL_POINTS` 绘制关节点。
   - **2D HUD 与缓冲交换**（第 474–520 行）：绘制标题、FPS、运行模式、Runtime 状态、当前选中骨骼及 19 根 Canonical Rig 骨骼名称列表，最后调用 `SwapBuffers(hdc)`。
3. **结论**：Viewer **并非只创建了空窗口**，源码中已完整编写 OpenGL 上下文创建、CPU 蒙皮、Avatar 网格绘制、骨骼叠加与 HUD 绘制；但由于目前尚无成功的运行截图，**实际 OpenGL 上下文创建是否成功、画面是否正常渲染均处于“未验证”状态**。
