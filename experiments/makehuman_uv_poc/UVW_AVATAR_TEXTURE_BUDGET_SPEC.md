# Stage G-6: UVW Avatar 纹理预算规范 (`UVW_AVATAR_TEXTURE_BUDGET_SPEC.md`)

- **实测依据**：`stage_be_metrics.json`（512/1024/2048 实测 PNG）与 MakeHuman `2048×2048` 实测皮肤样本（`1.04–5.85 MB` PNG）。

---

## 一、Desktop Profile（桌面端默认社交与特写标准）

| 纹理名称 | 分辨率 | 通道 | 源格式 | 运行期 GPU 格式 | Mipmap | 实测源 PNG 大小 (程序/照片参考) | GPU 压缩显存 (含 Mip 1.33×) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `Head_Albedo` | `1024×1024` | RGB (sRGB) | PNG / KTX2 | **BC7** (8 bpp) | 11 级 (`1024..1`) | `~30 KB` / `~1.0–1.5 MB` | `1.33 MB` |
| `Head_Normal` | `1024×1024` | RG (Tangent) | PNG / KTX2 | **BC5** (8 bpp) | 11 级 | `~14 KB` / `~0.8–1.2 MB` | `1.33 MB` |
| `Body_Albedo` | `1024×1024` | RGB (sRGB) | PNG / KTX2 | **BC7** (8 bpp) | 11 级 | `~30 KB` / `~1.0–1.5 MB` | `1.33 MB` |
| `Body_Normal` | `1024×1024` | RG (Tangent) | PNG / KTX2 | **BC5** (8 bpp) | 11 级 | `~14 KB` / `~0.8–1.2 MB` | `1.33 MB` |
| `Skin_Roughness` | `512×512` | R (Linear) | PNG / KTX2 | **BC4** (4 bpp) | 10 级 | `~1–5 KB` / `~0.2 MB` | `0.17 MB` |
| **Desktop 合计** | — | — | — | **BC4/BC5/BC7** | 完整 Mip 链 | `~89 KB` / `~4–5.6 MB` | **`5.49 MB` / 角色** *(未压缩 RGBA8 为 `21.6 MB`)* |

---

## 二、Mobile Social Profile（移动端与远距离 LOD 标准）

| 纹理名称 | 分辨率 | 通道 | 运行期 GPU 格式 (ASTC / ETC2) | Mipmap | ASTC 4×4 (8 bpp) 显存 | ASTC 6×6 (3.56 bpp) 显存 | ETC2 RGB/RG 显存 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `Head_Albedo` | `512×512` | RGB (sRGB) | ASTC 4×4 / ETC2 RGB8 | 10 级 | `0.33 MB` | `0.15 MB` | `0.17 MB` |
| `Head_Normal` | `512×512` | RG (Tangent) | ASTC 4×4 / ETC2 RG11 | 10 级 | `0.33 MB` | `0.15 MB` | `0.33 MB` |
| `Body_Albedo` | `512×512` | RGB (sRGB) | ASTC 4×4 / ETC2 RGB8 | 10 级 | `0.33 MB` | `0.15 MB` | `0.17 MB` |
| `Body_Normal` | `512×512` | RG (Tangent) | ASTC 4×4 / ETC2 RG11 | 10 级 | `0.33 MB` | `0.15 MB` | `0.33 MB` |
| `Skin_Roughness` | `512×512` | R (Linear) | ASTC 6×6 / ETC2 R11 | 10 级 | `0.15 MB` | `0.15 MB` | `0.17 MB` |
| **Mobile 合计** | — | — | — | — | **`1.47 MB` / 角色** | **`0.75 MB` / 角色** | **`1.17 MB` / 角色** |

---

## 三、桌面端 BC5/BC7 vs 移动端 ASTC/ETC2 选型结论

1. **桌面端**统一使用 **KTX2 + BC7 (Albedo) + BC5 (Normal) + BC4 (Roughness)**，单角色仅 **`5.49 MB`** VRAM（比未压缩 `21.6 MB` 节省 **74.6%**，30 人同屏仅 `~165 MB` 皮肤显存）。
2. **移动端**优先使用 **KTX2 + ASTC 4×4（头部）/ ASTC 6×6（身体）**，回退 **ETC2**；单角色仅 **`0.75–1.47 MB`** VRAM，30 人同屏控制在 `~23–44 MB` 内。
3. **禁止将双 `2048×2048` 作为任何端的默认配置**。
