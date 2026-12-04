# Overte 实时 Avatar 动画集成开发报告 (`P1`)

- **日期**：2026-12-05
- **分支**：`feature/overte-live-animation-integration`（基线：`feature/avatar-animation-runtime-unification` `1cb7f17`）
- **开发阶段**：P1 — Overte 实时 Avatar 动画姿态桥接与生命周期加固

---

## 一、本次开发目标

打通统一动画运行时到 Overte 真实模型接口的最后一环：

`AnimationGraphPlayer / AnimationPlayer -> RuntimePoseState -> AvatarInstance -> OvertePoseBridge / AvatarModelInstance -> Overte Model::setJointState`

在不修改 `source/avatar_import/**`、`source/avatar_runtime/**`、`source/avatar_asset/**` 核心模块的前提下，实现不依赖骨骼索引顺序、具备完整校验与诊断、支持 BindPose 恢复、具备线程安全与销毁生命周期保护的 Overte 姿态桥接层，并建立可独立编译与回归的自动化测试。

---

## 二、Overte 源码版本与环境审计结论

- **固定目标基线**：`overte-org/overte` commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`（见 `integrations/overte/README.md` 与 `apply-inmemory-geometry-patch.ps1`）。
- **本机可用参考仓**：`K:\vr-audit-repos\overte`（shallow clone，当前位于 `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`，未包含 `3b8f0fe...`）。已核验 `Model::setJointState` / `Model::clearJointState` / `Rig::initFlow` / `Model::getHFMModel()` 真实签名。
- **构建环境阻塞点**：本机未安装 Overte 宿主编译所需的 Qt5/Qt6、Conan 及 Overte 第三方依赖包，无 Overte `build` 目录。因此无法在本机执行 `uvw_overte_avatar_adapter` 与 Overte `model-baker` / `model-networking` / `render-utils` 的真实链接与 Scene 运行。

---

## 三、实际修改与新增文件

1. **新增纯 C++20 姿态桥接核心**：
   - `integrations/overte/include/uvw/overte/OvertePoseBridge.hpp`
   - `integrations/overte/src/OvertePoseBridge.cpp`
2. **更新 Overte 宿主封装**：
   - `integrations/overte/include/uvw/overte/AvatarModelInstance.hpp`
   - `integrations/overte/src/AvatarModelInstance.cpp`
3. **更新受版本控制的宿主补丁与构建配置**：
   - `integrations/overte/patches/0002-static-avatar-hfm-adapter-target.patch`（将 `OvertePoseBridge.cpp` 纳入 `uvw_overte_avatar_adapter`）
   - `integrations/overte/CMakeLists.txt`（新增 `uvw::overte_pose_bridge` 静态库与 `uvw_overte_adapter_tests` 测试目标）
   - `source/CMakeLists.txt`（通过 `UVW_BUILD_OVERTE_POSE_BRIDGE` 选项接入 `../integrations/overte`）
4. **新增自动化测试**：
   - `integrations/overte/tests/OvertePoseBridgeTests.cpp`
5. **文档更新**：
   - `integrations/overte/README.md`
   - `docs/development/OVERTE_LIVE_ANIMATION_INTEGRATION_REPORT.md`（本报告）

未修改任何禁止目录（`source/avatar_import/**`、`source/avatar_runtime/**`、`source/avatar_asset/**` 零改动）。

---

## 四、新增接口与类

- `uvw::overte::OverteJointDescriptor`：描述 Overte `HFMJoint` 的名称与 `parentIndex`。
- `uvw::overte::IOverteJointStateSink`：解耦 Overte `ModelPointer` 的关节状态写入与线程/加载状态查询接口（宿主侧由 `OverteModelJointSink` 实现，单测侧由 `MockOverteJointSink` 实现）。
- `uvw::overte::OverteSkeletonMapping` / `buildOverteSkeletonMapping(...)`：在初始化阶段一次性建立 `UVW JointIndex -> Overte HFM JointIndex` 映射、父子拓扑校验、`BoneID` 预期顺序与缓存 `BindPose`。
- `uvw::overte::OvertePoseBridge`：
  - `initialize(...)`、`markDestroyed()`、`reset()`
  - `applyPose(pose, sink, priority, errorOut)`
  - `resetToBindPose(sink, priority, errorOut)`
  - `stepGraphAnimation(...)` / `stopGraphAnimation(...)`
  - `stepClipAnimation(...)` / `stopClipAnimation(...)`
- `uvw::overte::AvatarModelInstance` 新增：`resetToBindPose(...)`、`destroy(...)`、`isDestroyed()`、`poseBridge()` 及直接驱动 `AnimationGraphPlayer` / `AnimationPlayer` 的封装方法，析构函数自动调用 `_bridge.markDestroyed()`。

---

## 五、动画姿态传递与骨骼映射设计

1. **初始化阶段映射（零每帧查找）**：
   - `buildOverteSkeletonMapping` 按 `JointDefinition::name` 在 Overte `HFMModel::joints` 中查找目标索引，支持目标骨骼顺序与 UVW `deformSkeleton` 完全不同；
   - 通过 `OverteMappingOptions::allowMissingTargetJoints` 控制是否允许目标端缺失非关键骨骼（严格模式报错，可选模式跳过并输出 warning）；
   - 校验父子拓扑一致性与 `CanonicalRigBinding` 的 `BoneID` 顺序，防止“骨骼数量相同但结构/身份不同”的静默错配；
   - 预先缓存归一化后的 `BindPose` 旋转、平移与缩放。
2. **每帧姿态传递（零每帧堆分配、事务式校验）**：
   - `applyPose` 复用预分配成员缓冲 `_scratchUpdates`；
   - 在写入任何 `Model::setJointState` 前先完成全部关节校验：非有限平移/旋转/缩放、零长度四元数、非正缩放、运行时缩放变化（超过 `1e-4f`，因 `Model::setJointState` 仅支持旋转与平移）均立即返回明确错误且不污染 Overte `Rig`；
   - 通过 `stopGraphAnimation` / `stopClipAnimation` 停止动画时，先重置 `AvatarInstance::poseState()`，再调用 `resetToBindPose` 恢复初始 `BindPose`，避免残留姿态。

---

## 六、线程安全与生命周期设计

- **线程亲和性检查**：`AvatarModelInstance` 与 `OvertePoseBridge` 每次更新均校验 `QThread::currentThread() == _model->thread()`（经 `IOverteJointStateSink::isOwningThread()`），跨线程调用立即拒绝并返回诊断信息。
- **销毁与模型切换隔离**：
  - `AvatarModelInstance::~AvatarModelInstance()` 与 `destroy()` 会调用 `_bridge.markDestroyed()`，后续任何 `applyPose` / `resetToBindPose` 均被拒绝；
  - 切换模型时通过 `OvertePoseBridge::initialize(newMapping, newModelId)` 重建映射与实例 ID，旧模型尺寸的 `sink` 或旧骨骼拓扑的 `RuntimePoseState` 会被直接拦截。

---

## 七、CMake 与构建方式

```powershell
cmake -S K:\UVW\source -B J:\uvw_build\phase1_clang_dbg -DVCPKG_MANIFEST_INSTALL=OFF
cmake --build J:\uvw_build\phase1_clang_dbg
ctest --test-dir J:\uvw_build\phase1_clang_dbg --output-on-failure
```

Release 同样适用 `J:\uvw_build\phase1_clang_rel`。`integrations/overte/CMakeLists.txt` 兼容 MSVC (`/W4 /permissive-`) 与 Clang/GCC (`-Wall -Wextra -Wpedantic`)。

---

## 八、测试与验证结果分类

### 1. 已实际执行并通过
- **C++ Debug 编译与 CTest (`J:\uvw_build\phase1_clang_dbg`)**：`6/6` 测试全部通过（总耗时 `0.53 sec`），含新增 `uvw_overte_adapter_tests`（`0.45 sec`）。
- **C++ Release 编译与 CTest (`J:\uvw_build\phase1_clang_rel`)**：`45/45` 目标零错误零警告编译链接通过，`6/6` 测试全部通过（总耗时 `0.22 sec`），含 `uvw_overte_adapter_tests`（`0.03 sec`）。
- **`uvw_overte_adapter_tests` 覆盖项**（基于 `MockOverteJointSink` 实测执行）：
  - 正常骨骼映射与倒序骨骼映射；
  - 缺失骨骼（严格拒绝与可选跳过诊断）；
  - 骨骼数量不匹配及同数量不同 `BoneID` 拓扑拒绝；
  - BindPose 恢复与切换 Clip 无残留姿态；
  - 连续姿态更新、倍速播放、循环时间边界、暂停保持与恢复；
  - 零长度四元数、NaN 旋转、负缩放、运行时缩放变更拒绝；
  - 跨线程拒绝、销毁后拒绝更新、模型切换隔离、未配置动画图与负数 `deltaSeconds` 拒绝。
- **Python 验证**：
  - `tests/avatar_validator/test_validator.py`：`15/15` 通过（`0.267s`）；
  - `tests/verify_coord_transforms.py`：全部坐标校验通过。

### 2. 已执行但失败
- 无（修复初期测试构造 `AvatarAsset` 字段后，最终全量测试零失败）。

### 3. 未执行（及真实阻塞原因）
- **Overte 宿主目标 `uvw_overte_avatar_adapter` 编译与链接**：**未执行**。原因：本机缺乏 Overte 所需的 Qt5/Qt6、Conan 与 Overte 第三方依赖包，且 `K:\vr-audit-repos\overte` 为 `306d7a9` 浅克隆而非固定基线 `3b8f0feff1ef95a14d8d18030dee7601826138ba`。
- **真实 Overte Scene 加载、播放/暂停/停止动画与视觉截图验收**：**未执行**。原因同上，当前测试通过 `MockOverteJointSink` 验证桥接逻辑，不可替代真实 GPU/Overte 场景渲染。

### 4. 仅完成代码审查
- `integrations/overte/patches/0001-inmemory-geometry-entrypoint.patch`、`0002-static-avatar-hfm-adapter-target.patch` 与 `AvatarAssetToHFM.cpp` / `AvatarModelInstance.cpp` 对照 `K:\vr-audit-repos\overte` 的 `Model.h`、`Model.cpp`、`Rig.h` 完成接口签名审查。

---

## 九、已知问题、未解决风险与下一阶段建议

- **已知限制**：Overte `Model::setJointState` 不支持运行时关节缩放（`AvatarModelInstance` / `OvertePoseBridge` 已显式拒绝并发出诊断，不静默忽略）；MorphTargets、贴图上传与服装叠加尚未接入。
- **未解决风险**：Overte 宿主侧 `baker::Baker` 若在特定资产上重排关节顺序或生成额外辅助节点，需在真实宿主集成测试中进一步验证 `OvertePoseBridge` 名称映射结果。
- **下一阶段建议**：在具备 Qt + Conan + Overte `3b8f0feff1ef95a14d8d18030dee7601826138ba` 构建环境的宿主机器上运行 `apply-inmemory-geometry-patch.ps1`，编译 `uvw_overte_avatar_adapter`，完成真实 Overte Scene 人体模型动画播放、暂停、停止与切换的端到端视觉验收。
