# Universal Water Runtime — 水体系统技术开发规范

**文档版本：** V1.0  
**状态：** 架构基线 / 待原型验证  
**所属项目：** UVW（Universal World technology foundation）  
**建议路径：** `docs/Universal_Water_Runtime_V1.md`  
**目标技术栈：** C++20、GLM、Vulkan 1.3、GLSL；通过平台既有 RHI / Render Graph 接入  
**适用端：** Desktop Player、PCVR；移动端按能力档裁剪  
**重要声明：** 本文定义目标架构和验收规范，不代表对应功能已经实现或性能已经实测。

---

## 0. 文档目的与项目约束

本文件定义 UVW 的统一水体运行时，覆盖海洋、河流、湖泊、浅水、水下环境、浮力、游泳、天气联动、网络同步及创作工具。它是独立 Runtime 规范，不将水体逻辑塞入 Avatar、Terrain 或 Renderer 的内部实现。

本规范必须遵守 UVW 既有工程约束：

1. **数据、实例、求值结果和呈现数据分层。** 持久化资产不得包含 GPU 句柄、窗口对象、线程锁或运行时临时缓存。
2. **C++20 纯核心。** Water Core 不依赖 Qt GUI/QML、Viewer UI 或特定 GPU API 对象；不得把 Vulkan 类型暴露给通用数据层。
3. **稳定接口与 Adapter。** Water Runtime 通过明确接口连接 Terrain、Renderer、Physics、Avatar、Audio、Network 和 Creator。
4. **服务端权威。** 水体资产、动态环境参数及影响权威物理的扰动必须遵循 World/Physics 权威规则；客户端只能提交输入意图。
5. **版本化资产。** 所有持久化 Water Schema 必须有 `schema_version`、验证器和迁移策略。
6. **渐进演进。** 优先建立可测试的最小功能，再增加 FFT、Froxel、焦散等高级路径，不进行一次性大规模替换。

### 0.1 设计目标

- 用统一数据模型描述所有水域，用不同模拟模型适配不同水体类型。
- 以程序化波形、频谱、Flowmap、噪声和 GPU 运算为主，不以序列帧动画作为水面运动基础。
- 水面视觉、物理采样和网络状态使用明确的一致性契约。
- 支持大世界分块、流式加载、LOD 和多水体并存。
- 水下效果是正式子系统，而不是水面 Shader 的附属色彩滤镜。
- 纹理尺寸优先控制在 512²–1024²；2048² 及以上必须有明确理由、内存预算和设备实测。

### 0.2 非目标

V1 不实现完整 Navier–Stokes 流体求解器，不承诺船舶工程级水动力学，不要求实时多次散射或路径追踪，不替代平台 Physics Runtime，也不要求所有设备启用同一质量路径。

---

## 1. 系统边界与总体架构

### 1.1 模块职责

| 模块 | 职责 | 不应承担 |
|---|---|---|
| Water Data | WaterBody、边界、深度、配置、资源引用与版本 | GPU 资源生命周期 |
| Water Simulation | 海浪、河流流场、局部扰动、泡沫状态 | 最终画面合成 |
| Water Query | 水面高度、法线、深度、流速、浸水判定 | 刚体积分 |
| Water Renderer Adapter | 向 Render Graph 提供水体渲染数据与 Pass | 资产编辑和持久化 |
| Water Physics Bridge | 浮力、阻力、力矩和游泳输入 | 另建一套刚体求解器 |
| Water Terrain Bridge | 水深、岸线距离、浅滩与湿润区 | 成为地形权威数据源 |
| Water Network Adapter | 版本、时间基准、环境参数和扰动事件 | 逐帧同步顶点/纹理 |
| Water Creator Tools | 边界、Spline、Flowmap、材质和调试工具 | 运行时 GPU 调度 |

### 1.2 依赖方向

```
World / Terrain Runtime
        |  boundary, bathymetry, terrain height
        v
Water Data & Water Runtime
  |       |         |          |
  v       v         v          v
Simulation Query  Physics    Network
  |       |         |          |
  +-------+---------+----------+
                  |
           Renderer Adapter
                  |
          Vulkan Render Graph

Creator Tools ---> versioned Water Assets
Audio / Avatar <--> Water Query & Events
```

Water Core 不直接依赖 Renderer、Vulkan、Avatar UI 或 Creator UI。Renderer 只能消费不可变或帧内稳定的 WaterFrameState；Physics 通过 Query 和 Physics Bridge 交互。

### 1.3 建议源码模块

```
water/
  data/                 # WaterBody、Schema、资产序列化
  query/                # 水面/水深/流场查询
  simulation/ocean/     # 海洋波浪模型
  simulation/river/     # 河流坐标与流场
  simulation/local/     # 局部波纹、入水扰动
  simulation/foam/      # 泡沫状态
  rendering/            # 仅放 Renderer 侧 Adapter/Pass
  interaction/          # 浮力、阻力、游泳桥接
  integration/terrain/
  integration/avatar/
  integration/audio/
  integration/network/
  creator/              # 桌面端工具
  tests/
```

实际目录需在代码库审计后与现有模块命名、CMake target 和依赖图对齐，不应为文档示意直接批量创建空模块。

---

## 2. 核心数据模型

### 2.1 WaterBody

WaterBody 是一片水域的权威定义，具有稳定 ID、类型、空间边界、表面模型、光学配置、物理配置、流场和渲染配置。

建议字段：

| 字段 | 类型/语义 |
|---|---|
| id | 稳定 WaterBodyId |
| schema_version | 资产 Schema 版本 |
| type | Ocean / River / Lake / Pond / Pool / Custom |
| boundary_ref | 边界资产引用 |
| surface_profile_ref | 波浪/表面模型配置 |
| optical_profile_ref | 水体吸收、散射和能见度配置 |
| physics_profile_ref | 密度、阻力和交互配置 |
| flow_field_ref | Flowmap 或流场资源 |
| bathymetry_ref | 水深/底床数据引用，可选 |
| render_profile_ref | 反射、折射、泡沫、焦散质量配置 |
| priority | 多水体重叠时的解析优先级（必须有确定规则） |

### 2.2 定义数据与运行状态分离

- **WaterBodyDefinition：** 持久化、可版本化、只描述内容定义。
- **WaterBodyInstance：** 世界中的运行实例，包含当前环境覆盖参数和生命周期。
- **WaterSimulationState：** 随时间演化的相位、局部扰动和泡沫状态。
- **WaterFrameState：** 某一帧供 Renderer 使用的只读快照。
- **WaterQueryResult：** 供 Physics、Avatar、Audio 和脚本 API 查询的结果。

禁止将 GPU Image、Buffer、Descriptor Set、Command Buffer 或设备指针写入以上持久化定义。

### 2.3 概念接口

```cpp
enum class WaterBodyType : uint8_t {
    Ocean, River, Lake, Pond, Pool, Custom
};

struct WaterSurfaceSample {
    float heightMeters;
    glm::vec3 normalWorld;
    glm::vec3 velocityWorld;
    float foamPotential;
    bool valid;
};

struct WaterQueryResult {
    bool insideWater;
    WaterBodyId bodyId;
    float surfaceHeightMeters;
    float waterDepthMeters;
    glm::vec3 surfaceNormalWorld;
    glm::vec3 flowVelocityWorld;
    float densityKgPerM3;
};

class IWaterQuery {
public:
    virtual ~IWaterQuery() = default;
    virtual WaterQueryResult sample(
        const glm::vec3& worldPosition,
        SimulationTime time) const = 0;
    virtual WaterSurfaceSample sampleSurface(
        WaterBodyId body,
        const glm::vec2& worldXZ,
        SimulationTime time) const = 0;
};
```

这是接口草案。正式实现前必须遵循项目现有 ID、Result/Error、线程安全、时间类型、GLM 版本和 ABI 约定。

---

## 3. 水体类型与数据表达

| 类型 | 几何/边界表达 | 主要模拟 |
|---|---|---|
| Ocean | 世界区域覆盖 + 海岸线/地形裁切 | 频谱波浪、洋流 |
| River | 中心线 Spline + 宽度曲线 + 岸线 | 沿河坐标、Flowmap |
| Lake | 闭合多边形或分块水面 | 低频风浪、岸边波纹 |
| Pond / Pool | 局部封闭边界 | 简化波纹和局部扰动 |
| Custom | 用户提供边界/网格 | 可插拔表面模型 |

边界数据必须支持空间索引，避免每帧遍历全部 WaterBody。大世界水域采用分块、按需加载和可重建的派生数据。

### 3.1 多水体重叠

必须明确水体选择规则：先进行空间包含测试，再按显式优先级、深度/体积包含关系和稳定 ID 决胜。渲染、物理、音频和 Avatar 状态必须调用同一解析策略。若未来支持混合介质，应通过独立 ADR 定义，不能由各子系统自行猜测。

---

## 4. 海洋波浪模拟

### 4.1 多尺度频谱

海面必须分层表达：

1. **低频涌浪：** 大尺度轮廓、远景起伏。
2. **中频风浪：** 主要波峰、波谷和方向性。
3. **高频细浪：** 法线、反射、高光和细碎波纹。
4. **微表面细节：** 由平铺法线或程序噪声提供，不要求全部转化为几何位移。

风速、风向、有效风区、持续时间和风浪发展程度共同驱动频谱分布。风速不能简单线性等价为固定波高。风向变化应平滑过渡，阵风通过振幅包络和高频能量调制。

### 4.2 V1 波浪算法分层

- **基础档：** 多组 Gerstner/参数化波，CPU 与 GPU 均可计算近似。
- **高质量档：** 多层频谱纹理；评估 Tessendorf/FFT 海洋路线。
- **细节层：** 两到三层滚动法线/噪声，使用不同方向、尺度和速度打破平铺感。

FFT 不作为 V1 所有设备的强制依赖。先通过独立 PoC 比较视觉质量、GPU 成本、CPU 查询一致性和资源管理复杂度，再决定是否成为主路径。

### 4.3 波形与面积压缩泡沫

海浪顶点/网格的局部面积变化可作为泡沫生成信号。若波面映射的局部面积比低于阈值，可积累泡沫；泡沫随时间衰减并受风/流场搬运。面积比阈值（例如 0.85）只能作为待调参起点，不是物理常数。还需叠加浪峰、岸边破碎和障碍物扰动来源。

### 4.4 近岸波浪衰减

水深低于阈值时压低大尺度波浪位移，避免深海波形直接延伸到极浅水。衰减应连续、可调，且与水深场采样分辨率匹配。浅水破碎泡沫由波峰、岸线距离和水深共同决定。

### 4.5 LOD 与网格

使用分块网格、环形网格或 clipmap 的候选方案，按屏幕空间误差和波长控制细分。相邻 LOD 必须保证高度连续；远景降低几何细分并保留频谱/法线细节。不得为远景维持近景密度。

---

## 5. 河流与 Flowmap

### 5.1 沿河局部坐标

河流使用中心线 Spline 建立局部坐标：

- **s：** 沿中心线累计距离。
- **t：** 从中心线向岸边的横向归一化坐标。
- **width(s)：** 河道宽度曲线。
- **speed(s,t)：** 速度场。
- **direction(s,t)：** 局部流动方向。

水纹在 (s,t) 坐标中滚动，河道拐弯时随局部坐标弯曲，而不是在世界 XZ 平面上直线平移。速度分档可作为美术控制层，但档间必须平滑过渡，不能出现速度突变或纹理拉伸。

### 5.2 Flowmap 资产

Flowmap 存储局部流向和强度。必须定义：
- 通道编码与向量解码规则；
- UV/世界坐标变换；
- 无效区域与岸边衰减；
- 纹理过滤、压缩和 Mip 规则；
- 资源分块、版本与烘焙流程。

Flowmap 可由 Spline、宽度曲线、障碍物和创作笔刷生成。河道石块、桥墩、急弯和浅滩可影响局部流速及泡沫。运行时主要采样已烘焙场，避免每帧全河道重建。

Waterways 等 Godot Flowmap 工具可作为创作交互参考；不假设其插件代码或资源可直接移植。UVW 应定义自己的资产格式和 Runtime 接口。

### 5.3 湖泊

湖泊采用低频波浪、风向驱动的细节法线、岸边波纹和环境反射。湖泊与海洋共享数据模型，但不强制共用相同模拟器。

---

## 6. 水面材质与光学

### 6.1 输入数据

水面材质至少可读取：
- WaterBody 光学/表面配置；
- 水深和岸线距离；
- 多尺度波浪高度、法线、速度；
- Flowmap；
- 场景颜色和深度；
- 环境探针/反射结果；
- 泡沫遮罩和天气状态。

### 6.2 反射

按质量档组合环境探针、屏幕空间反射（SSR）和局部平面反射。必须提供缺失信息回退，避免屏幕边缘黑洞和反射闪烁。反射结果应服从 Renderer 的色彩空间与曝光体系，不得自行重复色调映射。

### 6.3 Fresnel 与折射

根据视线方向与水面法线计算 Fresnel 权重：掠射角增强反射，近正视角提高透射。折射通过法线偏移场景颜色采样位置，并结合深度测试避免采到错误前景。最大偏移必须受限，避免大面积抖动。

Fresnel 只描述界面反射比例，不能替代水体内部吸收和散射。

### 6.4 吸收与水色

水色由水体光学参数、路径长度、底床材质和环境光共同决定，不应仅把深度映射为固定蓝色。线性空间执行吸收/散射计算，最终显示变换由主 Renderer 负责。

### 6.5 泡沫

泡沫来源：浪峰、局部面积压缩、岸边破碎、障碍物扰动和浅滩。泡沫具有生成、累积、搬运和消散阶段。可用低分辨率历史纹理或局部粒子/程序遮罩实现，按活跃区域更新。

---

## 7. 水下渲染（核心子系统）

### 7.1 目标

水下系统处理光线吸收、散射、体积光、焦散、悬浮颗粒、能见度和水面界面。必须与水面共享 WaterBody、波浪、水深和光学配置。

### 7.2 光学参数

建议每个 WaterOpticalProfile 包含：
- RGB absorption coefficient（单位 m⁻¹）；
- RGB scattering coefficient（单位 m⁻¹）；
- anisotropy g；
- visibility distance（艺术控制参数）；
- ambient scattering color/intensity；
- particle density；
- caustics intensity；
- volumetric lighting scale。

吸收/散射系数必须非负且有限。艺术能见度参数不能与物理消光系数混为一谈。

### 7.3 Beer–Lambert 吸收

透射率逐通道计算：

`T_c(d) = exp(-sigma_a,c * d)`

其中 d 是光线在水体内的实际路径长度，sigma_a,c 是对应颜色通道吸收系数。复杂边界下，不能简单用摄像机到物体的直线距离代替水中路径长度。

### 7.4 体积散射与 Froxel

V1 采用单次散射近似。可按摄像机视锥建立 Froxel 体素网格：
1. 根据水体边界和深度确定介质归属；
2. 注入方向光、局部灯光和环境光；
3. 计算消光与散射；
4. 沿视线累计透射率与散射辐射；
5. 与场景颜色合成，并进行深度感知上采样。

Henyey–Greenstein 相函数可描述方向性散射。各向异性参数 g 必须约束在稳定范围。多次散射暂用解析近似，不要求实时路径追踪。

### 7.5 水下焦散

焦散来自水面波浪改变折射方向后在海床/物体表面形成的光线聚集。输入应与水面共享波浪高度/法线、主光方向、水深和接收面法线。

推荐路线：
- 使用波面局部映射的 Jacobian/面积变化近似光线聚集；
- 对接近奇异的区域加入 epsilon 和亮度上限；
- 焦散强度随水深衰减；
- 使用时间平滑避免闪烁；
- 低档允许低分辨率、低频程序化焦散；
- 高档可通过 Compute 生成动态焦散纹理。

焦散必须与水面波浪的方向和时间一致，不能使用独立循环动画造成脱节。

### 7.6 悬浮颗粒与海洋雪

颗粒具有世界空间位置、深度分布、缓慢漂移和光照响应。按视距和质量档分配预算。PCVR 左右眼必须共享同一世界空间颗粒状态，不能在屏幕空间为每只眼独立生成随机噪声。

### 7.7 Snell Window 与水面界面

水下仰视水面需考虑折射率差和临界角。Snell 定律：

`n1 * sin(theta1) = n2 * sin(theta2)`

Snell Window 是水下观察空气时由折射率差形成的角域现象，不能只用普通 Fresnel 混合替代。V1 先保证界面方向、临界角和水面反射合理，再逐步提升真实度。

### 7.8 摄像机水体状态

状态至少包含 AboveWater、NearSurface、Underwater、Transitioning。判断必须使用有效 WaterBody 边界和动态水面查询，不得只比较固定世界高度。进出水时对颜色、雾化、音频低通和后处理参数做平滑过渡。

---

## 8. 物理交互：浮力、阻力、游泳

### 8.1 原则

Water Runtime 不替代 Physics Runtime。它提供水体采样和流场，Physics Bridge 在固定物理步长内施加浮力、阻力和力矩。

### 8.2 浸水比例与浮力

浸水比例：

`S = V_submerged / V_total`

阿基米德浮力：

`F_b = rho_water * g * V_submerged`

V1 可使用多个采样点近似物体浸水体积。多个作用点分别施力，以产生合理旋转。密度从当前 WaterBody 的 PhysicsProfile 读取。

### 8.3 阻力与流场

相对速度：

`v_relative = v_object - v_water`

可组合线性和二次阻力：

`F_linear = -c1 * v_relative`

`F_quadratic = -0.5 * rho * Cd * A * |v_relative| * v_relative`

阻力系数按物体类别配置。河流速度来自 Flowmap/沿河坐标，海洋来自洋流场，湖泊来自局部风驱流场。

### 8.4 Avatar 游泳状态

Avatar Runtime 负责动画与姿态，Water Runtime 提供水体状态和流速，Physics Runtime 负责运动。建议状态：
- NotInWater
- EnteringWater
- SurfaceFloating
- SurfaceSwimming
- Diving
- UnderwaterSwimming
- UnderwaterIdle
- Ascending
- ExitingWater

游泳输入仍是 Input Intent；服务端权威模拟校验速度、加速度和水体可达性。客户端可预测并插值，但不能直接写入权威实体状态。

### 8.5 时间步长

浮力/阻力在固定物理步长计算。不得用可变渲染帧间隔直接积分，也不得让物理线程同步等待 GPU readback。视觉波浪和物理波浪可采用不同复杂度，但必须定义误差范围和权威查询模型。

---

## 9. 水体与 Terrain 融合

### 9.1 水深场

水深 = 水面高度 - 底床高度。水深数据可由 Terrain 高程采样派生，也可由水体资产覆盖。必须定义分辨率、坐标范围、采样过滤、更新频率和分块规则。

### 9.2 岸线距离场

生成可分块的岸线 signed distance 或距离场，用于：
- 岸边泡沫；
- 浅水颜色和透明度；
- 波浪衰减；
- 湿润沙滩；
- 浅水焦散范围；
- 水体/地形边界融合。

### 9.3 湿润区域与底床

湿润区域由水位、潮汐/波浪到达范围和岸线距离控制。材质可调整颜色、粗糙度和反射，不强制生成超大唯一贴图。底床折射随水深增加逐渐降低可见度。

### 9.4 验收

- 水面无大面积穿地、漏底和 LOD 裂缝；
- 水深变化驱动颜色、透明度和波浪衰减连续；
- 湿润区域随水位合理变化；
- 河岸弯道、浅滩和湖岸无明显硬切边。

---

## 10. 天气、环境与音频

Weather/Environment 向水体提供风速、风向、阵风、降雨、温度、风暴等级、太阳方向和时间状态。Water Runtime 将其映射到波浪频谱、雨滴涟漪、泡沫、粗糙度、反射和水下光照。

音频根据有效 WaterBody 和摄像机水体状态提供海浪、河流、急流、浅滩、入水、出水及水下低通环境。音频与画面必须使用同一水体解析结果。

---

## 11. 网络同步与多人一致性

不逐帧广播水面顶点、泡沫像素或全部颗粒。同步：
- WaterBody 资产 ID 与 Schema 版本；
- 天气/海况低频参数；
- 共享时间基准与波浪种子；
- 局部扰动事件（船只、物体、Avatar 入水等）；
- 权威物理状态和必要的游泳状态。

客户端使用共享参数重建视觉波浪。非关键泡沫和颗粒允许客户端视觉差异，但不得影响权威碰撞、浮力或交互。网络协议需具备版本握手、幂等事件 ID、时间戳和过期事件处理。

---

## 12. Creator 水体创作工具

桌面端 Creator Mode / Universal Game Studio 提供：
1. Water Body Painter：绘制边界和覆盖范围；
2. River Spline Editor：绘制中心线、宽度曲线和分支；
3. Flowmap Editor：绘制、预览和烘焙流向；
4. Depth Field Preview：显示水深、浅滩和岸线距离；
5. Surface Material Preview：反射、折射、泡沫和水色；
6. Underwater Preview：吸收、散射、焦散、颗粒和能见度；
7. Physics Preview：浮力、阻力和 Avatar 游泳；
8. Validation Panel：资源缺失、边界自交、参数越界和 Schema 兼容检查。

预设覆盖平静海洋、强风海洋、热带浅海、深海、缓流、急流、浅滩、静水湖泊、清澈水体、浑浊水体等。预设是起点，不是不可修改的固定材质。

保存前必须验证边界闭合/自交、Spline 连续性、宽度正值、深度有效、资源存在、参数范围和 Schema 版本。

---

## 13. Vulkan / Render Graph 集成

### 13.1 渲染 Pass 候选

```
Opaque Scene + Depth
        |
Water Mask / Medium Classification
        |
Reflection Inputs
        |
Underwater Froxel Injection & Integration
        |
Caustics Generation
        |
Water Surface Shading
        |
Underwater / Surface Composite
        |
Transparent Objects / Final Composite
```

实际 Pass 顺序必须由现有 Renderer 的深度约定、透明物排序和 Render Graph 依赖决定。此图是功能关系示意，不是要求绕开现有管线另建渲染器。

### 13.2 资源管理

| 资源 | 用途 | 约束 |
|---|---|---|
| Bathymetry | 水深 | 分块、按需加载 |
| Shore Distance | 岸线距离 | 可重建派生数据 |
| Flowmap | 流向/强度 | 按河段/区域加载 |
| Normal Layers | 细节法线 | 共享、平铺、可压缩 |
| Foam History | 泡沫累积 | 低分辨率、局部更新 |
| Caustics | 焦散 | 动态生成、可降频 |
| Froxel Volume | 体积光 | 按质量档分配 |
| Particle Buffer | 悬浮颗粒 | 有预算、可回收 |

每个 GPU 资源必须遵循 Renderer 既有生命周期，明确 Format、Usage、Layout、Queue Ownership、Synchronization 和销毁/重建条件。Water Core 不持有 Vulkan 句柄。

### 13.3 Compute 候选

Compute 可用于波浪频谱更新、焦散生成、Froxel 注入/积分、泡沫更新和颗粒模拟。是否合并 Pass 必须由 GPU Profiling、带宽与同步成本决定。

---

## 14. 性能与质量档

| 功能 | Low | Medium | High |
|---|---|---|---|
| 海浪 | 参数波/低细分 | 多层波形 | 频谱/自适应细分 |
| 反射 | 环境探针 | 探针 + 低成本 SSR | 局部平面/高质量 SSR |
| 折射 | 简化偏移 | 深度感知 | 高质量深度/法线 |
| 泡沫 | 阈值近似 | 动态累积 | 多源历史与局部更新 |
| 水下 | 吸收+雾化 | 低分辨率体积散射 | Froxel 单次散射 |
| 焦散 | 静态/低频 | 低分辨率动态 | 动态 Compute |
| 颗粒 | 低预算 | 中预算 | 高预算 |

### 14.1 纹理与显存规则

- 默认 512²–1024²；
- 2048² 及以上必须有画质依据和目标设备实测；
- 优先平铺纹理、程序噪声、共享资源和压缩纹理；
- 深度场、岸线场和 Flowmap 按世界块切分，不创建无必要的超大贴图；
- 压缩格式按设备能力选择，不假定所有 GPU 原生支持同一格式。

### 14.2 VR 与移动端

VR 左右眼共享世界空间水体状态、颗粒和焦散输入，按眼执行投影与合成。验证双眼边缘稳定、头动延迟和水面界面舒适度。移动端必须能独立关闭 SSR、Froxel、动态焦散等高成本功能。

### 14.3 必须记录的性能指标

- Water Surface GPU 时间；
- Reflection/Refraction GPU 时间；
- Froxel GPU 时间；
- Caustics GPU 时间；
- 水体资源显存；
- CPU Water Query 时间；
- 物理交互耗时；
- 资产加载时间和峰值内存。

任何性能目标必须附硬件、驱动、分辨率、质量档、场景和构建版本，不得把设计预算写成实测成绩。

---

## 15. 测试与验收

### 15.1 测试层级

- 单元：光学公式、边界查询、Spline、Flowmap、参数验证、浮力。
- 集成：Terrain、Renderer、Physics、Avatar、Audio、Network。
- 视觉：海洋、河流、湖泊、浅水、深海、焦散和水面穿越。
- 性能：多分辨率、多质量档、多设备和多水体数量。
- 稳定性：场景切换、资源卸载、设备重建和长时间运行。
- 网络：延迟、丢包、版本不一致、迟加入和事件过期。

### 15.2 标准场景

1. 平静开放海洋：远景 LOD、反射和海平线；
2. 强风海洋：多层波浪、浪峰和泡沫；
3. 热带浅海：透明度、海床和焦散；
4. 深海：吸收、散射、体积光和颗粒；
5. 弯曲河道：沿河坐标和 Flowmap；
6. 急流障碍：速度变化、泡沫和水深；
7. 静水湖泊：岸线、倒影和微风波纹；
8. 摄像机穿越水面：状态切换；
9. 水下 Avatar：游泳、悬停和上浮；
10. 漂浮物：浮力、阻力和旋转；
11. PCVR：双眼稳定、颗粒和体积效果；
12. 移动 Low 档：显存、热稳定和降级路径。

### 15.3 阻断缺陷

水面大面积穿地/漏水、摄像机进出水闪变、焦散与波浪脱节、VR 双眼明显不一致、水体卸载后 GPU 资源泄漏、多子系统水体解析不一致、Low 档无法关闭昂贵效果，均为阻断问题。

---

## 16. 开发里程碑

| 阶段 | 交付 | 退出条件 |
|---|---|---|
| M0 架构审计 | 现有 Renderer/Physics/Terrain/Asset 接口映射、ADR | 数据权威与依赖边界通过审查 |
| M1 Water Data | WaterBody、Schema、序列化、边界和 Query | 单测通过、资产往返一致 |
| M2 Surface Base | 参数波、深度、水面材质和基础反射 | 标准海洋/湖泊场景稳定 |
| M3 River | Spline、沿河坐标、Flowmap | 弯道/宽度变化连续 |
| M4 Underwater | 吸收、散射、摄像机状态 | 光学预设可区分、过渡稳定 |
| M5 Foam & Caustics | 泡沫、波浪驱动焦散 | 与波浪同步、无严重闪烁 |
| M6 Physics | 浮力、阻力、游泳桥接 | 标准物体与 Avatar 测试通过 |
| M7 Terrain & Creator | 岸线、深度场、创作工具 | 可独立创建并验证水域 |
| M8 Network & Platforms | 同步协议、VR/移动档 | 跨端矩阵通过 |
| M9 Stabilization | Profiling、资源生命周期和回归 | 阻断缺陷清零、性能数据完整 |

每个里程碑必须提交代码、自动化测试、性能数据、视觉对比和文档更新。Shader 可编译不等于功能验收通过。

---

## 17. 架构决策记录（待 M0 冻结）

以下事项必须在实现前形成 ADR：

1. 海洋主模型：Gerstner、FFT 频谱或混合方案；
2. 水面 LOD：clipmap、环形网格或分块网格；
3. Terrain 高程与水深场的权威来源；
4. 透明物体、水面折射和水下合成的 Render Graph 顺序；
5. CPU 物理采样与 GPU 视觉波浪的一致性策略；
6. 多 WaterBody 重叠和介质混合规则；
7. 网络时间基准、波浪种子和扰动事件协议；
8. PCVR 与移动端最低能力矩阵。

---

## 附录 A：公式与参数边界

- Beer–Lambert：`T = exp(-sigma_a * d)`。
- 浸水比例：`S = V_submerged / V_total`。
- 浮力：`F_b = rho * g * V_submerged`。
- 相对流速：`v_r = v_object - v_water`。
- 线性阻力：`F = -c1 * v_r`。
- 二次阻力：`F = -0.5 * rho * Cd * A * |v_r| * v_r`。
- Snell：`n1 * sin(theta1) = n2 * sin(theta2)`。

所有参数必须定义单位、合法范围、默认值来源和资产迁移策略。数值示例不得被误当成物理常数。

## 附录 B：术语

| 术语 | 含义 |
|---|---|
| WaterBody | 具有边界和配置的水域定义 |
| Flowmap | 记录局部流向与强度的二维场 |
| Bathymetry | 水深/海床地形数据 |
| Froxel | 摄像机视锥中的体积采样单元 |
| Caustics | 折射光线聚集形成的明暗焦散 |
| Beer–Lambert | 介质内光随路径长度指数衰减模型 |
| Snell Window | 水下观察空气时由折射率差形成的角域 |
| Water Query | 统一查询水面、水深、流速和包含关系的接口 |
| WaterFrameState | 供某帧渲染使用的只读水体快照 |

---

**实施要求：先执行 M0，不得直接跳过代码库审计开始大规模写入。**  
第一步应审计当前 UVW Renderer、Terrain、Physics、Avatar、Asset 与 CMake target，确认现有模块真实边界；再冻结 Water Runtime 的公共接口和 ADR。文档中的目标架构不能被报告成已实现功能。
