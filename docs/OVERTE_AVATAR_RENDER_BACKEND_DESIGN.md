# Overte `IAvatarRenderBackend` 实现设计与 Milestone 2A-2 报告

> **分支**：`feature/avatar-render-bridge-core`  
> **状态**：通用 AvatarRenderBridge 已实现并有 Mock 测试；Overte 专用后端尚未实现。  
> **重要纠正**：本仓库当前没有 `reference/overte/` 源码目录。本文件早期版本将该路径描述为已实测依据并不准确。Overte API 现以官方仓库固定 commit 的源码核验报告为准：[OVERTE_RENDERER_API_VERIFICATION.md](OVERTE_RENDERER_API_VERIFICATION.md)。

## 1. Milestone 2A-2 已完成内容

1. 修复 `source/avatar_render_bridge/tests/AvatarRenderBridgeTests.cpp` 末尾多余的闭合花括号。
2. Antigravity 报告 Debug 与 Release 全量 CTest 各为 5/5 通过。该结果来自本地 `K:\UVW\build\` 的测试报告，不代表本文件由 GitHub 远程执行了构建。
3. `AvatarRenderBridge` 与 `IAvatarRenderBackend` 已定义通用运行时/渲染器边界。
4. 测试使用内存 RecordingBackend（Mock），未运行真实 Overte Renderer 或 GPU 场景。

## 2. 当前通用接口

`IAvatarRenderBackend` 当前包含：

- `createAvatar(asset, capabilities, outHandle, errorOut)`
- `updatePose(handle, skinMatrices, errorOut)`
- `updateMorphWeights(handle, weights, errorOut)`
- `updateExpressionWeights(handle, weights, errorOut)`
- `destroyAvatar(handle)`

这些接口足以验证生命周期和逻辑派发，但尚未完整表达以下真实渲染需求：

- 每 mesh 的 joint-to-cluster remap；
- mesh/material/texture 的异步资源准备状态；
- MorphTarget 到 Overte BlendshapeOffset / GPU buffer 的转换；
- 运行时材质覆盖、皮肤换肤与 HiddenFaceGroup；
- Renderer 资源创建失败、异步完成和取消的状态管理；
- Render Scene/线程调度上下文。

不要为了适配 Overte 而把 Overte 类型放入 `avatar_core`、`avatar_asset` 或 `avatar_runtime`。

## 3. Overte 适配路径：已核验事实与当前决策

详见 [OVERTE_RENDERER_API_VERIFICATION.md](OVERTE_RENDERER_API_VERIFICATION.md)。关键结论：

1. Overte `graphics::Mesh` 的顶点/属性/索引/Part API 使用 `gpu::BufferView`；必须构造 GPU Buffer、BufferView、Vertex Format 和 Vertex Stream，不能直接传入 UVW CPU vectors。
2. `ModelMeshPartPayload` 构造函数依赖已加载的 `ModelPointer` 及其 Geometry/HFMModel/MeshState；不能把它当成一个可以直接由 UVW `MeshData` 构造的独立 Payload。
3. `Model::addToScene` / `removeFromScene` 是 Overte Model 现有的场景生命周期接口。优先研究将 AvatarAsset 转换为 Overte HFM/Geometry 后复用 Model 管线。
4. `render::Transaction` 提供 `resetItem`、`updateItem<T>`、`removeItem`；Scene 通过 enqueueTransaction 接收事务。
5. `updateClusterBuffer` 接收的是 per-mesh cluster palette。UVW 的全局 deform-skeleton skin matrices 必须先经 per-mesh joint-to-cluster remap。
6. `setBlendshapeBuffer` 接收 GPU blendshape buffers 与 mesh 顶点数；Morph 权重不能直接作为这个函数的参数。

### 3.1 首选路线

**先研究并复用 Overte Model 管线**：

`AvatarAsset` → UVW-to-HFM 转换器 → Overte HFM/Geometry → 已加载 Model → `Model::addToScene`。

当前尚未证明 Overte Model 存在可从内存直接注入 Geometry 的公开初始化入口。因此必须先完成 HFMModel/HFMMesh/Geometry/Model 初始化链审计，再确定实现方式。

### 3.2 备选路线

如果 Model 管线无法支持从内存 AvatarAsset 创建运行时模型，再研究自定义 Render Payload。该路线必须自行负责 Payload 特化、ItemKey、Bound、ShapeKey、GPU Buffer、MaterialLayer、蒙皮和 blendshape 生命周期，不得只创建 `graphics::Mesh` 后假定它会自动显示。

## 4. 明确暂缓

- 不新增虚构的 `OverteAvatarRenderBackend` 空壳或伪实现。
- 不把 Mock 测试描述为真实渲染。
- 不把全局 skin matrices 直接传给每个 mesh 的 cluster buffer。
- 不把 Morph 权重数组直接传给 `setBlendshapeBuffer`。
- 不提前锁定 Vulkan 或其他 RHI。
- 不扩展 `IAvatarRenderBackend` 公共接口，直到真实宿主调用链证明接口缺口。

## 5. 下一阶段

1. 将 Overte 官方源码固定到可复现版本并接入开发环境。
2. 完成 HFMModel/HFMMesh/Geometry/Model 初始化链核验。
3. 实现 UVW AvatarAsset → Overte HFM/Geometry 的最小转换。
4. 用静态三角形 Avatar 验证真实 Scene 注册、显示和销毁。
5. 再验证 per-mesh cluster skinning，最后验证 blendshape 与材质纹理。

本文件不宣称真实后端已经实现。真实编译与场景验收必须有宿主构建日志、测试结果及实际渲染证据。


## 6. HFM Geometry 注入入口的最新核验

进一步检查 Overte `HFM.h`、`ModelCache.h` 与 `ModelCache.cpp` 后，确认：

- HFM 中间模型数据结构具备 UVW 转换所需的主要数据槽位：mesh 顶点/法线/切线/UV、clusters、clusterIndices/clusterWeights、blendshapes、materials 与 joints。
- Overte 现有资源链通过 `ModelLoader` 和 serializer 生成 HFMModel，再经过 `baker::Baker`，最后由 `GeometryResource::setGeometryDefinition` 创建 Geometry meshes 与 NetworkMaterials。
- `GeometryResource::setGeometryDefinition` 是 protected，且 `ModelCache` 是其 friend；Model 内部 GeometryResourceWatcher 管理 Geometry 装载。尚未发现公开的从内存 HFMModel 直接注入 Model 的 API。

因此，真实后端实现的首要技术任务已经收敛为：在 Overte 宿主侧提供一个受控的 in-memory Geometry 初始化入口，或让 UVW 资产经过正式 ModelLoader/Serializer 路径。只有这条路径确定后，才实现 UVW-to-HFM 转换与 `Model::addToScene`。不应先写一个假设 Geometry 可直接注入的 backend。

## 7. Milestone 2A-4 / Spike 1：受控内存 Geometry 入口（补丁已准备，待宿主验证）

为解决第 6 节确认的 Geometry 注入阻塞，UVW 仓库新增了版本化 Overte host overlay：

- [集成说明](../integrations/overte/README.md)
- [固定版本补丁](../integrations/overte/patches/0001-inmemory-geometry-entrypoint.patch)
- [Windows 补丁应用脚本](../integrations/overte/scripts/apply-inmemory-geometry-patch.ps1)

补丁固定针对 Overte commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`，增加两个窄接口：

1. `ModelCache::createGeometryFromProcessedHFMModel(...)`
   - 输入必须是已经经过 Overte `baker::Baker` 处理的 `HFMModel` 和对应 `MaterialMapping`；
   - 通过临时 `GeometryResource` 调用原有 `setGeometryDefinition`，复用其 MeshPart 与 NetworkMaterial 创建逻辑；
   - 返回独立 `Geometry` 副本，避免返回对象依赖临时 Resource 的生命周期。
2. `Model::setGeometryFromMemory(...)`
   - 仅对新建且尚未持有 Geometry/rig/render item 的 Model，在 Model 所属线程、Scene 注册前安装 Geometry；
   - 断开旧的 URL-backed watcher，复制 Geometry/material 状态并初始化 Model；
   - 不发起 URL 请求，不绕过 Model 后续的 `addToScene` / `removeFromScene` 生命周期。

### 7.1 当前边界

- 这是待应用、待编译的 Overte 内核补丁，不是已验证的上游 API，也不是已完成的 UVW 后端。
- 调用方仍须把 UVW 数据转换为 HFMModel，并运行 Overte Baker；该转换器尚未实现。
- 输入 HFMModel 必须至少含一个 Mesh 和一个 Joint。纯静态网格也必须提供有效 root joint，以便 Model 初始化每 Mesh 的 MeshState。`setGeometryFromMemory` 是新 Model 的一次性初始安装接口，不是热替换接口。
- Overte 对应 CMake 库目标名已从固定版本的 `libraries/model-networking/CMakeLists.txt` 与 `libraries/render-utils/CMakeLists.txt` 核对为 `model-networking` 和 `render-utils`。
- 补丁未在本地 Overte 构建环境编译；尚无真实 Scene 显示截图。
- 尚未实现 UVW `AvatarAsset` 到 HFM joints / meshes / materials / skin clusters / blendshapes 的转换。

### 7.2 下一步验收

1. Antigravity 在干净的固定版本 Overte 工作树中运行补丁应用脚本。
2. 编译受影响的 Overte `model-networking` 与 `render-utils` 目标；若项目生成器不能单独构建这些目标，则执行宿主完整构建。
3. 在 Overte host 测试中验证：从已处理 HFM 创建 Geometry、安装到新 Model、加入 Scene、移出 Scene、释放 Model；重点检查重复释放、空 HFM、无 Joint、跨线程调用和 URL watcher 取消。
4. 上述通过后再实现 UVW-to-HFM 转换及真实 Avatar 后端；不把补丁准备完成写成真实渲染成功。


## 8. Milestone 2A-4 / Spike 2：AvatarAsset → HFM 静态显示转换器（远程代码已提交，待宿主验证）

在 Spike 1 的受控 Geometry 注入接口之后，已新增版本化转换器：

- `integrations/overte/include/uvw/overte/AvatarAssetToHFM.hpp`
- `integrations/overte/src/AvatarAssetToHFM.cpp`
- `integrations/overte/patches/0002-static-avatar-hfm-adapter-target.patch`

### 8.1 当前实现

入口：`uvw::overte::buildProcessedAvatarHfm(const uvw::asset::AvatarAsset&)`。

处理顺序：

1. 检查 Mesh 顶点、索引、子网格范围、材质索引及可选顶点属性；拒绝非有限数值、越界索引和非三角形索引范围。
2. 无 deformSkeleton 时按 OBJ 静态模型模式创建 `UVW_StaticRoot` 与 identity cluster，并设置 `hasSkeletonJoints = false`；有 deformSkeleton 时映射真实 HFMJoint 层级、BindPose 矩阵及 `jointIndices`，设置 `hasSkeletonJoints = true`。
3. 按 UVW SubmeshRange 建立 HFM parts。为使每个 part 的 triangleIndices 指向其自身的 HFM 顶点流，按三角形展开共享索引顶点；重复顶点会同步复制对应 skin influences。
4. 将线性 baseColor / emissive 转换为 sRGB，并将 metallic、roughness、opacity、alpha mode/cutoff、double-sided 映射到 HFMMaterial / graphics::Material。
5. 有 deformSkeleton 时按每 Mesh 实际使用的 joint 集合建立 cluster 列表与 joint-to-cluster remap；将 CSR 变长 LBS influences 压缩为 Overte 要求的每顶点 4 组 uint16 cluster index/weight。超过 4 组时保留最大 4 个并重新归一化。
6. 运行 Overte `baker::Baker`，输出已处理 HFMModel、MaterialMapping；同时检查 Baker 是否为每个 Mesh 生成 graphics::Mesh。

### 8.2 明确限制（不伪装为完整 Avatar）

- 新 Model 初始以 bind pose 显示；真实 deformSkeleton 与 SkinningData 已映射到 HFM joints / per-mesh clusters / 四权重顶点数据。新增 `AvatarModelInstance::applyPose(RuntimePoseState)`，将 UVW local rotation/translation 写入 Overte Rig；运行时 joint scale 变化明确拒绝。该桥接尚未编译或在真实 Scene 验证。
- MorphTargets 已映射为 HFM Blendshape channels，并通过 Overte ModelBlender 触发 GPU blendshape buffer 路径；纹理资源上传、服装/Appearance 与 HiddenFaceGroup 尚未接入。
- 材质当前只映射标量 PBR 因子；纹理引用会产生 warning，不会被假装成已加载纹理。
- 上述延后数据仍保留在输入 AvatarAsset 中，转换器不修改原资产。
- 当前代码尚未在 Overte 本地宿主编译或真实 Scene 显示。

### 8.3 可选宿主构建目标

第二个 Overte overlay patch 在 `libraries/model-networking/CMakeLists.txt` 中增加可选的 `uvw::overte_avatar_adapter` 目标。配置 Overte 时传入 `-DUVW_SOURCE_ROOT=K:/UVW`，该目标会将 UVW `avatar_core` / `avatar_asset` 作为子目录，并链接 Overte `model-baker`。

应用脚本已调整为按顺序预检并应用两个补丁：
`integrations/overte/scripts/apply-inmemory-geometry-patch.ps1`。

### 8.4 下一步（继续远程开发，不要求每次本地验证）

1. 补 Overte 宿主自动化测试：多 Mesh / Submesh / 多材质、空数据、非法索引、Baker 失败、Scene add/remove、CSR 输入、joint-to-cluster remap、bind pose LBS 与重复 RuntimePose 更新。
2. Morph HFM / ModelBlender 路径已接入；补齐其宿主测试后，接入贴图资源上传，再处理服装/Appearance、HiddenFaceGroup 和换装。
3. 增加真实动画片段驱动与 Pose 更新调度，避免每帧不必要的全骨骼写入。
4. 上述代码形成完整闭环后，再安排一次集中本地 Overte 构建、真实 Scene 截图与性能测量。

**状态定义：** 转换器源码和可选 CMake 接线已远程提交；不等于宿主已编译、Model 已加入 Scene 或 Avatar 已可见。


## 9. Milestone 2A-4 / Spike 3：Model 与 Scene 生命周期封装（远程代码已提交，待宿主验证）

新增文件：

- `integrations/overte/include/uvw/overte/AvatarModelInstance.hpp`
- `integrations/overte/src/AvatarModelInstance.cpp`

新增入口：

```cpp
auto built = uvw::overte::createAvatarModelInstance(modelCache, avatarAsset);
if (built.succeeded()) {
    built.instance->addToScene(scene, &error);
}
// 需要在 Model 所属线程调用
built.instance->removeFromScene(&error);
```

封装负责：

1. 检查创建过程是否在 ModelCache 所属线程。
2. 调用静态 AvatarAsset-to-HFM 转换器及 Overte Baker。
3. 调用 `ModelCache::createGeometryFromProcessedHFMModel` 创建 Geometry。
4. 创建新的 `Model`，调用 `setGeometryFromMemory` 安装 Geometry。
5. 通过 `Model::addToScene` / `removeFromScene` 管理 Render Items，并用 `Scene::enqueueTransaction` 提交事务。
6. 检查 Model 线程归属、空 Scene、重复添加和跨 Scene 添加。

生命周期约束：`AvatarModelInstance` 不在析构函数中隐式操作 Scene；调用方必须在释放实例前，在 Model 所属线程显式调用 `removeFromScene()`。

### 当前状态与下一步

- Spike 1：内存 Geometry / Model 注入入口补丁已提交。
- Spike 2：静态 bind-pose HFM 转换器与 Overte Baker 路径已提交。
- Spike 3：Model 创建、安装、Scene add/remove 封装已提交。
- 第二个 host overlay 的 CMake 目标现在编译两个适配器源文件，并显式链接 `model-baker`、`model-networking`、`render-utils`。
- 所有代码仍未在本地 Overte 构建环境编译；没有真实 Scene 截图或运行日志。

下一项工作是补齐宿主自动化测试（多 Mesh / Submesh / 多材质 / 非法输入 / Baker 失败 / Scene add-remove / LBS cluster remap / RuntimePose / Morph channel），随后接入贴图上传与 Appearance。等这些内容形成可一次验收的闭环后，再进行集中本地验证。


## 10. Milestone 2A-4 / Spike 4：RuntimePoseState → Overte Rig 姿态桥（远程代码已提交，待宿主验证）

新增/修改：
- `RuntimePoseState::matchesSkeleton(const SkeletonDefinition&)`：比较 joint 数量、名称、父级索引，拒绝同数量但拓扑/顺序不同的 Pose。
- `AvatarModelInstance` 保存创建时的 deformSkeleton 与 bind scale。
- `AvatarModelInstance::applyPose(const RuntimePoseState&, ...)`：要求 Model 已加载且可渲染、调用发生在 Model owning thread、Pose 已初始化、Skeleton 名称/顺序/父级完全匹配；检查每个 local TRS 为有限值、rotation 非零，并拒绝相对 bind scale 的运行时 scale 改动；随后逐关节调用 Overte `Model::setJointState` 写入 local rotation / translation。
- `AvatarModelInstance::updateAnimation(AnimationPlayer&, deltaSeconds, AvatarInstance&)`：推进现有 UVW AnimationPlayer，更新 AvatarInstance Pose，再将采样结果提交给 Overte Rig。调用方须在每帧、Model owning thread 显式调用；尚未接入统一 Performance Scheduler。
- 增加 RuntimePoseState skeleton identity 单元测试，覆盖“joint 数量相同但名称不同”的拒绝情形。

### 10.1 重要技术边界
- Overte `Rig::setJointState` 将传入 rotation/translation 写入内部 relative override pose；它不会接收 scale。因此本桥只传 rotation/translation，bind scale 由 HFM joint 的 postTransform 保留。
- 该调用必须在 Model owning thread；本接口不做隐式跨线程调度。
- Baker 完成后已逐项断言 HFM joint count/name/parentIndex 与 UVW deformSkeleton 一致；若 Baker 改序或改拓扑，转换立即失败，不会静默按数组下标写入。未来若需要支持会重排关节的 Baker，则再增加显式 UVW→HFM joint remap。
- 代码尚未在 Overte 本地编译或运行，不能宣称骨骼已在真实场景变形。

### 10.2 下一步
1. 补宿主测试：bind pose LBS、单关节旋转、父子关节层级、重复更新、Baker joint mismatch 拒绝、不同 Skeleton 拒绝、scale 改动拒绝。
2. 将每帧更新接入 Avatar Runtime / Performance Scheduler；dirty-joint 检测已在桥接中实现，后续补性能测量与阈值调优。
3. Morph HFM/ModelBlender 桥已远程实现；下一步先补 Morph 宿主测试，再进入贴图上传。


## 11. Milestone 2A-4 / Spike 5：MorphTarget → HFM Blendshape → Overte ModelBlender（远程代码已提交，待宿主验证）

### 11.1 转换路径
- 每个 UVW `MorphTargetData` 按 `morphId` 在 HFM `blendshapeChannelNames` 中占据稳定全局 channel index。
- 因 HFM Mesh parts 已按三角形展开，Morph 稀疏索引不能直接使用原 Mesh 顶点号；转换器通过 HFM `originalIndices` 将原始 position/normal/tangent delta 复制到展开后的 vertex index。
- 每个稀疏 HFM Blendshape entry 同步写入 `indices`、`vertices`、`normals`；Overte Blender 对每个稀疏 index 都会读取 normal delta，因此即使 UVW 没有 normalDeltas 也写入零向量。Tangents 仅在 UVW 提供时写入。
- 无 Morph 的 Mesh 保持空 blendshape vector，避免被误标记为 Blendshaped Mesh；有 Morph 的 Mesh 使用统一全局 channel 数量，未绑定到该 Mesh 的 channel 保持空项。
- Baker 完成后校验 channel count/name/order、每 Mesh channel layout、稀疏数组长度与顶点索引范围；任何不一致都拒绝输出。

### 11.2 运行时权重
- `AvatarModelInstance::applyMorphs(const AvatarInstance&)` 校验 Model 线程、Avatar 状态和 HFM channel order。
- 从 `RuntimeMorphState` 读取独立 morph weights，并按 Avatar capabilities 过滤类别；再合并 LogicalExpression bindings，按 MorphTarget min/max clamp。
- 将全局权重数组传给 Overte `Model::setBlendshapeCoefficients` 并调用 `Model::updateBlendshapes`。
- 固定版本 Overte 的 `ModelBlender` 会在工作线程合并各 HFMBlendshape 的 position/normal/tangent deltas、打包 BlendshapeOffset 并经 Model blendshape operator 更新 Render Item GPU buffer；UVW 不另造一套 GPU blendshape pipeline。
- `updateAnimation` 在提交骨骼 Pose 后也会提交当前 Morph 权重；面部表情或身体滑轨变化可独立调用 `applyMorphs`。

### 11.3 尚未完成
1. 宿主测试：多 Mesh / 多 Morph channel / 展开顶点索引、稀疏 normal/tangent、默认权重、Expression binding、Baker 后 channel layout。
2. Overte 本地编译与真实场景验证仍按用户决定暂缓；当前仅有远程源码，不能声称 Morph 已在真实 GPU 画面生效。
3. 下一项主要工作转为纹理资源上传与 Material Texture mapping，随后处理 Appearance / clothing。
