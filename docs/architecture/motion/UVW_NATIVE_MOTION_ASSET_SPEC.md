# UVW Native Motion Asset 规范 (`UVW_NATIVE_MOTION_ASSET_SPEC.md`)

- **状态**：Milestone B 架构规范
- **重要边界**：本规范确定 `NativeMotionAsset` 的**逻辑数据模型与性能/压缩需求**，**暂不冻结 `.uvwm` 二进制字节布局**，待 Milestone C/D 实测压缩率与加载耗时后再冻结物理格式。

---

## 一、逻辑资产结构与版本模型

1. **头部与版本信息 (`MotionAssetHeader`)**：
   - `assetFormatId`: `"uvw.motion.native"`
   - `formatMajorVersion` / `formatMinorVersion`（主版本不兼容拒绝加载，次版本向前兼容忽略未知扩展块）
   - `contentHashSha256` + `payloadChecksumCrc32`（完整性校验与损坏检测）
   - `capabilityFlags`（`HasTranslation`, `HasScale`, `HasRootMotion`, `HasAdditive`, `HasExtensions`）
2. **Rig 绑定信息 (`MotionRigBinding`)**：
   - `canonicalRigId` (`"uvw.canonical.humanoid"`) + `rigMajorVersion` / `rigMinorVersion`
   - `controlledBoneIds`（按升序排列的稀疏 `BoneID` 列表）
3. **轨道逻辑布局（SOA 缓存友好布局）**：
   - 运行时**不**使用字符串键或树形 JSON，按连续数组存储：
     - `BoneTrackDescriptor`（`boneId`, `priority`, `blendMode`, `rotOffset/Count`, `posOffset/Count`, `scaleOffset/Count`）
     - 连续时间数组 `timestampsSec[]`（或相对帧索引）
     - 连续旋转数组 `rotations[]`、位置数组 `translations[]`、缩放数组 `scales[]`

---

## 二、时间/数值精度与压缩策略

| 数据通道 | 逻辑精度要求 | 候选压缩策略（Milestone C/D 实测后冻结） |
| :--- | :--- | :--- |
| **时间戳** | 单精度 `float`（1e-5 s）或 `uint16` 归一化时间 | 固定采样率帧索引（省去每轨道时间数组）或 `uint16` 线性量化 |
| **旋转四元数** | 最大角度误差 ≤ `0.05°` | **Smallest-Three 48-bit (15-15-15-2-1)** 或 **4×uint16** 归一化量化；静止恒定轨道折叠为 1 个关键帧 |
| **位置（米）** | Root ≤ `0.5 mm`，局部关节 ≤ `0.1 mm` | **Bounding-Box Min/Max + 16-bit Quantization**；默认未移动关节省略位置轨道 |
| **缩放** | 仅非常量轨道存储 | 恒定 `(1,1,1)` 轨道直接省略（零字节） |

---

## 三、加载、缓存、校验与向前兼容

1. **加载与缓存**：
   - 通过 `MotionAssetCache` 按 `contentHashSha256` 去重共享只读 `std::shared_ptr<const NativeMotionAsset>`，多 Avatar 实例并发播放时**零份额外轨道拷贝**；
   - 严禁在每帧渲染线程执行磁盘 I/O 或文本解析。
2. **校验与错误恢复**：
   - 加载时校验 Magic、MajorVersion、`CRC32`、数组越界与四元数有限性；损坏资产返回 `MOT-ASSET-CORRUPT` 并回退到默认 Idle/BindPose，绝不导致越界崩溃。
3. **向前兼容与扩展**：
   - 采用 Tagged Chunk / Extension Table 机制：未知次版本扩展块（如未来 Facial/Cloth 元数据）跳过读取并记录 `MOT-ASSET-UNKNOWN-EXT` 警告。

---

## 四、测试要求与尚未确定的技术问题

- **测试要求**：`MotionIR -> NativeMotionAsset -> MotionIR` 往返精度测试（旋转误差 ≤ `0.05°`）、截断/比特翻转损坏包安全拒绝测试、30 Avatar 共享只读内存复用测试。
- **尚未确定的技术问题**：
  1. 物理容器是自研 `.uvwm` Chunk 格式还是基于 FlatBuffers / Cap'n Proto；
  2. 流式长动作（> 5 分钟）是否需要分片 Chunk 按时间窗口按需解压。
