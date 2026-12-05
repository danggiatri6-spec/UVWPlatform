# Avatar Runtime Instance 基础架构规范 (`AVATAR_RUNTIME_INSTANCE_SPEC.md`)

**里程碑**：Milestone 1D-2  
**模块**：`uvw_avatar_runtime`（`K:\UVW\source\avatar_runtime\`，链接 `uvw::avatar_asset`）  
**状态**：设计与基础实例隔离框架已实现（IK、动画混合、LBS/Morph 顶点计算、渲染与网络属后续里程碑，标记为 Planned）

---

## 1. `AvatarAsset` 与 `AvatarInstance` 的关系与所有权

```text
std::shared_ptr<const AvatarAsset>  (只读共享静态资产，不可变)
         ▲                      ▲
         │ (const ref)          │ (const ref)
┌────────┴─────────┐   ┌────────┴─────────┐
│ AvatarInstance A │   │ AvatarInstance B │
│ - id (uint64)    │   │ - id (uint64)    │
│ - PoseBuffer A   │   │ - PoseBuffer B   │
│ - MorphState A   │   │ - MorphState B   │
│ - Appearance A   │   │ - Appearance B   │
│ - Capabilities   │   │ - Capabilities   │
└──────────────────┘   └──────────────────┘
```

- **只读共享资产**：`AvatarInstance` 通过 `std::shared_ptr<const uvw::asset::AvatarAsset>` 持有资产引用，**编译期禁止任何写入原始 `AvatarAsset` 的操作**；严禁使用未经管理的裸指针管理共享资产生命周期。
- **身份安全与不可拷贝**：`AvatarInstance` **显式禁止拷贝**（`= delete`），防止多个实例共享同一 `AvatarInstanceId`；仅支持移动语义（移动后源实例 `id()` 重置为 `kInvalidAvatarInstanceId`，状态置为 `Uninitialized`）。
- **外部 Skin 覆盖（`RuntimeSkinOverride`）**：`RuntimeAppearanceState` 支持按 `targetMaterialIndex` 与 `SkinZone`（`Head`/`Body`/`FullBody`/`Custom`）保存外部 `ResourceRef` 纹理通道与材质因子，无需修改 `AvatarAsset`，无需重建 `Skeleton`/`CanonicalRig`。
  - **当前实现边界（Milestone 1D-4 审计）**：仅完成阶段 1（`ResourceRef` 数据保存与实例隔离）；阶段 2–6（URI 解析、图片读取/解码、GPU Texture 创建与 Renderer 绑定绘制）及 `MaterialSemanticRole` 语义防误覆盖校验属 **Planned**（见 [MILESTONE_1D_4_SKIN_INTEGRATION_AUDIT.md](file:///K:/UVW/research/MILESTONE_1D_4_SKIN_INTEGRATION_AUDIT.md)）。
- **实例独立可变状态**：每个 `AvatarInstance` 独占自己的 `RuntimePoseState`（内部复用 `uvw::avatar::PoseBuffer`）、`RuntimeMorphState` 与 `RuntimeAppearanceState`。销毁实例 A 仅减少 `shared_ptr` 引用计数，绝不影响实例 B 或底层 `AvatarAsset`。

---

## 2. 实例生命周期状态机

`InstanceLifecycleState`：
1. `Uninitialized`：默认构造，尚未绑定有效资产；
2. `Ready`：通过 `AvatarAssetValidator::validate(*asset)` 校验并完成 Pose（初始化为 `BindPose`）、Morph（初始化为 `defaultWeight`）与 Appearance（初始化为资产默认配置）初始化；
3. `Invalid`：传入空指针或未通过 `AvatarAssetValidator` 校验的资产时进入该状态并返回错误详情；
4. `Destroyed`：显式调用 `destroy()` 后释放运行时缓冲与资产引用，所有后续更新操作返回 `false`。

---

## 3. 线程安全边界（Thread-Safety Contract）

| 对象 / 操作 | 线程安全保证 | 说明 |
| :--- | :--- | :--- |
| **`const AvatarAsset`** | **多读线程安全** | 实例运行期间保持只读不可变，多个 `AvatarInstance` 可在不同线程并发读取。 |
| **不同 `AvatarInstance` 实例** | **互不干扰，可并行更新** | 实例间无共享可变状态（仅共享 `const AvatarAsset`）。 |
| **同一 `AvatarInstance` 实例** | **非线程安全（单写者约束）** | 同一实例的 `Pose`、`Morph`、`Appearance` 更新必须在同一线程或由调用方加锁串行执行。 |
| **`nextAvatarInstanceId()`** | **线程安全** | 基于 `std::atomic<std::uint64_t>` 无锁递增生成。 |

---

## 4. 复用与禁止重复原则

- `RuntimePoseState` **直接组合复用** `uvw::avatar::PoseBuffer`、`SkeletonDefinition`、`BindPose` 与 `CanonicalRigBinding`，严禁另起第二套骨骼或 FK 算法；
- `BindPose` 为唯一蒙皮绑定基准，`CanonicalReferencePose` 绝不覆盖 `BindPose`；
- 缺失 `Extended Rig`（如无 `Jaw`、无手指骨）时，可通过 `MorphTargets` / `LogicalExpressions` 实现表情，不将能力缺失判定为非法 Avatar。
