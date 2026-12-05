# 第三方依赖与许可证审计报告 (`LICENSE_AUDIT.md`)

**审计依据**：`K:\UVW\reference\overte\LICENSE`、`LICENSES/` 及 `conanfile.py`（Commit `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`）。

---

## 1. Overte 本体许可证

- **Overte 主体代码**：`Apache License 2.0`（允许商业使用、修改、闭源衍生或开源发布，要求保留版权声明与 NOTICE/修改说明，提供专利授权）。
- **结论**：UVW 可合法参考、提取并重写 Overte 中的 Apache-2.0 算法实现（如 IK、混合树、HRTF 逻辑），但必须完整保留原作者版权声明（High Fidelity / Vircadia / Overte e.V.）并在项目 `NOTICE` 中注明衍生来源。

---

## 2. Overte 现存依赖合规与风险审计（来自 `conanfile.py`）

| 依赖项 | 版本 (`conanfile.py`) | 许可证类型 | 合规与工程风险评估 | UVW 处置建议 |
| :--- | :--- | :--- | :--- | :--- |
| `qt` | `5.15.2` / `5.15.18` | LGPLv3 / GPLv3 / 商业 | **高风险**：5.15 标准支持已终止；LGPL 动态链接限制严格，且 QtWebEngine 体积庞大。 | **移除核心依赖**（Studio 桌面端可评估原生/ImGui/Slint/Tauri 或 Qt6 LGPL 隔离）。 |
| `openssl` | `1.1.1q` | OpenSSL / Apache | **高安全风险**：1.1.1 已于 2023 年停止安全更新（EOL）。 | **替换为 OpenSSL 3.x / BoringSSL / rustls**。 |
| `bullet3` | `3.25` | zlib | 许可友好，但单精度大世界受限、多线程扩展性不如 Jolt。 | **替换为 Jolt Physics (MIT)**。 |
| `v-hacd` | `4.1.0` | BSD-3-Clause | 许可友好，凸包分解可用。 | **保留/按需引入**。 |
| `cgltf` | `1.14` | MIT | 轻量纯 C glTF2 解析器，许可极佳。 | **保留或升级至 `fastgltf` (MIT)**。 |
| `draco` | `1.3.5` | Apache-2.0 | 版本过旧，现代 glTF 更常配合 `meshoptimizer`。 | **升级或使用 `meshoptimizer` (MIT)**。 |
| `etc2comp` / `gli` | `20170424` / `20210515` | Apache-2.0 / MIT | 上游已归档或多年未维护。 | **替换为 Basis Universal / KTX-Software (Apache-2.0)**。 |
| `openxr` | `1.1.46` | Apache-2.0 | 行业标准 VR/XR 接口，许可完全兼容。 | **保留并升级使用**。 |
| `openvr` / `ovr-sdk` | `2.15.6` / `1.35.0` | BSD-3 / Oculus 专有 | `ovr-sdk` 为专有协议；现代头显已统一走 OpenXR。 | **仅保留 OpenXR**。 |
| `steamworks` / `neuron` | `158a` / `12.2` | **专有商业 SDK** | **不可直接开源分发**，受 NDA/SDK 协议约束。 | **默认剔除**，仅作为可选商店插件按需隔离。 |
| `opus` / `webrtc-audio-processing` | `1.5.2` / `2.1` | BSD-3-Clause | 许可友好，语音编解码与降噪回声消除行业标准。 | **保留使用**。 |
| `libnode` (V8) | `22.23.4` | MIT | 体积巨大、内存占用高、C++ ABI 对齐要求苛刻。 | **替换为 Wasmtime (Apache-2.0) 或 Luau (MIT)**。 |
| `nlohmann_json` / `glm` | `3.11.2` / `0.9.9.5` | MIT | 许可友好，`glm` 需升级至 1.0+。 | **保留并升级**。 |
| `onetbb` | `2021.10.0` | Apache-2.0 | 许可友好，任务并行可用。 | **保留或使用轻量任务调度器**。 |

---

## 3. UVW 开源许可红线

1. **禁止引入 GPL/AGPL 强传染性库**进入 Viewer、Game Studio 或核心运行时。
2. **禁止在核心仓库内置专有商业 SDK 二进制**（如 Oculus SDK、Steamworks、Noitom Neuron）。
3. **所有新增第三方库必须经过 SPDX 标识登记**，确保与 Apache-2.0 / MIT / BSD / zlib 主干兼容。
