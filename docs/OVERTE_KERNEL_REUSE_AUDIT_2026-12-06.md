# Overte 内核复用审计 — UVW 平台路线（2026-12-06）

**审计仓库：** `danggiatri6-spec/uvw`  
**审计分支：** `feature/platform-world-runtime-core`  
**Overte 源码基线：** `overte-org/overte` `master` @ `c06508dfa2adb1db9e52350247e1a1177df3d0fe`  
**范围：** EntityTree/Octree、EntityServer、AvatarMixer、Interface Avatar/Renderer、Bullet Physics、持久化与运行时边界。  
**方式：** 直接读取上述固定版本的官方源码；这是源码审计，不是 Overte 联合构建或运行验收。

**与现有 Avatar Host 补丁基线的关系：** `integrations/overte/README.md` 将宿主补丁固定在 `3b8f0feff1ef95a14d8d18030dee7601826138ba`。本次检查的 `c06508d` 比该基线前进 8 个提交；GitHub compare 显示这 8 个提交未修改本审计中的 EntityTree、EntityServer、AvatarMixer、AvatarData、PhysicsEngine、CharacterController 文件。Renderer 相邻文件 `GeometryCache.cpp` 有改动，涉及真实 Avatar Host 构建时仍须以补丁锁定版本单独验证。

---

## 1. 结论

UVW 应继续以 Overte 作为第一阶段桌面 Viewer 和现有虚拟世界客户端内核，但必须区分“可复用的客户端/场景能力”和“UVW 尚需建立的服务器权威游戏平台能力”。

| Overte 子系统 | 源码确认的现有能力 | UVW 决策 |
|---|---|---|
| Interface + Renderer | 桌面客户端、Scene/Transaction、Model、AvatarManager、EntityTreeRenderer | **第一阶段直接复用**，不另建正式 SDL3 Viewer |
| EntityTree + Octree | 实体生命周期、层级父子关系、空间树、区域查询、编辑包处理、JSON 持久化 | **作为现有世界内容和客户端场景的兼容运行时复用**；建立 UVW Adapter，不把它直接当成全球大世界的最终数据模型 |
| EntityServer | Assignment worker；维护 EntityTree、处理编辑包、按客户端查询发送树数据、维护删除增量 | **可复用为 Overte 兼容区域内容服务**；不能直接等同于 UVW 的权威游戏模拟服务 |
| AvatarMixer | 独立 Assignment worker；接收 AvatarData、维护客户端状态、按约 45Hz 混合/广播、视图查询与优先级处理 | **第一阶段复用玩家 Avatar Presence/姿态分发**；不承载游戏状态、背包、生命值或移动判定权威 |
| Bullet Physics + CharacterController | Overte PhysicsEngine 使用 Bullet；Interface 的 MyCharacterController 提供桌面 Avatar 胶囊控制 | **先复用/验证现有客户端角色控制与碰撞体验**；服务器权威物理需单独验证，暂不直接引入第二套 Jolt |
| DomainServer + AssignmentClient | Domain 协调节点和 Assignment worker 的分配/部署 | **可作为 Overte 部署兼容层研究**；不是 UVW 身份、世界目录、UGC 游戏调度和治理平台的完整替代品 |
| Entity Script / V8 | Overte 实体脚本运行环境 | 不作为 UVW UGC 游戏沙箱；UVW 游戏逻辑保持独立的受限运行时边界 |

**关键纠偏：Overte 有实体服务器和 Bullet 物理，并不代表它已经提供了 UVW 所需的服务器权威、固定步长、可验证的多人游戏模拟。**

---

## 2. EntityTree / Octree：可以复用什么，不能复用什么

### 2.1 已有能力

源码位置：

- `libraries/entities/src/EntityTree.h`
- `libraries/entities/src/EntityTree.cpp`
- `libraries/octree/src/Octree.h`
- `libraries/entities/src/EntityTreeElement.*`

确认点：

1. `EntityTree` 继承 `Octree` 和 `SpatialParentTree`，具备实体父子关系和空间树。
2. 提供实体添加、更新、删除、按 ID 查找，以及 Sphere、Cube、Box、Frustum 等空间查询。
3. 有新增/修改/删除实体的编辑包入口，并维护删除历史，供客户端接收删除增量。
4. `EntityTreeRenderer::update()` 调用 Tree 更新，再通过 `render::Transaction` 将实体增删改提交到 `render::Scene`。
5. `Octree` 提供 JSON/JSON.GZ 文件读写接口；`EntityTree::writeToMap()` 写入 `DataVersion`、`Id` 和实体数据。

这已经覆盖大量传统虚拟世界场景需求：静态建筑、家具、交互物件、父子挂接、区域查询、客户端显示和既有世界文件兼容。

### 2.2 不能直接作为 UVW 全球大世界的最终世界模型

源码限制：

- Overte Entity/Octree 查询与实体位置使用 `glm::vec3`、`AACube` 等单精度区域坐标。
- Octree 的空间边界是有限域；`EntitySimulation::sortEntitiesThatMoved()` 使用 `domainBounds` 检查实体是否越界。
- EntityTree/Octree 与 Qt、QObject、QHash、信号槽及实体脚本接口耦合。
- Tree 的实体属性和网络编辑协议是 Overte 自身的数据模型，不是 UVW 的平台级版本化 World Package。

源码还确认两个关键的兼容边界：

- `libraries/octree/src/OctreeConstants.h` 定义 `TREE_SCALE = 32768`、`HALF_TREE_SCALE = 16384`；`EntitySimulation::sortEntitiesThatMoved()` 使用该有限域检查越界实体。因此 Overte EntityTree 不是无限全球空间索引。
- `libraries/shared/src/EntityItemID.h` 中 `EntityItemID` 直接继承 `QUuid`；`EntityItemID::readEntityItemIDFromBuffer()` 通过 RFC 4122 UUID 字节解析。UVW 可以采用明确的 128-bit network-byte-order 映射，而不是另造不兼容 ID 字符串协议。

**决策：**

- UVW 的 `WorldPosition`（64-bit cell + double local offset）继续作为平台级世界坐标契约。
- 每个 Overte Scene / Region 只接收经 UVW Origin/Region adapter 转换后的局部坐标。
- 大世界坐标先转换为相对于 Region Origin 的局部坐标，再进入 Overte 的 float Transform / Octree / Bullet。
- 不把远距离全球绝对坐标直接写入 Overte `glm::vec3`。
- 建立稳定的 `WorldEntityId ↔ Overte QUuid/EntityItemID` 映射，映射必须显式、可持久化、可往返测试；不假定两者字节序和序列化形式天然兼容。
- 第一阶段先复用 EntityTree 处理 Overte 场景实体和既有内容；是否需要独立 UVW ECS，应由真实垂直切片的性能、生命周期和脚本隔离需求决定，不提前复制一整套 ECS。

---

### 2.3 已实现的 UVW / Overte 边界适配基础

本次源码审计后，UVW 已在 `integrations/overte` 增加两项不依赖 Qt 的可测试适配：

- `OverteRegionCoordinates`：将 UVW 大世界坐标转换为指定 Region Origin 下的 Overte `glm::vec3`，并显式检查 Region 距离、canonical 表示和 float 精度误差预算；支持反向恢复到 `WorldPosition`。
- `OverteEntityId`：将 `WorldEntityId.high/low` 按 RFC 4122 网络字节序映射到 16 字节 UUID 数据，并支持往返转换。

这两项是数据边界适配，不是 EntityTree 插入、场景加载或真实 Overte Host 集成。当前没有持久化 ID 注册表，也没有证明 live EntityTree 中的对象生命周期已接通。

### 2.4 EntityTree 生命周期连接实现进展

基于固定版本 `EntityTree.h/.cpp` 的真实接口，已增加 Qt/Overte Host 专用目标 `uvw::overte_entity_tree_adapter`：

- 创建：`EntityTree::addEntity(EntityItemID, EntityItemProperties)`
- 更新：`EntityTree::updateEntity(EntityItemID, EntityItemProperties)`
- 查询：`EntityTree::findEntityByEntityItemID(EntityItemID)`
- 删除：`EntityTree::deleteEntity(EntityItemID, force=false, ignoreWarnings=true)`

适配器将 `WorldPosition` 转换到 Region Origin 局部坐标；将 `WorldEntityId` 映射到 RFC 4122 UUID；将 UVW Transform 的 rotation/scale 映射到 Overte rotation/dimensions。它只允许更新/删除当前适配器实例成功创建并跟踪的实体，避免 UUID 碰撞时覆盖或删除不属于 UVW 的实体；实体类型不能通过 upsert 偷换。

该目标已加入固定 Overte 补丁 `0002`，并在 `libraries/entities/CMakeLists.txt` 中、Overte `entities` 目标定义后创建，以避免在 `model-networking` 目标定义阶段提前链接尚未定义的实体库。

**验收边界：** 该 Qt-backed Host 目标尚未在真实 Overte 构建中编译，尚无 live EntityTree create/update/delete 测试。独立 UVW CI 只验证 Qt-free 坐标与 ID 适配器，不能替代 Overte Host 验收。适配器目前以单 Region、单拥有线程和进程内 ownership tracking 为前提；没有跨线程调度、持久化 ownership registry 或跨 Region 迁移。

## 3. EntityServer：它不是完整的权威游戏模拟服务器

源码位置：

- `assignment-client/src/entities/EntityServer.h/.cpp`
- `libraries/entities/src/EntityTree.cpp`
- `libraries/entities/src/SimpleEntitySimulation.cpp`
- `libraries/entities/src/EntitySimulation.cpp`

### 3.1 已有能力

- `EntityServer` 是 `OctreeServer` 子类，由 Assignment Client 承载。
- 创建 `EntityTree`，挂接 `SimpleEntitySimulation`。
- 处理 Entity Add/Clone/Edit/Erase/Physics 包。
- 对每个客户端维护 Octree 查询状态，发送实体数据和删除增量。
- `EntityTree::updateEntity()` 检查发送者身份和实体 simulation owner；当发送者没有有效模拟所有权时，会抑制位置、旋转、速度、角速度、加速度和父级变更。
- `SimpleEntitySimulation` 管理模拟所有权租约、超时、简单运动对象和过期对象。

### 3.2 关键限制：Simulation Owner 不是服务器独占权威

EntityTree 的代码允许一个客户端以自己的 session UUID 申请并持有实体 simulation ownership。EntityServer 对所有权申请执行身份和优先级规则；有效 owner 的物理更新可被接受，其他发送者的物理更新会被抑制。

这是一种带租约和优先级仲裁的实体模拟所有权机制，不能等同于“服务器独占运行所有游戏物理和玩法逻辑”。

此外：

- EntityServer 创建的是 `SimpleEntitySimulation`。
- 该模拟器处理实体更新、简单运动、所有权过期和删除；它不是将 Interface 的完整 Bullet PhysicsEngine 搬到服务器端。
- `EntitySimulation::updateEntities()` 使用微秒时钟驱动更新列表和运动实体；当前审计未发现它提供 UVW 需要的固定步长、可重放、服务器权威的游戏 Tick 契约。

**决策：** UVW 必须建立 Region Authority 的服务器权威规则。客户端只提交 Input Intent / 操作请求；服务器验证权限、冷却、碰撞和游戏状态，再广播权威状态。Overte EntityServer 可先承担兼容实体树和场景分发，但不能成为唯一的游戏规则裁判。

---

## 4. AvatarMixer：复用 Avatar Presence，不复用为游戏状态复制层

源码位置：

- `assignment-client/src/avatars/AvatarMixer.h/.cpp`
- `assignment-client/src/avatars/AvatarMixerClientData.cpp`
- `assignment-client/src/avatars/AvatarMixerWorker.cpp`
- `libraries/avatars/src/AvatarData.h`
- `interface/src/avatar/AvatarManager.cpp`

确认点：

1. AvatarMixer 是独立的 `ThreadedAssignment` worker，注册 AvatarData、AvatarQuery、AvatarIdentity、KillAvatar 等数据包。
2. AvatarMixer 的目标广播频率定义为约 45 frames/second。
3. 客户端通过 AvatarQuery 发送视锥信息；Mixer 为每个连接维护 AvatarMixerClientData，并将接收到的 AvatarData 解析为 Avatar 状态。
4. AvatarData 包含 sequence number、位置、朝向、边界、骨骼关节、手部控制器、面部追踪等字段。
5. Mixer 处理玩家身份显示名、Avatar Traits 版本/ACK、优先级区域，并通过 worker pool 并行处理接收和广播。
6. Interface 的 AvatarManager 将本地 Avatar 更新提交到 Scene，并定期向 AvatarMixer 发送 AvatarData；远端 Avatar 也由 AvatarManager 管理、模拟并提交 Render Item。

### 边界

- AvatarMixer 传递的是 Avatar Presence / Pose / Traits，不是 UVW 完整玩家实体状态。
- AvatarData 的世界位置字段为 float；不能把它当成 UVW 64-bit 全球位置的权威存储。
- AvatarMixer 不负责游戏规则、库存、货币、任务、伤害、权限或世界持久化。

**决策：** 第一阶段保留 Overte AvatarManager + AvatarMixer 的玩家出现与姿态同步，UVW Region Authority 另行维护玩家权威状态，并通过明确的 Player Entity / Avatar Session Adapter 绑定两者。

---

## 5. Physics：先复用 Bullet 客户端路径，暂不重复引擎

源码位置：

- `libraries/physics/src/PhysicsEngine.h/.cpp`
- `libraries/physics/src/CharacterController.h/.cpp`
- `interface/src/avatar/MyCharacterController.cpp`

确认点：

- Overte 的 `PhysicsEngine` 使用 Bullet（`btBulletDynamicsCommon.h`、`btGhostObject.h`）。
- CharacterController 基于 Bullet 角色控制接口扩展，提供地面状态、跳跃、移动 Motor、胶囊体参数、重力和碰撞处理。
- `MyCharacterController` 是 Interface 本地 Avatar 控制器，依赖 `MyAvatar`，并把位置和姿态转换为 Bullet 刚体。
- PhysicsEngine 定义 `HALF_SIMULATION_EXTENT = 512.0f`，物理世界以局部单精度坐标工作。
- PhysicsEngine 默认世界重力为零，由对象/角色配置重力。

### 决策

1. P0 先验证 Overte 的 MyCharacterController + Bullet 能否满足桌面第三人称基础行走、台阶、坡度、跳跃和碰撞。
2. 不把 Interface 本地控制器误认为服务器权威控制器；需要在 headless/server 场景证明可创建、可驱动、可验证。
3. 不在未测量前直接引入 Jolt。先对比 Bullet 现有能力、服务端可运行性、确定性需求、性能和世界 Origin Rebasing 成本。
4. UVW 的 Region/Physics Adapter 必须明确局部物理原点、固定 Tick、碰撞层、玩家输入、服务器验证和回滚/快照边界。
5. 如果最终决定替换 Bullet，再以同一套真实 World/Avatar/碰撞场景做 Bullet 与 Jolt 对照，而不是仅凭引擎特性列表决策。

---

## 6. Renderer / Avatar 的复用边界

源码位置：

- `interface/src/avatar/AvatarManager.cpp`
- `libraries/avatars-renderer/src/avatars-renderer/SkeletonModel.cpp`
- `libraries/entities-renderer/src/EntityTreeRenderer.cpp`
- `libraries/render/src/render/Scene.h`（Scene/Transaction）

确认点：

- AvatarManager 负责本地与远端 Avatar 生命周期、更新和 Render Item 提交。
- SkeletonModel 是 Overte 的骨架模型渲染对象，并设置 Dual Quaternion skinning。
- EntityTreeRenderer 更新 EntityTree 后，通过 Render Transaction 把实体显示同步到 Scene。
- 这些路径依赖 Overte Model/HFM/Scene 生命周期，不应绕开 Scene 直接操作 GPU 对象。

**决策：** UVW 继续使用 Overte Interface + Renderer 作为首个产品 Viewer。UVW AvatarAsset/AvatarInstance 通过现有 `integrations/overte` Adapter 进入 Overte 模型/Scene 管线；静态显示、真实蒙皮、Morph、纹理、玩家运行时控制分别验收。现有 V0 Viewer 仅保留诊断用途。SDL3/RHI 不另建第二个正式 Viewer。

---

## 7. DomainServer / AssignmentClient：借鉴 worker 边界，不照搬为 UVW 平台控制面

Overte 将 Domain Server、Interface、Global Services 与 Assignment Client workers 分开；Assignment 类型包含 EntityServer、AvatarMixer、AudioMixer、AssetServer、MessagesMixer、EntityScriptServer 等。

可借鉴：

- 控制面与实时 worker 分工；
- Worker 可按职责部署和扩缩；
- Avatar、实体、音频、资产、脚本服务分离；
- 区域内实时服务与用户桌面客户端分离。

不能直接视为 UVW 已有：

- 全球用户身份和登录；
- 世界/游戏目录与发现；
- UGC 游戏实例沙箱和资源配额；
- 服务器权威玩法模拟；
- 全球区域调度、数据驻留、审核审计与商业平台权限；
- UVW 的持久化版本、资产 CAS/CDN 和跨区域迁移协议。

**决策：** 首期保持集中式运营。可把 Overte Domain/Assignment 作为兼容部署形态研究，但 UVW 的 Platform Control Plane 与 Region Authority 要拥有自己的稳定接口；不先拆成大量微服务。

---

## 8. UVW 目标结构（当前推荐）

```text
UVW Platform Services (central control plane)
  ├─ Identity / Session / Permissions
  ├─ World & Game Catalog
  ├─ Region Scheduler (initially one hosted region)
  └─ Asset Metadata / Delivery

UVW Region Authority (server-owned gameplay state)
  ├─ Player & Game Entity authority
  ├─ Fixed-step gameplay tick
  ├─ Input validation / collision & gameplay rules
  ├─ Persistence / snapshots
  └─ AOI & replication policy
          │
          ├── Overte EntityTree Adapter
          │     └─ legacy scene entities / local spatial scene compatibility
          ├── Overte AvatarMixer Adapter
          │     └─ avatar presence / pose stream
          └── Overte Physics Adapter
                └─ initial Bullet evaluation; server authority must be proven

Overte Interface (first product Viewer host)
  ├─ existing Renderer / Scene / Model lifecycle
  ├─ existing EntityTreeRenderer
  ├─ existing AvatarManager / SkeletonModel
  └─ UVW Client Adapter
        ├─ input intent / local prediction
        ├─ WorldPosition origin conversion
        └─ UVW UI / world & game entry
```

这里的 Adapter 是明确的边界，不是把 Overte 的 Qt/V8 类型扩散进 UVW 平台公共 API。

---

## 9. 具体下一步（按依赖顺序）

### P0-A：Overte Host 可复现构建与真实场景验收

- 固定 Overte commit，补充可复现依赖/构建说明。
- 在真实 Overte Host 中完成 UVW 静态 Avatar 与场景物件显示。
- 完成 AvatarModelInstance 的 create/add/update/remove 生命周期验证。
- 记录真实窗口截图、日志、构建 commit；Standalone Mock 测试不能替代。

### P0-B：Player Entity 纵向切片

- 定义 UVW Player Entity 与 Overte Avatar Session 的绑定关系。
- 本地输入驱动 Overte 角色控制器；远端 Avatar 由 AvatarManager/AvatarMixer 呈现。
- 先做单人可玩场景：移动、碰撞、交互、退出重载。
- 对于客户端本地物理，明确它只是预测/表现；不可把客户端提交的结果直接作为平台权威。

### P1-A：Headless 权威区域原型

- 验证 Overte 的 EntityServer / Assignment Client 是否能 headless 运行，并确认真实的线程、Tick、网络、持久化边界。
- 新增 UVW Region Authority：服务端拥有玩家位置、物理结果和游戏状态。
- 建立 Overte EntityTree 的局部实体适配和 UVW WorldEntityId 映射。
- 两客户端测试：延迟、丢包、重连、服务端纠正、实体创建/更新/删除。

### P1-B：Physics 选型验证

- 同一套场景对比 Overte Bullet 与候选 Jolt。
- 验证固定步长、服务器 headless、角色控制、坡度/台阶、动态物体、Origin Rebasing、跨平台一致性。
- 只有数据证明替换有价值才引入第二物理实现。

---

## 10. 验收状态与明确未完成项

本审计确认的是**源码存在和接口边界**，并没有证明这些能力已被 UVW 集成。

| 项目 | 当前审计结论 |
|---|---|
| Overte EntityTree/Octree 源码 | 已检查 |
| Overte EntityServer ownership/edit 规则 | 已检查 |
| AvatarMixer 接收/广播/客户端 AvatarManager | 已检查 |
| Bullet Physics / MyCharacterController | 已检查 |
| Overte Host + UVW 当前分支联合构建 | 尚未验证 |
| UVW Avatar 在真实 Overte Scene 显示 | 尚未完成验收 |
| Headless 权威 Region + 固定 Tick | 尚未实现/验证 |
| 两客户端 UVW 游戏状态复制 | 尚未实现/验证 |
| 世界保存、重启、重载端到端 | 尚未实现/验证 |

---

## 11. 固定源码引用

以下链接固定到本次审计 commit `c06508dfa2adb1db9e52350247e1a1177df3d0fe`：

- [EntityTree.h](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/entities/src/EntityTree.h)
- [EntityTree.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/entities/src/EntityTree.cpp)
- [EntityServer.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/assignment-client/src/entities/EntityServer.cpp)
- [SimpleEntitySimulation.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/entities/src/SimpleEntitySimulation.cpp)
- [EntitySimulation.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/entities/src/EntitySimulation.cpp)
- [AvatarMixer.h](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/assignment-client/src/avatars/AvatarMixer.h)
- [AvatarMixer.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/assignment-client/src/avatars/AvatarMixer.cpp)
- [AvatarMixerClientData.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/assignment-client/src/avatars/AvatarMixerClientData.cpp)
- [AvatarData.h](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/avatars/src/AvatarData.h)
- [PhysicsEngine.h](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/physics/src/PhysicsEngine.h)
- [PhysicsEngine.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/physics/src/PhysicsEngine.cpp)
- [CharacterController.h](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/physics/src/CharacterController.h)
- [MyCharacterController.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/interface/src/avatar/MyCharacterController.cpp)
- [AvatarManager.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/interface/src/avatar/AvatarManager.cpp)
- [EntityTreeRenderer.cpp](https://github.com/overte-org/overte/blob/c06508dfa2adb1db9e52350247e1a1177df3d0fe/libraries/entities-renderer/src/EntityTreeRenderer.cpp)

**本次未修改 Overte 上游仓库；只为 UVW 决策建立固定版本的源码审计记录。**
