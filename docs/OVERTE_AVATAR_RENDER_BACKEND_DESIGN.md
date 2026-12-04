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
