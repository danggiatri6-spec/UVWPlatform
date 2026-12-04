# High Fidelity Priscilla 女性 Avatar 皮肤资源提取与审计报告 (`PRISCILLA_SKIN_AUDIT.md`)

**审计目标**：评估 High Fidelity 历史 Priscilla 女性 Avatar 资源及其 Skin Texture 是否适合作为 UVW 女性人体皮肤母版候选。  
**工作目录**：`K:\UVW\research\overte_priscilla_extraction\`  
**合规声明**：未修改 `source/`、`include/`、`tests/`、`reference/`；未使用其他 Avatar 冒充 Priscilla。

---

## 一、 获取与回溯实测记录

| 状态 | 检查对象 / URL | 实测结果 | 证据文件 |
| :--- | :--- | :--- | :--- |
| **FAILED** | `https://hifi-public.s3.amazonaws.com/sam/models/skinRenderingTest/priscilla/priscilla.fst` | `HTTP/1.1 403 Forbidden`（`AmazonS3`, `<Code>AccessDenied</Code>`, `263 bytes` XML 错误响应） | [priscilla.fst](file:///K:/UVW/research/overte_priscilla_extraction/source/priscilla.fst)、[fst_headers.txt](file:///K:/UVW/research/overte_priscilla_extraction/reports/fst_headers.txt) |
| **VERIFIED** | Overte 源码库历史引用检索（`K:\UVW\reference\overte`） | 发现 2 条历史 `mpassets` URL：<br>1. `http://mpassets.highfidelity.com/e7565f93-8bc5-47c2-b6eb-b3b31d4a1339-v1/priscilla.fst`（`avatars.json`）<br>2. `http://mpassets.highfidelity.com/0c954ba0-4d87-4353-b65e-c45509f85658-v1/priscilla.fst`（`BetterClientSimulationBotFromRecording.js`） | [avatars.json](file:///K:/UVW/reference/overte/android/apps/interface/src/main/assets/avatars.json) |
| **FAILED** | 上述两条 `http://mpassets.highfidelity.com/.../priscilla.fst` | `curl: (52) Empty reply from server`（`HTTP_CODE:000`，旧域名服务已下线） | — |
| **VERIFIED** | Overte CDN 配置检查（`NetworkingConstants.h`） | `HF_PUBLIC_CDN_URL = ""`、`HF_MPASSETS_CDN_URL = ""`（Overte 已清空旧 High Fidelity 桶映射） | [NetworkingConstants.h](file:///K:/UVW/reference/overte/libraries/networking/src/NetworkingConstants.h#L56-L60) |
| **FAILED** | Overte CDN 尝试路径（`content.overte.org/{Public,MPAssets,Assets}/...`） | 均返回 `HTTP/1.1 404 Not Found` | — |
| **VERIFIED** | `https://content.overte.org/Bazaar/Avatars/` | 返回 `200 OK`（含 `Amanda`、`Amber`、`Kim`、`Sam`、`Summer`、`Tanya` 等，**不含 Priscilla**；按规则不以其他 Avatar 替代） | — |
| **NOT VERIFIED** | Wayback Machine CDX API 查询 | `curl: (28) Operation timed out after 10000 milliseconds` | — |

---

## 二、 依赖、纹理、模型与预览检查状态

由于 `priscilla.fst` 及上游托管桶均不可公开访问，后续步骤全部处于阻断状态：

- **步骤 2（FST/FBX 依赖解析）**：**NOT VERIFIED**（未取得有效 `.fst` 文件）。
- **步骤 3（纹理通道/分辨率/Alpha 检查）**：**NOT VERIFIED**（未取得任何纹理文件）。
- **步骤 4（FBX 人体结构/UV/骨骼/Morph 检查）**：**NOT VERIFIED**（未取得 FBX 模型）。
- **步骤 5（缩略图与通道预览生成）**：**NOT VERIFIED**（无原始纹理可供生成预览）。

---

## 三、 最终审计结论汇总

| 问题 | 结论状态 | 说明 |
| :--- | :--- | :--- |
| 1. 是否成功取得完整 Avatar 资源 | **FAILED** | S3 入口 `403 AccessDenied`，历史 `mpassets` 已下线，Overte CDN `404`。 |
| 2. 女性皮肤贴图的真实分辨率 | **NOT VERIFIED** | 未取得纹理，无法测量。 |
| 3. 是否具有独立 Head / Body 纹理 | **NOT VERIFIED** | 未取得 FST/FBX/纹理，无法验证。 |
| 4. 面部 UV 是否适合高分辨率皮肤 | **NOT VERIFIED** | 未取得 FBX 网格与 UV 数据。 |
| 5. 是否存在 Normal / Roughness 等通道 | **NOT VERIFIED** | 未取得材质与纹理文件。 |
| 6. 能否作为 UVW Skin 母版候选 | **NOT VERIFIED（当前不可用）** | 资源已不可获取，且无法验证技术规格与授权。 |
| 7. 资源许可证和商业使用授权是否确认 | **NOT VERIFIED** | 原始 High Fidelity S3/Marketplace 资产未附带可验证的商业再分发许可，**存在版权与合规风险**。 |

---

## 四、 后续建议

1. 若项目组内部持有合法备份，需先核查其原始商业授权协议后再决定是否作为内部参考；
2. 建议 UVW 的女性皮肤母版及 USUV 标准头模直接基于**开源可控协议（CC0 / CC-BY / 自研拓扑）**构建（如 MakeHuman / Blender 自研拓扑 + PBR 4K 贴图），避免依赖已失效且授权不明的 High Fidelity 历史 S3 资产。
