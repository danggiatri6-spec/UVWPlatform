# Stage E: 颈部接缝测试报告 (`NECK_SEAM_TEST_REPORT.md`)

- **测试工具**：Blender `4.2.9 LTS` `BLENDER_EEVEE_NEXT`（64 samples，960×720）
- **测试模型**：`MPFB_Female_Base`（`19,158` 顶点，`53` 骨骼 `game_engine` Rig）
- **测试贴图**：`1024×1024` Head / Body Albedo、Normal、Roughness

---

## 一、实测项目与渲染证据

| 测试场景 | 渲染截图 | 验证内容 | 实测结果 |
| :--- | :--- | :--- | :--- |
| **1. 中立站姿 + 双面光照** | `renders/neck_seam_neutral.png` | Albedo 颜色连续性、Normal 方向连续性、Roughness 连续性 | **通过**：在 `z_norm ∈ [0.815, 0.855]`（`274` 面重叠过渡带）经 `UVW_NeckBlend` 线性混合后，颈部无可见色差阶跃或法线断层。 |
| **2. 转头 30° + 低头 16° 骨骼变形** | `renders/neck_seam_head_turn_nod.png` | 颈部拉伸变形下的接缝稳定性与侧逆光（Key + Rim Light）表现 | **通过**：`UVW_NeckBlend` 为顶点属性权重，随骨骼蒙皮同步变形，转头与低头时过渡带依然平滑，无撕裂或接缝暴露。 |
| **3. 深色肤色（Dark Tone）+ 侧逆光** | `renders/neck_seam_dark_tone.png` | 低明度肤色在高反差边缘光下的色阶断层检查 | **通过**：深色肤色下未见高光/粗糙度跳变或边界暗线。 |

---

## 二、局限性与边界说明

1. **当前测试贴图局限**：本 PoC 阶段生成的程序化 CC0 贴图在颈部边缘保持一致基底色与平坦法线；若未来引入真实扫描/手绘皮肤（Head 与 Body 由不同美术单独绘制），若边缘色相或毛孔法线强度不一致，即使有 `274` 面过渡带，仍需要 **在资产管线中对颈部 16–32 px 边缘执行自动颜色匹配 / 羽化烘焙（Seam Bleed / Color Match）**。
2. **标准 GLB 查看器限制**：标准 glTF 2.0 PBR 材质原生不支持自定义 `UVW_NeckBlend` 多 UV 混合节点；因此导出通用 `.glb` 时若退化为双材质硬切分，颈部必须依赖“边缘像素对齐烘焙”而非运行时双贴图混合。
