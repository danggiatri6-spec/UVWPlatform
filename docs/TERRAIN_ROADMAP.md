# UVW Terrain System Roadmap

**Status:** Proposed; no terrain implementation is claimed by this document  
**Architecture baseline:** [Universal Terrain & Height-Layer Material System](../architecture/UNIVERSAL_TERRAIN_SYSTEM.md)

## T0 — Repository and upstream audit

- [ ] Inspect current UVW terrain-related source, CMake targets, tests and documentation.
- [ ] Inspect Overte upstream for reusable heightfield, terrain editing, material blending, collision and streaming components.
- [ ] Record exact source paths, commit identifiers, license/provenance and dependencies.
- [ ] Identify conflicts with the existing renderer and world runtime architecture.
- **Exit:** an evidence-based reuse/gap report; no speculative implementation.

## T1 — Data contracts and deterministic evaluator

- [ ] Define versioned heightfield chunk schema and coordinate/unit conventions.
- [ ] Define configurable material-layer schema with centimetre-level elevation thresholds.
- [ ] Define overlapping interval and transition-curve semantics.
- [ ] Implement a pure CPU material-weight evaluator with deterministic normalization.
- [ ] Add tests for exact threshold boundaries, centimetre increments, overlap, disabled layers and invalid profiles.
- **Exit:** schema validation and unit tests pass; no renderer dependency.

## T2 — Heightfield editing prototype

- [ ] Implement raise/lower, smooth and flatten on a test heightfield.
- [ ] Add brush radius, strength, falloff and numeric target elevation.
- [ ] Add undo/redo for bounded local edits.
- [ ] Verify chunk-edge continuity and local dirty-region tracking.
- **Exit:** repeatable edit tests and save/load round trip pass.

## T3 — Multi-layer material prototype

- [ ] Demonstrate at least six configurable layers without a fixed schema limit.
- [ ] Demonstrate overlapping elevation ranges and smooth transitions.
- [ ] Add slope influence only after baseline elevation blending is validated.
- [ ] Connect PBR material references and world-space texture scaling.
- [ ] Profile texture residency, active layer count and material evaluation cost.
- **Exit:** no obvious band seams; measured performance and memory report available.

## T4 — Renderer and collision integration

- [ ] Integrate renderer adapter without leaking renderer types into terrain core.
- [ ] Generate/update terrain render geometry from heightfield chunks.
- [ ] Integrate collision updates and validate edit-to-collision latency.
- [ ] Add distance-based LOD and material simplification.
- **Exit:** interactive terrain prototype runs on Windows PC with documented measurements.

## T5 — Creator Mode integration

- [ ] Add a Terrain workspace to Creator Mode.
- [ ] Keep Player Mode free of editing UI.
- [ ] Provide layer list, add/remove/reorder/enable controls, numeric elevation fields and transition controls.
- [ ] Provide familiar land brushes: raise/lower, smooth, flatten.
- **Exit:** a creator can edit terrain and configure its surface layers without external tools.

## Constraints

- Do not modify Avatar or unrelated World Runtime modules.
- Do not edit `main`; work on a dedicated feature branch/worktree and submit a PR.
- Do not claim builds, tests or profiling that were not executed.
- Update this roadmap and the architecture decision document whenever scope or interfaces change.
- Do not lock height sample spacing or chunk dimensions until measured comparisons are complete.
