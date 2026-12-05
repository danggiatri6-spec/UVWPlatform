# Priscilla 女性 Avatar 皮肤资源审计结论 (`PRISCILLA_SKIN_AUDIT_SUMMARY.md`)

**状态**：**FAILED / 资源不可获取**（详细证据见 [PRISCILLA_SKIN_AUDIT.md](file:///K:/UVW/research/overte_priscilla_extraction/reports/PRISCILLA_SKIN_AUDIT.md)）

## 核心结论

1. **资源获取失败**：
   - 指定入口 `https://hifi-public.s3.amazonaws.com/sam/models/skinRenderingTest/priscilla/priscilla.fst` 返回 `HTTP 403 Forbidden (AccessDenied)`；
   - Overte 源码库检索到的 `mpassets.highfidelity.com` 历史链接已下线（空响应 `HTTP 000`）；
   - `https://content.overte.org/` 对应路径返回 `404`，`Bazaar/Avatars/` 中无 Priscilla。
2. **技术与授权均未验证（NOT VERIFIED）**：因未取得 `.fst`、FBX 与纹理文件，分辨率、Head/Body 独立贴图、面部 UV 占比、Normal/Roughness 通道及商业使用授权均无法确认。
3. **对 UVW Skin 系统的建议**：不将 Priscilla 列为 UVW 女性皮肤母版候选；建议直接采用**自研/CC0 拓扑与 USUV 标准**构建可控皮肤资产。
