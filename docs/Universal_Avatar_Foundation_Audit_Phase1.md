# Universal Avatar Foundation 技术审计（阶段 1）

**日期：2026-12-02**\
**状态：公开资料审计完成；本地代码/资产实测待执行**\
**范围：VRM 1.0、Genesis 9、MakeHuman、Ruth2/Roth2**

## 1. 执行摘要

### 暂定架构决定

1.  建立唯一的 **Universal Avatar
    Core**，统一人体语义骨骼、人体参数、Morph、面部表情、Skin/UV、服装适配和运行时资源描述。
2.  **VRM 1.0** 作为优先支持的外部 Avatar
    导入/导出交换规范；它不是内部人体模板。
3.  **glTF 2.0/GLB** 作为几何、蒙皮、Morph
    Target、材质和动画的基础交换容器；VRM 扩展单独解析。
4.  **MakeHuman**
    是当前最值得优先制作原型的开放人体候选：其官方说明核心图形资产（base
    mesh、targets、skins 等）为
    CC0，可用于构建自有角色生成器。仍须实际审计网格、拓扑、UV、骨骼、权重和表情质量。
5.  **Genesis 9**
    作为高质量人体、Morph、皮肤、服装生态的研究基准，不作为平台内置可分发资产来源，除非逐项取得适用授权。
6.  **Ruth2/Roth2** 作为 OpenSim/SL
    兼容性参考和资源导入对象；不建议直接作为新平台基础人体。Ruth2 仓库
    README 声明 AGPL，任何采用、修改、分发前必须进行逐文件许可证审查。
7.  现阶段不锁定最终拓扑、UV 或顶点预算。先对 MakeHuman
    与自研候选进行原型测量，再做决定。

### 最重要的结论

VRM 是 Avatar 交换与语义约定，不是人体生成系统；Genesis 9
是商业人体及内容生态；MakeHuman 是开放参数化人体资产与工具；Ruth2 是面向
OpenSim 的低多边形兼容人体。四者不是同一层级的直接竞争者。

------------------------------------------------------------------------

## 2. 候选审计矩阵

  ---------------------------------------------------------------------------------------------------------------------------------------
  维度             VRM 1.0                  Genesis 9                            MakeHuman                     Ruth2/Roth2
  ---------------- ------------------------ ------------------------------------ ----------------------------- --------------------------
  本质             glTF Avatar 扩展规范     商业人体与内容生态                   开源参数化人体工具/资产       OpenSim 网格 Avatar

  Humanoid 语义    有                       有自身骨架系统，需映射               有骨架，需映射                面向 SL/OpenSim 骨架

  面部表情语义     有标准预设与自定义       有丰富 Morph/控制                    Targets 可扩展，需自建语义层  需审计具体版本和形态
                   Expression                                                                                  

  眼神/注视        LookAt                   依赖角色 rig/工具                    需自建/适配                   需自建/适配

  头发/衣物动态    Spring Bone 规范         dForce 等工具生态，运行时需另行处理  不是其核心运行时优势          需具体检查

  统一身体滑轨     无                       丰富形体控制，但不等于平台通用参数   有参数化 Targets，可作为参考  不应假定具备现代完整滑轨
                                            API                                                                

  统一 Skin UV     无                       自有 UV/Surface 体系                 自有 UV，需审计并决定是否沿用 标准 SL UV

  Skin 生态        VRM 模型各自为政         丰富，但逐项许可                     核心资产 CC0，生态规模较小    SL/OpenSim 兼容资源

  服装适配         无完整标准               丰富的拟合/投射生态                  有基础服装/代理思路，需测试   有 fitted mesh 制作流程

  PC/PCVR 性能保证 无                       无；离线内容复杂度可能很高           无；需实测                    低面数定位，但仍需实测

  商业资产再分发   由每个模型作者许可决定   需相应 Interactive License/逐项许可  核心图形资产 CC0；代码 AGPL   仓库声明 AGPL，逐文件核查

  建议定位         外部格式适配             质量与生态基准                       优先原型候选                  兼容参考
  ---------------------------------------------------------------------------------------------------------------------------------------

## 3. VRM 1.0 审计

### 已核实能力

VRM 1.0 是建立在 glTF 2.0 上的 Avatar 扩展，使用 `.vrm`
文件扩展名。规范包括：

-   `VRMC_vrm.humanoid`：将 glTF 节点映射到语义人体骨骼。
-   `VRMC_vrm.expressions`：将表情语义绑定到 Morph
    Target、材质颜色和纹理变换。
-   `VRMC_vrm.lookAt`：眼睛注视控制。
-   `VRMC_springBone`：头发和衣物等弹性动态。
-   `VRMC_node_constraint`：节点约束。

规范给出了建议更新顺序：解析人体骨骼、计算 LookAt、更新 Expression、应用
Expression、处理约束、更新 Spring Bone。

VRM 的预设 Expression 包含
happy、angry、sad、relaxed、surprised、blink、blinkLeft、blinkRight、aa、ih、ou、ee、oh，以及
lookUp/lookDown/lookLeft/lookRight
等。预设表情的具体面部形变并没有被规范统一；不同模型可能用不同 Morph
组合实现同一语义。

### 工程判断

-   必须支持 VRM 1.0 导入。
-   VRM 0.x 可作为后续兼容，不应先于 1.0。
-   需要支持 VRM 元数据、Humanoid、Expression、LookAt、Spring Bone、Node
    Constraint 的解析与验证。
-   不应把 VRM 的骨骼映射直接当成内部骨骼定义；导入时映射到内部
    Canonical Skeleton。
-   VRM 表情名称映射到内部语义层，但必须允许模型专属权重校准。
-   Spring Bone
    可映射到内部轻量级弹性模拟接口，不必照搬每个模型的全部动态参数。
-   VRM 不定义通用人体 UV、身体滑轨、Skin 交换或服装拟合标准。

### C++ 实现路线

目前核查到的 UniVRM 是 Unity 实现，采用 MIT 许可，但依赖
Unity/C#，不能直接作为我们的 C++ Runtime。建议：

1.  使用成熟 glTF 2.0 C++ 解析器读取容器与标准 glTF 数据。
2.  自行实现 VRM 1.0 JSON Extension 解析和 Schema Validation。
3.  将 VRM 特有数据转成内部 Avatar Descriptor。
4.  用官方 VRM 规范仓库的 Schema 和测试模型做一致性测试。
5.  不把 Unity 作为运行时依赖。

UniVRM 可作为行为参考和测试样本来源，但不能误称为可直接嵌入的 C++ 库。

------------------------------------------------------------------------

## 4. Genesis 9 审计

### 已核实事实

DAZ 官方 Genesis 9 Starter Essentials 文档说明，该免费随 DAZ Studio
提供的内容包包含人物、服装、头发、材质、Morph
等内容；文档列出了多套皮肤材质、眼睛、睫毛、口腔和服装内容。

DAZ 官方文档也明确显示 Genesis 9 与旧世代的 UV 和 Surface
划分并不完全一致。部分旧世代材质不能直接应用到 Genesis 9；需要 Legacy
UV、Geograft、Surface Selection Set、材质预设转换等步骤。

DAZ 官方 Interactive License 页面说明：把 DAZ 商店的 3D
内容用于游戏或交互式应用，需要对应内容的 Interactive
License；并非每件商品都提供该选项。DAZ EULA
还限制从最终应用中单独提取、再分发内容。

### 工程判断

Genesis 9 的价值：

-   研究高质量人体形体控制和 Morph 组织方式。
-   研究面部与身体的参数设计。
-   研究服装投射、拟合、纠正形变和内容制作工具链。
-   研究高质量 Skin 的材质层、纹理通道和资源组织方式。
-   作为视觉质量与创作体验的比较基准。

不应直接做的事：

-   不得把免费 Starter Essentials 等同于可自由嵌入、分发的游戏资产。
-   不得默认商店 Skin、Morph、服装可以打包到平台。
-   不得默认 Genesis 9 皮肤纹理可无损跨拓扑或跨 UV 使用。
-   不得仅凭 DAZ Studio 中表现流畅，就认定大量实时 Avatar 能达到 PCVR
    性能要求。

### 后续实测要求

在合法安装环境中记录 Genesis 9 Base 的实际顶点、三角形、材质 Surface、UV
集、骨骼、Morph
数量、纹理尺寸和导出后文件大小。必须注明测试工具、版本、导出设置；不得引用其他世代
Genesis 的面数代替 Genesis 9 数据。

------------------------------------------------------------------------

## 5. MakeHuman 审计

### 已核实事实

MakeHuman 官方许可页面将代码与图形资产分开：

-   MakeHuman 核心图形资产（base mesh、targets、skins 等）采用 CC0。
-   MakeHuman 源代码采用 AGPL。
-   MPFB 源代码采用 GPL。

MakeHuman 官方 FAQ 明确允许使用 base mesh、targets
和系统资产构建自己的角色生成器。

MakeHuman Targets 文档说明，Target 存储基础网格顶点偏移；多个 Target
可以混合，从而形成连续的人体形态参数。这与平台需要的身体/面部滑轨在概念上高度吻合。

### 工程判断

MakeHuman 是目前最值得优先进行原型验证的开放人体候选，理由：

-   可研究和复用 CC0 基础图形资产。
-   Target 机制天然适合参数化滑轨。
-   可作为自研 Universal Human Base 的起点或对照，而不是必须原样采用。
-   可以减少早期人体建模工作量和资产授权不确定性。

但不能直接判定 MakeHuman 就是最终基础人体。还必须实测：

-   网格边流是否适合高质量面部表情；
-   眼睑、嘴唇、鼻翼、肩膀、腋下、髋部和膝部拓扑；
-   UV 岛布局、纹理拉伸、接缝位置；
-   骨骼权重与动作变形；
-   面部表情是否足够自然；
-   服装适配与遮挡；
-   网格在 PCVR 多角色场景下的成本。

### 关键建议

优先建立 MakeHuman Base Mesh + Targets
的最小原型，先验证其是否能作为平台人体基础。若拓扑不够好，再考虑重拓扑，但必须保留参数到新网格的映射能力，避免丢失其滑轨资产价值。

------------------------------------------------------------------------

## 6. Ruth2 / Roth2 审计

### 已核实事实

Ruth2 官方仓库说明它是专门为 OpenSimulator
设计的低多边形女性网格身体，使用 Second Life 标准 UV。Roth2
对应男性网格身体。Ruth2 v4 仓库包含 Blender 开发资源和服装创作者指南。

Ruth2 仓库 README 声明项目采用 AGPL，其他内容除非另有说明也采用
AGPL。不能把整个仓库的所有文件视为无差别许可，必须逐文件检查。

### 工程判断

优点：

-   与 OpenSim/SL 的 Skin 纹理生态兼容。
-   有现成网格、资源和创作者资料。
-   可以研究其服装制作流程。
-   对迁移旧用户资产有价值。

限制：

-   其 SL UV 是兼容性优势，不是未来统一人体的必然最佳 UV。
-   不能据此认为所有 SL 皮肤、服装、HUD 都能无损适配。
-   低多边形并不自动意味着高质量面部表情或良好 PCVR 多角色性能。
-   AGPL 对平台分发、修改和衍生作品可能产生合规义务。

### 建议

把 Ruth2/Roth2 作为兼容导入和测试对象，不作为 Universal Human Base
的默认来源。若要复用其代码或模型，先做许可证专项审查；不要直接复制进闭源核心。

------------------------------------------------------------------------

## 7. Universal Avatar Core 初步规范

### 7.1 唯一数据模型

内部必须只有一套 Avatar 语义标准：

-   Canonical Skeleton：唯一骨骼语义与层级。
-   Canonical Morph Catalog：唯一身体、脸部和 Corrective Morph 标识。
-   Canonical Expression Catalog：唯一表情、眨眼、注视、口型语义。
-   Canonical Skin Layout：唯一平台原生 Skin/UV 标准。
-   Canonical Clothing Rig：唯一服装骨骼与适配语义。
-   Canonical Material Model：统一 PBR 参数和纹理通道。
-   Avatar LOD Profile：同一 Avatar 在不同距离/屏幕占比下的表现级别。

C++ Runtime 与 Three.js Creator
使用相同数据定义和资源版本，不允许各自发明第二套 Avatar 格式。

### 7.2 参数系统

身体参数建议分组：

-   身高、整体体型、体重感、肌肉感；
-   肩宽、胸廓、腰围、臀围；
-   上臂、前臂、大腿、小腿比例；
-   头部比例、颈长、手脚比例。

面部参数建议分组：

-   脸长、脸宽、颧骨、下颌、下巴；
-   眼距、眼宽、眼高、眼角倾斜、眼睑；
-   鼻梁、鼻宽、鼻尖、鼻翼；
-   嘴宽、上下唇厚度、嘴角；
-   耳朵大小与位置。

每个用户可见滑轨映射到一个或多个底层 Morph。滑轨不应直接暴露外部模型的
Morph 名称。

### 7.3 Skin 系统

-   平台原生基础 Skin。
-   Head Skin 与 Body Skin 可独立覆盖。
-   颈部建立明确的融合区域和颜色匹配流程。
-   皮肤纹理至少区分 Base
    Color、Normal、Roughness；其他通道按质量级别选择。
-   Photo-to-Skin 同时求解面部形态参数和目标 UV
    纹理，不允许只把照片拉伸贴到脸上。
-   不同外部人体 UV 的纹理必须经 UV 转换/烘焙，不能假定可直接使用。

### 7.4 运行时性能原则

-   用户定型后的静态身体 Morph 组合在创建/编辑阶段计算并缓存。
-   运行时只更新动态面部表情、必要的 Corrective Morph 和骨骼动画。
-   GPU Skinning 优先，CPU 负责动画逻辑与调度。
-   纹理异步加载、Mipmaps、KTX2/Basis 压缩、材质共享。
-   LOD 按屏幕占比和距离控制网格、表情、头发、布料与物理。
-   近景和远景必须是同一 Avatar 资源标准的不同质量级别。
-   不能在没有基准测试前承诺每场景可容纳多少人物。

------------------------------------------------------------------------

## 8. 转换与兼容策略

采用三层转换策略：

### Tier A：语义直接映射

骨骼、标准表情、材质和动画能够映射时直接导入；保留原始资源来源和许可证元数据。

### Tier B：转换适配

通过骨骼 Retargeting、Morph Transfer、UV
Baking、材质转换和服装重拟合进入内部标准。转换报告必须列出损失项。

### Tier C：独立兼容

若拓扑或授权不允许转换，则以外部 Avatar
形式运行，不强制转为原生人体；但它仍通过统一 Avatar Runtime 的接口接入。

禁止"为了统一"而声称所有外部模型都能无损转换。

------------------------------------------------------------------------

## 9. 原型验证计划

### Prototype A：MakeHuman 参数化人体

-   获取官方 CC0 核心资产。
-   导出基础网格、Targets、骨架、UV。
-   在 C++/Three.js 两端加载同一 GLB。
-   实现 10 个身体滑轨、10 个面部滑轨。
-   测试静态 Morph 缓存和运行时表情。
-   记录拓扑缺陷、UV 拉伸、变形问题。

### Prototype B：VRM 1.0 导入

-   选择合法可用的 VRM 测试模型。
-   解析 Humanoid、Expression、LookAt、Spring Bone。
-   映射到内部骨骼和表情语义。
-   比较 C++ 和 Three.js 的姿态、表情和材质结果。
-   加入无效/缺失扩展的容错测试。

### Prototype C：Genesis 9 资源结构研究

-   仅在合法安装环境内检查。
-   记录拓扑、UV、Surface、Morph、骨骼、纹理和导出表现。
-   不把未授权内容提交到项目仓库。
-   只输出结构分析和可公开的测试数据。

### Prototype D：Ruth2/Roth2 兼容验证

-   审计具体文件许可证。
-   导入合法测试模型。
-   检查 SL UV、骨骼映射、材质与服装。
-   评估旧 Skin 纹理转换和人体兼容成本。

### 性能矩阵

每个原型都应测试： - 单角色、10、20、50、100 角色； - LOD 0/1/2/3； -
Morph 静态缓存开启/关闭； - 头发/服装物理开启/关闭； - 纹理
512/1K/2K/4K； - CPU Avatar 更新耗时、GPU 时间、显存、系统内存、Draw
Calls、帧时间。

上述数量和纹理分辨率是测试档位，不是已承诺的性能目标。PCVR 90 FPS
的整帧预算约 11.1 ms，Avatar 只能使用其中一部分。

------------------------------------------------------------------------

## 10. 风险清单

  -----------------------------------------------------------------------------------------
  风险                       等级                    处理
  -------------------------- ----------------------- --------------------------------------
  把 VRM 当成统一人体标准    高                      VRM 只作为导入/导出规范

  MakeHuman                  高                      先做拓扑与表情原型，再决定是否重拓扑
  拓扑不满足面部质量                                 

  Genesis                    高                      逐商品核查 Interactive License/EULA
  资源授权不适用于平台分发                           

  Ruth2 AGPL                 高                      逐文件审计，避免未经评估复制
  与项目许可证冲突                                   

  不同 UV 导致 Skin 不能互换 高                      内部原生 UV + UV 转换烘焙

  Morph 数量导致运行时负担   高                      静态 Morph 缓存、按需激活、LOD

  服装与身体 Morph 不一致    高                      服装 Morph 适配和身体遮挡

  C++ 与 Three.js 表现不一致 高                      共享数据规范和跨运行时测试

  颈部 Head/Body Skin 接缝   中高                    明确融合区域、颜色匹配和测试

  外部模型不能无损转换       高                      Tier A/B/C 转换等级
  -----------------------------------------------------------------------------------------

------------------------------------------------------------------------

## 11. 阶段结论

**当前推荐：MakeHuman 作为首个开放人体原型，VRM 作为外部 Avatar
交换标准，Genesis 9 作为质量/生态参照，Ruth2/Roth2 作为 SL/OpenSim
兼容参照。**

这不是最终基础人体定案。只有当 MakeHuman
原型通过拓扑、UV、滑轨、表情、服装和性能测试后，才能决定：

-   直接采用 MakeHuman 网格；
-   以 MakeHuman 为基础重拓扑；
-   或者制作自研拓扑并转移其参数化 Targets。

最终人体标准必须由平台自身控制，避免被某一个商业内容生态或旧 UV
体系锁定。

## 12. 主要公开来源

1.  VRM 1.0 Specification：<https://github.com/vrm-c/vrm-specification>
2.  VRM 1.0
    Expressions：<https://github.com/vrm-c/vrm-specification/blob/master/specification/VRMC_vrm-1.0/expressions.md>
3.  VRM 1.0
    Humanoid：<https://github.com/vrm-c/vrm-specification/blob/master/specification/VRMC_vrm-1.0/humanoid.md>
4.  VRM Spring
    Bone：<https://github.com/vrm-c/vrm-specification/tree/master/specification/VRMC_springBone-1.0>
5.  UniVRM（Unity 实现，MIT）：<https://github.com/vrm-c/UniVRM>
6.  DAZ Genesis 9 Starter
    Essentials：<https://docs.daz3d.com/public/read_me/index/86000_86999/86958/start>
7.  DAZ Interactive
    License：<https://www.daz3d.com/daz-licenses#interactive>
8.  DAZ EULA：<https://www.daz3d.com/eula>
9.  MakeHuman
    License：<https://www.makehumancommunity.org/about/license.html>
10. MakeHuman Character Generator
    FAQ：<https://www.makehumancommunity.org/mpfb/faq/build_other_chargen.html>
11. MakeHuman
    Targets：<https://www.makehumancommunity.org/assets/creatingassets/maketarget/targets.html>
12. Ruth2：<https://github.com/RuthAndRoth/Ruth2>
13. Roth2：<https://github.com/RuthAndRoth/Roth2>

**审计边界：**本报告是基于公开规范、项目仓库和官方许可页面的桌面研究；没有访问用户本地
K 盘、没有实际下载和测量全部模型文件，也没有运行 C++/Three.js
性能测试。因此，拓扑质量、真实顶点数量、运行时帧耗时和最终许可证适用性仍属于待验证项。
