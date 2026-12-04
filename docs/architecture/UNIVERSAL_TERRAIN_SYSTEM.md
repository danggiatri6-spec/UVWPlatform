# UVW Universal Terrain & Height-Layer Material System

**Status:** Architecture decision baseline / implementation not yet approved  
**Date:** 2026-12-04  
**Target:** Windows PC first; desktop-first and XR-ready  
**Scope:** Terrain representation, land editing, elevation-driven surface materials, persistence and validation

## 1. Product decision

UVW will use an **SL-style heightfield land editing workflow** as the first-generation world terrain authoring model. The user edits land through intuitive brush tools rather than directly editing arbitrary triangle topology.

The terrain appearance will be produced by a **user-configurable multi-layer elevation-driven material system**. Creators may add, remove, reorder, enable or disable material layers and define each layer's elevation interval and transition range. The authoring model must not impose a fixed four-layer or eight-layer limit.

This is a decision about the user-facing land authoring model and data model. It does not require the renderer to use square polygons: the renderer may triangulate heightfield samples internally for GPU rendering and collision. Those implementation triangles are not user-editable material regions.

## 2. Separate three independent resolutions

Do not conflate these values:

1. **Height sample spacing:** horizontal distance between stored terrain height samples. It controls geometric detail.
2. **Terrain chunk size:** world-space area streamed, updated, persisted or culled as a unit.
3. **Material rule precision / texture resolution:** elevation thresholds and transition widths are authored independently from the height sample spacing; texture texel density is another independent setting.

A centimetre-level material threshold does **not** require a one-centimetre terrain grid. For example, a material rule may start at 25.37 m even when the heightfield sample spacing is 0.5 m or 1 m.

Do not freeze final height sample spacing or chunk size from discussion alone. Benchmark candidate values (height sample spacing: 1.0 m, 0.5 m, 0.25 m; chunk edge: 32 m, 64 m, 128 m) on representative Windows hardware before locking defaults.

## 3. Heightfield and land editing

### 3.1 Authoring representation

- Store terrain as a heightfield per terrain tile/chunk with explicit world origin, horizontal scale, vertical scale, dimensions and version.
- Keep terrain height data independent from material-layer definitions and texture assets.
- Use a stable world-space coordinate convention and deterministic boundary ownership / shared-edge rules between adjacent chunks.
- Use an explicit vertical unit and conversion policy. The authoring interface displays metres and permits centimetre-level numeric input.
- The canonical serialized precision and quantization (for example integer centimetres versus millimetres or float storage) must be selected after precision, range, compression and round-trip tests. Do not claim that centimetre-level material thresholds imply centimetre geometric sampling.

### 3.2 First-generation editing tools

Provide familiar land-editing operations:
- Raise / lower.
- Smooth.
- Flatten to a chosen target elevation.
- Brush radius, strength, falloff and shape.
- Numeric target-height input.
- Region/brush selection.
- Undo / redo and bounded edit history.
- Local dirty-region updates rather than rebuilding an entire world tile.

The first-generation workflow is deliberately not a SketchUp-like free-form triangle modeling tool.

## 4. Configurable elevation-driven material layers

Each terrain profile contains an ordered collection of material-layer definitions. Layer count is data-driven and must not be hard-coded to four or eight in the authoring schema.

Each layer should define:
- Stable layer ID and display name.
- Enabled state and display/order priority.
- Material asset reference and PBR channels available for that material (Base Color, Normal, Roughness; additional channels are optional).
- Lower and upper elevation thresholds, represented in a documented canonical unit.
- Lower and upper transition widths / blend curves.
- Optional slope influence (minimum/maximum slope and transition widths).
- Texture world scale / tiling parameters.
- Optional seasonal or biome condition extension points, not required for the first prototype.

### 4.1 Elevation precision

- UI numeric input and serialized material-rule thresholds must support centimetre increments (0.01 m).
- The threshold is a rule parameter, not a promise about geometric sample spacing.
- Use deterministic comparisons and explicit rounding/conversion rules. Prefer fixed-point integer units for rule thresholds if validated by implementation; avoid inconsistent float-to-centimetre conversions.
- Support overlapping elevation intervals. Do not force mutually exclusive bands.
- Blend weights must be normalized and deterministic when multiple layers are active.

### 4.2 Material evaluation

The initial evaluation order:
1. Read terrain world elevation.
2. Evaluate each enabled layer's lower/upper elevation interval and transition curves.
3. Optionally apply slope influence as a modifier.
4. Combine active layer weights and normalize.
5. Sample the referenced PBR material textures using world-space or terrain-stable UVs.

A layer's transition width is independent from its elevation interval. This permits soft transitions rather than visible horizontal bands. If multiple layers overlap, the documented priority/blending policy must define the result; do not rely on incidental array order.

### 4.3 Optional manual override

Keep an extension point for future local material painting / manual masks. It is not required for the first milestone and must not turn the initial terrain authoring workflow into arbitrary triangle painting. If implemented later, manual overrides must be stored separately from elevation rules so users can change terrain height without losing authored material intent.

## 5. Rendering and performance constraints

- Do not create one independent texture or draw call per triangle.
- Keep material definitions and material assets shared; per-chunk data should contain compact references and only the necessary blend/control data.
- Evaluate GPU approaches such as texture arrays, virtual texturing or paged material sets only after a working prototype and profiling. Do not mandate one technique before measuring target hardware.
- A creator may define many layers, but the renderer must have an explicit per-chunk active-material budget, fallback policy and diagnostic when a profile exceeds the budget. The authoring schema remains extensible; runtime cost is bounded.
- Use distance/visibility-based material simplification and LOD. Near terrain may use full PBR blending; distant terrain may use reduced layer evaluation.
- Keep Base Color / Normal / Roughness asset resolution and streaming budgets independent from heightfield resolution. Avoid requiring textures above 2K by default; justify higher resolutions with measurements.
- Avoid full-chunk rebuilds for small brush edits. Track dirty height and material regions separately.

## 6. Persistence and synchronization

Persist separately:
- Heightfield samples and terrain geometry metadata.
- Terrain material profile and ordered layer definitions.
- Referenced material assets and their content identifiers / versions.
- Optional future manual material override data.
- Edit history only if required by the chosen undo/redo persistence model.

Changes must be versioned. Define chunk boundary consistency, partial updates, conflict handling and network replication semantics before multiplayer implementation. A height edit must not silently overwrite the material profile.

## 7. Suggested module boundaries

Names are provisional; align with existing repository conventions before implementation:
- `uvw_terrain_core`: coordinate, units, IDs, shared value types and validation.
- `uvw_terrain_heightfield`: heightfield storage, sampling, editing operations and chunk boundaries.
- `uvw_terrain_material`: material-layer definitions, elevation/slope rules and deterministic weight evaluation.
- `uvw_terrain_persistence`: versioned serialization and incremental save/load.
- `uvw_terrain_render_adapter`: renderer-facing mesh/texture/material upload boundary; no renderer dependency in core.
- `uvw_terrain_collision_adapter`: collision representation and update boundary.

Do not create all modules merely as empty scaffolding. First audit existing source and prove the data contracts with a small end-to-end prototype.

## 8. First implementation milestone

Before production implementation:
1. Audit current UVW repository and Overte source for reusable terrain, heightfield, material and streaming code. Record provenance and license.
2. Define versioned data contracts for heightfield chunks and material profiles.
3. Build a 256 m × 256 m representative test terrain with multiple elevation layers, overlapping bands and centimetre-level rule thresholds.
4. Demonstrate raise/lower, smooth and flatten operations.
5. Demonstrate at least six configurable material layers, with no schema-level fixed layer count; include overlapping thresholds and soft transitions.
6. Measure CPU time, GPU time, memory, texture residency, chunk update cost and frame time on a documented Windows PC configuration.
7. Compare candidate sample spacing and chunk sizes; do not invent performance numbers.
8. Test adjacent chunk seams, save/load round trip, deterministic material weights and height-edit/material-profile independence.

## 9. Acceptance criteria

- [ ] Land is edited through heightfield brush tools, not arbitrary triangle selection.
- [ ] Material layer count is configurable and not hard-coded to four/eight.
- [ ] Elevation thresholds accept 0.01 m increments.
- [ ] Height sample spacing is demonstrably independent from material threshold precision.
- [ ] Overlapping layers blend without hard horizontal seams.
- [ ] Slope influence can be enabled independently of elevation rules.
- [ ] Height edits preserve material-layer definitions.
- [ ] Local edits update only affected regions.
- [ ] Adjacent chunks show no visible height or material seams.
- [ ] Save/load round trip preserves heights, layer order, thresholds, transitions and material references.
- [ ] Performance report includes hardware, settings, methodology and measured results.
- [ ] No claim of production readiness until the above tests pass.

## 10. Explicit non-goals for the first milestone

- Free-form SketchUp-style triangle topology editing.
- User-authored per-triangle material patches.
- Unlimited simultaneous GPU material sampling.
- Mandatory 1 cm heightfield sample spacing.
- Locking 0.5 m sample spacing or 64 m chunks without benchmarks.
- Full biome, weather, snow accumulation or seasonal simulation (leave extension points only).

## 11. Open decisions

- Canonical stored height precision and quantization.
- Final height sample spacing and chunk edge size.
- Material evaluation implementation and per-chunk GPU layer budget.
- Whether slope influence is in the first prototype or second iteration.
- Whether manual material masks are needed after elevation-driven materials are evaluated in practice.
