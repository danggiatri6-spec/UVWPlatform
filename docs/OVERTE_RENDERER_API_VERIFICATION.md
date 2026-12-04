# Overte Renderer API 核验报告

**状态：源码核验完成；真实后端尚未实现。**  
**UVW 分支：** `feature/avatar-render-bridge-core`  
**核验日期：** 2026-12-04  
**Overte 源码基线：** `overte-org/overte`，commit `3b8f0feff1ef95a14d8d18030dee7601826138ba`（本次通过 GitHub 源码文件核对）  
**重要限制：** 当前 UVW 分支中不存在 `reference/overte/` 目录，`.gitmodules` 也不存在。因此之前设计文档中“基于 `reference/overte/` 源码实测”的说法不准确；本报告改为明确引用 Overte 官方仓库源码。当前没有 Overte 宿主工程与 UVW 的联合构建环境。

## 1. 核验结果摘要

| API / 类型 | 源码核验结果 | 对后端设计的影响 |
|---|---|---|
| `graphics::Mesh` | 存在；提供 `setVertexBuffer(BufferView)`、`addAttribute(Slot, BufferView)`、`setIndexBuffer(BufferView)`、`setPartBuffer(BufferView)` | 不能把 CPU `std::vector` 直接传给 Mesh；必须创建 GPU Buffer / BufferView，并建立 Vertex Format / Stream |
| `graphics::Material` | 存在 PBR 标量接口，包括 `setAlbedo`、`setMetallic`、`setRoughness`；材质贴图通过 Material 的贴图接口及 TextureMap / GPU 资源路径处理 | UVW 的 PBR 标量有明确映射方向；纹理仍需核对完整异步资源加载生命周期 |
| `graphics::MaterialLayer` | 被 `ModelMeshPartPayload::addMaterial` 与 Model 材质映射流程使用 | 不是简单的 UVW 材质结构体别名；需要适配 Overte 材质实例与 layer 语义 |
| `ModelMeshPartPayload` | 构造函数要求 `ModelPointer`、mesh/part/shape 索引、Transform 和 created 时间戳；构造时从已加载 Model 的 Geometry/HFMModel 读取 mesh 和状态 | **不能按旧设计直接用任意 `AvatarAsset` 网格独立构造该 Payload**。它是 Overte Model 渲染管线的一部分 |
| `updateClusterBuffer` | 有 `std::vector<glm::mat4>` 和 Dual Quaternion 两种重载；内部维护 GPU Uniform Buffer，并使用 `setSubData` 更新 | 可承载矩阵调色板，但输入必须是 Overte 每个 mesh 的 cluster 顺序，不可假定等同 UVW 全局 deform-joint 顺序 |
| `setBlendshapeBuffer` | 接收 `unordered_map<int, gpu::BufferPointer>` 与 `QVector<int>` mesh 顶点数；不是简单接收 morph 权重数组 | UVW MorphTarget 需要先转换为 Overte BlendshapeOffset / blendshape GPU buffer 数据，旧设计的“直接传权重”表述不完整 |
| `render::Transaction` | 明确提供 `resetItem`、`removeItem`、模板 `updateItem<T>(ItemID, std::function<void(T&)>)` | 更新 payload 应通过 Transaction 排队；不能从任意线程直接操作渲染对象 |
| `render::Scene` | 提供线程安全的 `enqueueTransaction` / `enqueueTransactionMove`；每帧由 Scene 处理队列 | 后端需要持有 ScenePointer 并通过队列提交事务 |
| `Model::addToScene` / `removeFromScene` | Model 已提供将其内部 Render Items 加入/移出 Scene 的正式接口 | 优先评估复用 Model 管线，不应在后端中复制 Model 的 render-item 创建逻辑 |

## 2. 真实源码位置

以下链接固定到本次核验的 Overte commit，避免引用浮动的分支版本：

- [graphics/Geometry.h](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/graphics/src/graphics/Geometry.h)
- [graphics/Material.h](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/graphics/src/graphics/Material.h)
- [render-utils/MeshPartPayload.h](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/render-utils/src/MeshPartPayload.h)
- [render-utils/MeshPartPayload.cpp](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/render-utils/src/MeshPartPayload.cpp)
- [render/Scene.h](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/render/src/render/Scene.h)
- [render-utils/Model.h](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/render-utils/src/Model.h)
- [render-utils/Model.cpp](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/render-utils/src/Model.cpp)
- [graphics/BufferViewHelpers.cpp](https://github.com/overte-org/overte/blob/3b8f0feff1ef95a14d8d18030dee7601826138ba/libraries/graphics/src/graphics/BufferViewHelpers.cpp)

## 3. 对原设计的必要纠正

### 3.1 Mesh 创建路径

`graphics::Mesh` 使用 `gpu::BufferView` 组织顶点、属性、索引和 Part 数据。其 API 包含：

- `setVertexBuffer(const BufferView&)`
- `addAttribute(gpu::Stream::Slot, const BufferView&)`
- `setIndexBuffer(const BufferView&)`
- `setPartBuffer(const BufferView&)`

所以原设计中“直接把 positions/normals/UV/indices 传给 Mesh”的描述省略了 GPU Buffer、BufferView、Vertex Format 和 Vertex Stream 构建步骤。真实适配必须实现这些资源创建与生命周期管理。

### 3.2 ModelMeshPartPayload 不能脱离 Model 随意创建

其构造函数签名为：

```cpp
ModelMeshPartPayload(
    ModelPointer model,
    int meshIndex,
    int partIndex,
    int shapeIndex,
    const Transform& transform,
    const uint64_t& created);
```

构造函数会断言 Model 已加载，并从 `model->getGeometry()`、`model->getHFMModel()`、`model->getMeshState()` 读取内部数据。它不是接收 UVW MeshData 的通用 Render Payload 工厂。

因此真实后端有两个候选方向：

1. **复用 Model 管线（首选研究方向）**：把 UVW AvatarAsset 转换为 Overte 可接受的 HFM/Geometry 数据，创建并初始化 Model，再调用 `Model::addToScene`。必须先证明 Model 的 Geometry 注入/初始化路径可用，不能假设存在公开 setter。
2. **自定义 Render Payload（备选）**：实现 UVW 专用 Payload、Item Key、Bound、Shape Key 和 payload render 特化，自己管理 GPU Buffer、MaterialLayer、蒙皮和 blendshape。该路线工作量更大，也更容易偏离 Overte 既有材质/渲染管线。

在没有完成 HFM/Geometry 初始化路径审计前，不应直接开始编写其中任一路线的生产代码。

### 3.3 骨骼顺序与 Morph 上传

UVW 的 `SkinningData` 是按 mesh 存储的 CSR 变长 joint influences；`updatePose` 当前传入全局 deform-skeleton 顺序的 skin matrices。Overte 的 `ModelMeshPartPayload::updateClusterBuffer` 使用 mesh cluster palette。两者之间必须有显式的 per-mesh joint-to-cluster remap，不能直接 memcpy 全局矩阵数组。

Overte 的 `setBlendshapeBuffer` 接收 GPU Buffer 映射和每个 mesh 的顶点数。UVW 的 `MorphTargetData` 是 position/normal/tangent deltas + weight。需要明确 BlendshapeOffset 数据布局、混合计算责任（CPU/Worker/GPU）和缓冲更新频率，才能完成真实 Morph 后端。

## 4. 下一步实施顺序

1. 将 Overte 官方源码以固定 commit 接入 UVW 的可复现开发环境（建议 Git submodule 或明确的外部源码路径，不复制整套 Overte 源码到 UVW 普通源码目录）。
2. 审计 HFMModel、HFMMesh、Geometry 与 Model 的初始化/注入链，确认能否从内存 AvatarAsset 创建可加载 Model。
3. 对照 Overte 已有 GLTF/VRM serializer 的 mesh、cluster、blendshape、material 构建路径，建立 UVW → HFM 转换器。
4. 做一个最小静态三角形 Model 的真实 Scene 注册/显示/销毁验证。
5. 再加入一个 mesh 的 skin cluster 和 Pose 更新。
6. 最后加入 blendshape 与贴图材质。

## 5. 验收边界

本报告是源码 API 核验，不是代码实现或渲染测试。当前可确认：

- 已检查 Overte 官方源码中的关键类型与方法定义。
- 已发现旧设计中 Payload 创建方式、Mesh GPU Buffer 构建、cluster 顺序和 blendshape 上传描述存在缺口。
- 尚未把 Overte 源码接入 UVW 构建。
- 尚未编译 Overte 专用后端。
- 尚未连接真实 Scene 或在场景中显示 Avatar。
- 尚未验证骨骼动画和 GPU Morph。

下一阶段只有在固定版本 Overte 源码可供编译和集成后，才进入真实后端实现。
