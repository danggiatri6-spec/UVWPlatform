# 图形 RHI 评估与对比报告 (`RHI_EVALUATION.md`)

**审计对象**：`DiligentGraphics/DiligentEngine`、`bkaradzic/bgfx` 与 **自研轻量 Vulkan RHI**  
**决策状态**：**暂不锁定最终 RHI**。本报告基于真实克隆源码、许可证文件与构建系统完成技术审计，最终选择将在最小渲染原型实测后锁定。

---

## 1. 候选方案实测审计详情

### 1.1 Diligent Engine
- **源码基线**：`K:\UVW\reference\DiligentEngine` @ `ff79597b610fd8162fd00ce71814485a556e3dff`（`2026-11-29`）
- **许可证**：`Apache-2.0`（[License.txt](file:///K:/UVW/reference/DiligentEngine/License.txt)），但**重大商业限制发现**：
  - 根据 [README.md](file:///K:/UVW/reference/DiligentEngine/README.md#L26-L36)，其 **macOS / iOS / tvOS / visionOS 的 Metal 后端（脚注 2）仅在商业授权下可用（"Available under commercial license"）**！开源版本在 macOS 上仅能走 OpenGL（已废弃）或 Vulkan + MoltenVK。
- **构建与架构**：
  - 原生 CMake（`cmake_minimum_required(VERSION 3.10)`），拆分为 `DiligentCore`、`DiligentTools`、`DiligentFX`、`DiligentSamples` 四个独立子模块（`.gitmodules`）。
  - 可仅引入 `DiligentCore` 作为纯 RHI，不强制绑定 `DiligentFX`。
- **图形能力**：
  - 原生 D3D12、Vulkan、D3D11、OpenGL/GLES、WebGPU；
  - 原生支持光线追踪、Mesh Shaders、Bindless、多线程命令录制、自动/显式资源屏障转换、HLSL 统一着色器交叉编译（SPIR-V / DXIL / MSL）。
- **优缺点评估**：
  - ✅ API 极其现代，与 Vulkan/D3D12 语义高度对齐，CMake 集成平滑，大幅缩短 Phase 2–3 上手时间。
  - ⚠️ macOS 原生 Metal 后端需商业授权（若二期 macOS 走 Vulkan+MoltenVK 可规避，或需自行补全 Metal 后端）；核心代码量较大。

---

### 1.2 bgfx
- **源码基线**：`K:\UVW\reference\bgfx` @ `2f63cc1dcdfb65a45e01acd43914c79615fe3074`（`2026-11-27`）
- **许可证**：`BSD 2-Clause`（[LICENSE](file:///K:/UVW/reference/bgfx/LICENSE)，完全开源无商业后端限制，包含 Metal）。
- **构建与架构**：
  - 源码实测（`bgfx/src/`）支持 `renderer_vk.cpp`（Vulkan）、`renderer_d3d12.cpp`、`renderer_d3d11.cpp`、`renderer_mtl.cpp`（Metal）、`renderer_gl.cpp`、`renderer_webgpu.cpp`。
  - **构建系统摩擦**：原生使用 **GENie**（[scripts/genie.lua](file:///K:/UVW/reference/bgfx/scripts/genie.lua)）+ `makefile`，**并非原生 CMake**，且强依赖外部配套库 `bx` 与 `bimg`。
  - **着色器模型限制**：使用自研 `shaderc` 与特定宏方言（`.sc` / `bgfx_shader.sh`），而非现代标准 HLSL/Slang 直接编译。
- **图形能力**：
  - 成熟稳定的跨平台 DrawCall 提交模型，但设计偏向传统渲染管线，在现代 GPU 特性（Ray Tracing、Mesh Shaders、灵活的显式 RenderGraph/Compute 异步队列、Bindless 大规模场景）上不如 Diligent 或原生 Vulkan 顺手。
- **优缺点评估**：
  - ✅ BSD-2 许可极度干净（含 Metal），二进制轻量，社区成熟。
  - ⚠️ 非原生 CMake、自定义 `.sc` 着色器方言、现代显式 GPU 特性支持较弱。

---

### 1.3 自研轻量 Vulkan 1.3 RHI（预留 D3D12/Metal 接口）
- **许可证**：100% UVW 自主可控（Apache-2.0 / 专有均可），零第三方商业条款风险。
- **构建与架构**：基于 `Vulkan-Headers` + `VMA (Vulkan Memory Allocator)` + `volk` + `Slang` / `glslang` + `OpenXR XR_KHR_vulkan_enable2`。
- **优缺点评估**：
  - ✅ 完全契合现代 Bindless、GPU-Driven Rendering、64 位大世界相机相对渲染、OpenXR Vulkan 零拷贝立体渲染。
  - ⚠️ 从零编写验证层、Descriptor 管理、Pipeline 缓存、Swapchain 与未来 Metal/D3D12 后端研发成本极高，Phase 2–3 周期风险大。

---

## 2. 横向对比矩阵

| 评估维度 | Diligent Engine (`DiligentCore`) | bgfx | 自研轻量 Vulkan RHI |
| :--- | :--- | :--- | :--- |
| **开源许可** | Apache-2.0（**Metal 后端需商业授权**） | BSD 2-Clause（全后端免费） | 100% 自主可控 |
| **构建集成** | 原生 CMake（需拉取 `DiligentCore` 子模块） | GENie + 需 `bx`/`bimg`（CMake 需包装） | 原生 CMake + vcpkg |
| **Windows 后端** | D3D12 / Vulkan / D3D11 | D3D12 / D3D11 / Vulkan | Vulkan 1.3（未来可加 D3D12） |
| **macOS 后端** | OpenGL 或 Vulkan(MoltenVK)；**Metal 闭源** | **原生 Metal** / Vulkan | 需自行实现 Metal 或 MoltenVK |
| **现代 GPU 特性** | ⭐⭐⭐⭐⭐（Bindless/RT/Mesh/Async） | ⭐⭐⭐（偏传统封装） | ⭐⭐⭐⭐⭐（无抽象损耗） |
| **Shader 生态** | 标准 HLSL / GLSL / SPIR-V | 自定义 `.sc` 方言 | Slang / HLSL / GLSL -> SPIR-V |
| **OpenXR 对接** | 支持 Vulkan/D3D12 互操作 | 需手动桥接内部句柄 | 原生零阻碍对接 |
| **初期研发周期** | 短 | 中 | 长 |

---

## 3. 结论与下一步验证计划

1. **当前不锁定最终 RHI**。
2. **Phase 2（Avatar Runtime 原型）**：为避免 RHI 选型阻塞 Avatar/IK/Facial 核心验证，原型可视化测试程序采用**极简隔离渲染适配器**（不把任何 RHI API 泄漏进 `uvw_avatar_core`）。
3. **RHI 验证门禁（Phase 2 末 / Phase 3 初）**：分别用 `DiligentCore (Vulkan)` 与 `原生 Vulkan + VMA` 搭建同一个最小蒙皮+OpenXR 对比 Demo，实测编译耗时、二进制体积、Win11+PCVR 帧耗时与 MoltenVK 兼容性后，由架构师提交最终 RHI 锁定报告。
