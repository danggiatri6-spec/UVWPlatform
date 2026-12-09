# UVW V0.2 — Avatar Runtime to Renderer Integration Audit

- **基线分支**：`feature/v0-viewer`
- **审计日期**：2026-12-05
- **审计范围**：真实数据流（Canonical Rig → AnimationGraphPlayer → RuntimePoseState / PoseBuffer → AvatarInstance → CPU Skinning → Vertex Buffer / Render Data → OpenGL Renderer → Screen）、骨骼系统、Skinning、同实例多时间点动画验证、架构边界与自动化测试。
- **审计原则**：基于源码与实测结果逐项核实，不先入为主认定链路完整，明确区分已接通部分与仍独立/占位部分。

---

## 1. 完整数据流逐项追踪

| 环节 | 源码文件 | 类名 / 函数名 | 输入数据 | 输出数据 | 实际调用关系 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **1. Canonical Rig** | `source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp`<br>`source/avatar_core/include/uvw/avatar/CanonicalBoneRegistry.hpp`<br>`source/avatar_core/src/CanonicalBoneRegistry.cpp` | `kCanonicalBoneTable`、`CanonicalBoneRegistry`、`CanonicalRigBinding::bind()` / `findJoint()` / `findBone()` | `BoneID`（`CanonicalBones::*`）与 `deformSkeleton` 的 `JointIndex` | 双向映射表（`_boneToJoint`、`_jointToBone`）、`RigCapabilities` | `createProxyHumanoidAsset()`（`source/v0_viewer/V0ProxyAvatar.hpp`）构建 19 根关节后调用 `asset->canonicalRig.bind(CanonicalBones::*, joint)` 绑定。 |
| **2. AnimationGraphPlayer** | `source/avatar_runtime/src/AnimationGraphPlayer.cpp` | `AnimationGraphPlayer::setGraph()`、`play()`、`update()`、`evaluateCurrentPose()` | `AnimationGraph`、`AnimationClip`（轨道以 `BoneID` 为目标）、`deltaSeconds`、`asset->canonicalRig`、`asset->bindPose.localTransforms()` | `AnimationLocalPose`（长度等于 `jointCount` 的局部 `Transform` 数组） | `WinMain`（`source/v0_viewer/main.cpp`）每帧调用 `player.update(dt, avatar)`；内部调用 `evaluateAnimationGraph(...)` 再调用 `target.poseState().applyLocalPose(candidate)`。 |
| **3. RuntimePoseState / PoseBuffer** | `source/avatar_runtime/src/RuntimePoseState.cpp`<br>`source/avatar_core/src/PoseBuffer.cpp` | `RuntimePoseState::applyLocalPose()`、`evaluateModelPose()`、`computeSkinMatrices()`<br>`PoseBuffer::evaluateFK()`、`computeSkinMatrices()` | `AnimationLocalPose`、`asset->deformSkeleton`、`asset->bindPose`（含 `inverseBindMatrices()`） | `PoseBuffer::_modelMatrices`（模型空间矩阵）、`PoseBuffer::_skinMatrices`（`modelMatrix * IBM`） | `applyLocalPose()` 写入 `_poseBuffer.setLocalTransform()`，依次调用 `evaluateFK()` 与 `computeSkinMatrices()`。 |
| **4. AvatarInstance** | `source/avatar_runtime/src/AvatarInstance.cpp` | `AvatarInstance::create()`、`poseState()`、`asset()` | `std::shared_ptr<const AvatarAsset>` | 就绪的 `AvatarInstance`（持有 `_asset`、`_capabilities`、`_poseState`、`_morphState`、`_appearanceState`） | `WinMain` 调用 `AvatarInstance::create(asset, &err)`；渲染前通过 `avatar.poseState().poseBuffer().skinMatrices()` 与 `modelMatrices()` 暴露姿态数据。 |
| **5. CPU Skinning** | `source/v0_viewer/V0ProxyAvatar.hpp` | `uvw::v0::computeCpuSkinning()` | `MeshData`（456 顶点）、`SkinningData`（每顶点 `SkinInfluence{jointIndex, weight}`）、`PoseBuffer::skinMatrices()` | `skinnedPos`、`skinnedNorm`（`std::vector<glm::vec3>`） | `renderFrame()`（`source/v0_viewer/main.cpp`）每帧直接调用 `uvw::v0::computeCpuSkinning(mesh, skin, skinMats, skinnedPos, skinnedNorm)`；**未经过 `AvatarRenderBridge`**。 |
| **6. Vertex Buffer / Render Data** | `source/v0_viewer/main.cpp` | `renderFrame()`（无独立 Vertex Buffer 类） | `skinnedPos`、`skinnedNorm`、`mesh.indices` | 瞬时 CPU 端向量，无 GPU VBO/VAO | **未接入 `AvatarRenderBridge` / `IAvatarRenderBackend`**，也未使用 `GL_ARRAY_BUFFER` / VBO；直接在 CPU 端持有 `std::vector<glm::vec3>`。 |
| **7. OpenGL Renderer** | `source/v0_viewer/main.cpp` | `renderFrame()` | `skinnedPos`、`skinnedNorm`、`mesh.indices`、`modelMats` | OpenGL Backbuffer 像素 | 使用固定管线立即模式 `glBegin(GL_TRIANGLES)` / `glNormal3fv` / `glVertex3fv` 提交三角形，随后用 `GL_LINES` / `GL_POINTS` 绘制骨骼叠加层及 2D HUD。 |
| **8. Screen** | `source/v0_viewer/main.cpp` | `SwapBuffers(hdc)` / `captureBackbufferBmp()` | OpenGL Backbuffer | 窗口显示画面 / `v0_tpose.bmp`、`v0_animated.bmp` | 正常模式下 `SwapBuffers(hdc)` 上屏；`--verify-screenshots` 模式下先 `glFinish()` + `glReadPixels(GL_BACK)` 保存 BMP 再 `SwapBuffers(hdc)`。 |

---

## 2. 骨骼系统审计

1. **Canonical Rig 正式定义**：`kCanonicalBoneTable`（`source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp`）保持为正式的 **64 根骨骼**定义（22 根 `BoneTier::Core` + 42 根 `BoneTier::Extended`，其中 15 根 Core 为 `required = true`）。
2. **Viewer 使用的子集**：V0 Proxy Humanoid（`createProxyHumanoidAsset()`）使用了 **19 根 Core 骨骼**：
   - 包含全部 15 根必需 Core 骨骼：`Hips`、`Spine`、`Head`、`Left/RightUpperArm`、`Left/RightLowerArm`、`Left/RightHand`、`Left/RightUpperLeg`、`Left/RightLowerLeg`、`Left/RightFoot`。
   - 包含 4 根可选 Core 骨骼：`Chest`、`Neck`、`LeftShoulder`、`RightShoulder`。
   - 省略了 3 根可选 Core 骨骼（`UpperChest`、`LeftToes`、`RightToes`）及全部 42 根 Extended 骨骼（手指、眼/下颌/舌、Twist 骨）。
3. **层级与 Bind Pose**：
   - 在正式 64 骨表中 `Neck`、`LeftShoulder`、`RightShoulder` 的参考 `parentId` 为 `UpperChest`（`4u`）；由于代理人体省略 `UpperChest`，它们在 `deformSkeleton` 中直接挂接在 `Chest` 下，拓扑顺序有效（`parent < i`）。
   - `asset->bindPose.buildFromSkeleton(asset->deformSkeleton)` 与 `CanonicalRigBinding::validate()` 均通过。
4. **私有骨骼 / 重复 Pose 系统检查**：
   - **不存在** Viewer 私有骨骼体系或重复 Pose 系统；Viewer 全部使用 `uvw::avatar::SkeletonDefinition`、`CanonicalRigBinding`、`BindPose`、`RuntimePoseState` 与 `PoseBuffer`。

---

## 3. Skinning 审计

1. **真实骨骼权重与映射**：网格顶点（共 `19 * 24 = 456` 个顶点，每根骨骼对应一个 6 面 24 顶点代理盒）在 `appendProxyBox()` 中写入 `SkinningData`（`SkinInfluence{jointIdx, 1.0f}`），当前为单骨骼刚性权重（权重 `1.0f`），但走通了 `SkinningData::vertexInfluences()` → `PoseBuffer::skinMatrices()`（由 `CanonicalBones::*` → `CanonicalRigBinding::findJoint()` → `JointIndex` 映射后驱动）。
2. **是否存在独立 CPU Skinning 实现**：**是**。`uvw::v0::computeCpuSkinning()`（最初位于 `main.cpp`，现已抽离到无渲染依赖的 `source/v0_viewer/V0ProxyAvatar.hpp`）实现于 `v0_viewer` 层，而非 `avatar_runtime` 或 `avatar_render_bridge` 的公共库模块中。
3. **是否存在硬编码动画顶点或预制姿态**：**否**。T-Pose 与 `WalkAndWave` 全部由 `AnimationGraphPlayer` 采样 `AnimationClip` 的 `BoneID` 关键帧，经 `RuntimePoseState` / `PoseBuffer` 计算 `skinMatrices()` 后再由 `computeCpuSkinning()` 实时变形顶点得到。

---

## 4. 同实例多时间点动画验证（非 HUD 依赖）

使用同一个 `AvatarInstance` 先重置为 Bind Pose（T-Pose），再绑定 `WalkAndWave`（2.0s 循环）执行实测（来自 `uvw_v0_viewer_audit_tests.exe` 实际输出）：

- **T-Pose（Bind Pose）**：`456/456` 顶点最大位移 `maxDelta = 0.0f`，`movedCount = 0`。
- **WalkAndWave（6 个时间点，456 个网格顶点）**：

| 时间点 | `Hips` | `RightHand` | `LeftHand` | `LeftFoot` | `RightFoot` | 位移顶点数 | `maxDelta` | `meanDelta` |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `t = 0.00s` | `(0.000, 0.960, 0.000)` | `(-0.392, 1.847, -0.008)` | `(0.335, 1.007, 0.152)` | `(0.124, 0.121, 0.298)` | `(-0.132, 0.164, -0.393)` | `456 / 456` | `0.732` | `0.201` |
| `t = 0.25s` | `(0.000, 0.975, 0.000)` | `(-0.307, 1.861, -0.003)` | `(0.363, 1.018, 0.108)` | `(0.100, 0.099, -0.014)` | `(-0.109, 0.109, -0.229)` | `456 / 456` | `0.754` | `0.162` |
| `t = 0.55s` | `(0.000, 0.987, 0.000)` | `(-0.237, 1.857, 0.000)` | `(0.383, 1.027, 0.049)` | `(0.102, 0.207, -0.312)` | `(-0.100, 0.089, -0.017)` | `456 / 456` | `0.818` | `0.172` |
| `t = 1.00s` | `(0.000, 0.960, 0.000)` | `(-0.321, 1.883, 0.006)` | `(0.382, 0.996, -0.044)` | `(0.132, 0.164, -0.393)` | `(-0.124, 0.121, 0.298)` | `456 / 456` | `0.748` | `0.206` |
| `t = 1.50s` | `(0.000, 0.990, 0.000)` | `(-0.229, 1.851, 0.000)` | `(0.381, 1.030, 0.059)` | `(0.100, 0.093, -0.052)` | `(-0.100, 0.217, -0.301)` | `456 / 456` | `0.823` | `0.175` |
| `t = 2.00s` | `(0.000, 0.960, 0.000)` | `(-0.392, 1.847, -0.008)` | `(0.335, 1.007, 0.152)` | `(0.124, 0.121, 0.298)` | `(-0.132, 0.164, -0.393)` | `456 / 456` | `0.732` | `0.201` |

- **循环与结束行为**：
  - `t = 0.00s` 与 `t = 2.00s` 顶点差异 `< 1e-4`（循环首尾闭合）。
  - 循环模式下连续更新 20 帧（`dt = 0.15s`，累计 `3.0s`），`isPlaying() == true` 且 `currentTime() ≈ 1.0s`。
  - 非循环模式下推进 `2.5s` 后，`currentTime() == 2.0f` 且 `isPlaying() == false`（正确钳位并停止）。

---

## 5. 架构检查与测试结果

- **Viewer → Avatar Runtime**：Viewer 链接 `uvw::avatar_runtime`，通过正式 `AvatarInstance` / `AnimationGraphPlayer` / `RuntimePoseState` 驱动。
- **Avatar Runtime → OpenGL**：`avatar_core`、`avatar_asset`、`avatar_runtime`、`avatar_render_bridge` 均**不依赖 OpenGL 或 Win32**。
- **CPU Skinning 独立测试**：已将纯数据模型与 `computeCpuSkinning()` 抽离至 `source/v0_viewer/V0ProxyAvatar.hpp`，新增 `uvw_v0_viewer_audit_tests`（`source/v0_viewer/tests/V0SkinningAuditTests.cpp`）脱离 OpenGL/Win32 独立运行。
- **CTest 实测结果**：
  - Debug（`J:\uvw_build\phase1_clang_dbg`）：**`8/8` 通过、`0` 失败**（`0.16 sec`）。
  - Release（`J:\uvw_build\phase1_clang_rel`）：**`8/8` 通过、`0` 失败**（`0.17 sec`），`uvw_v0_viewer_audit_tests.exe` 全部 4 个用例 / 126 个断言通过。

---

## A. 已经真实接通

1. **Canonical Rig → AnimationGraphPlayer → RuntimePoseState / PoseBuffer → AvatarInstance**：动画轨道按 `CanonicalBones::*` `BoneID` 采样，经 `CanonicalRigBinding` 映射到 `JointIndex`，通过 `PoseBuffer::evaluateFK()` 与 `computeSkinMatrices()` 生成真实 `skinMatrices()` 与 `modelMatrices()`。
2. **AvatarInstance → CPU Skinning → OpenGL 立即模式 → Screen**：V0 Viewer 每帧实时读取 `skinMatrices()` 对 456 个网格顶点做 CPU 蒙皮并绘制到 OpenGL 窗口（已通过 T-Pose 与 WalkAndWave 真实截图及 6 时间点顶点位移测试验证）。

## B. 仅有接口或占位实现

1. **`AvatarRenderBridge` / `IAvatarRenderBackend` 未接入 V0 Viewer**：仓库中已存在正式渲染桥接层（`source/avatar_render_bridge`），定义了 `createAvatar`、`updatePose`、`updateMorphWeights`、`updateExpressionWeights` 接口，但 V0 Viewer 完全绕过了该桥接层，尚未实现基于 `IAvatarRenderBackend` 的 OpenGL Backend。
2. **Morph / Expression 通路未在 Viewer 端接通**：`AvatarRenderBridge::synchronize()` 会同步 `morphWeights` 与 `expressionWeights`，但 V0 Viewer 当前未消费这两类数据。
3. **GPU Vertex Buffer / Shader 蒙皮管线尚为空白**：当前无 VBO/VAO、无矩阵调色板（Matrix Palette）Uniform/SSBO、无 GLSL 蒙皮着色器。

## C. 仍然独立实现

1. **CPU Skinning 逻辑**：`uvw::v0::computeCpuSkinning()` 仍属于 `v0_viewer` 局部实现，未沉淀为 `avatar_render_bridge` 或共享渲染辅助接口。
2. **OpenGL 立即模式提交**：`renderFrame()` 使用 OpenGL 1.x 固定管线 `glBegin(GL_TRIANGLES)` / `glVertex3fv` 逐顶点提交，属于 V0 验证原型实现。

## D. 存在架构风险

1. **双轨渲染耦合风险**：若后续直接在 `v0_viewer/main.cpp` 上继续堆叠材质、多网格、Morph 或 GPU Skinning，而不经过 `IAvatarRenderBackend`，将导致渲染逻辑与正式 `AvatarRenderBridge` 长期分叉。
2. **单骨骼刚性权重掩盖混合边界问题**：当前代理人体每顶点仅 1 个骨骼权重（`1.0f`），尚未在渲染链路中验证多权重（2–4 骨骼平滑蒙皮）与 Morph 叠加后的法线/切线更新。
3. **固定管线立即模式性能上限**：`glBegin`/`glEnd` 无法支撑真实 MakeHuman/MPFB2 高模网格或多 Avatar 同屏渲染。

## E. 建议修复事项（供下一阶段规划参考）

1. 在保持 `AvatarRenderBridge` 与 `IAvatarRenderBackend` 现有接口不变的前提下，为 OpenGL Renderer 实现一个正式的 `OpenGLAvatarRenderBackend : public IAvatarRenderBackend`（优先支持 VBO/IBO + CPU/GPU Skinning 可切换策略）。
2. 将 V0 Viewer 改造为通过 `AvatarRenderBridge::attach()` / `synchronize()` / `detach()` 驱动渲染，使 Pose、Morph、Expression 同步走统一桥接边界。
3. 保留 `computeCpuSkinning()` 作为软件参考实现与回归测试基准（Golden Reference），用于未来对比 GPU Skinning 着色器输出的一致性。
