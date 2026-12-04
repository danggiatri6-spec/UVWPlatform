# Milestone 1D-1 模块边界与设计审查 (`MILESTONE_1D_1_DESIGN_REVIEW.md`)

---

## 1. 模块拆分评估：`avatar_core` vs `avatar_asset`

- **结论**：将 `avatar_asset` 拆分为独立静态库目标（链接 `uvw::avatar_core`）是合理的：
  1. `avatar_core` 保持极简，仅依赖 `glm`，只负责骨架、数学、BindPose 与 Canonical Registry；
  2. `avatar_asset` 组合 `avatar_core` 类型，承载网格、材质、蒙皮权重、Morph、外观配置与资源索引；
  3. 未来 `avatar_runtime` 与 `avatar_import` 可分别单向依赖 `avatar_asset`，形成清晰无环依赖（DAG），避免“巨型 C++ 工程”。
- **防重复检查**：`avatar_asset` **不**重新定义 `Transform`、`SkeletonDefinition`、`BindPose`、`CanonicalRigBinding`、`CanonicalReferencePose` 或 `BoneID`，全部通过 `#include <uvw/avatar/...>` 复用。

---

## 2. 与 Canonical Rig 1.0 和 `.uvwa` 1.0 的兼容性核对

- **Canonical Rig 1.0**：完全兼容，未改动任何已冻结的 `BoneID`、Core 15+7 规则或 Extended `0x0100–0x011D` 区间。
- **`.uvwa` 1.0**：`AvatarAsset` 的内存结构与 [UVWA_FORMAT_SPEC.md](file:///K:/UVW/docs/UVWA_FORMAT_SPEC.md) 的 16 个逻辑域一一对应（`resources[]` 保留稳定 `resourceId`、相对 `uri`、字节数与 `sha256`），不另起第二套格式。
- **扩展数据**：使用纯 C++20 轻量值树 `ExtensionValue`（零额外第三方 JSON 库依赖）承载未知扩展，支持 Round-Trip 保留。
