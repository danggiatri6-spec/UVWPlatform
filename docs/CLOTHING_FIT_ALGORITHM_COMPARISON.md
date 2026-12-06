# Clothing Fit Algorithm Comparison and UVW Adoption Plan

Date: 2026-12-06

This document extends `EXTERNAL_AVATAR_CLOTHING_PIPELINE_RESEARCH.md` with direct source-code findings from OpenFitter and avatar-cloth-fit. The goal is to select algorithms by problem class rather than copy one add-on wholesale.

## 1. The problems are different

UVW must not treat all clothing operations as one deformation algorithm:

| Problem | Correct input/output | Candidate method |
|---|---|---|
| Attach a garment to one known base topology | Garment vertex -> body triangle + barycentric weights + offset | MHCLO-style surface binding |
| Refit the same garment to a different body shape on the same topology | Current body morph positions -> fitted garment positions | MHCLO evaluation and scale references |
| Transfer clothing between different body topologies | Source body shape -> target body shape, preserving garment detail | Offline RBF / surface correspondence / manual correction |
| Transfer skin weights to garment | Body weights + garment surface correspondence -> garment weights | Barycentric interpolation, then constrained refinement |
| Validate animation deformation | Rest mesh + pose set + skin weights -> strain/collapse/fold evidence | Pose-driven QA and deformation metrics |
| Create a garment from scratch | 2D patterns, seams, cloth simulation -> garment mesh | OpenSew-like authoring |

These methods are complementary, not interchangeable.

## 2. OpenFitter: RBF body-shape transfer

Repository: https://github.com/Limitex/open-fitter

Relevant source:
- https://github.com/Limitex/open-fitter/blob/master/Blender~/rbf_exporter.py
- https://github.com/Limitex/open-fitter/blob/master/Runtime/RBFDeformer.cs
- https://github.com/Limitex/open-fitter/blob/master/Runtime/BoneDeformer.cs

### 2.1 Algorithm observed in source

The Blender exporter constructs a multi-quadric radial basis function deformation field:

`phi(r) = sqrt(r^2 + epsilon^2)`

It solves the augmented system:

`[ Phi  P ] [ W ] = [ displacement ]`
`[ P^T 0 ] [ A ]   [     0      ]`

where `P=[1,x,y,z]`, the source shape-key vertex positions are the control centers, and the right-hand side is the source-to-target shape-key displacement. A diagonal smoothing term can be added to `Phi`. The exporter filters control points whose displacement magnitude is at or below 0.0001 Blender units and estimates epsilon from 1.5 times the average nearest-neighbour spacing of a deterministic sample of up to 1000 points.

The Unity runtime evaluates the radial field at every target mesh vertex and applies the polynomial component. It processes all registered skinned mesh renderers, preserving the original mesh and writing a preview copy. The exporter/runtime also explicitly converts Blender coordinates to Unity coordinates.

### 2.2 Strengths

- Transfers a smooth displacement field, not only sparse landmark positions.
- Can move multiple clothing meshes using one exported deformation field.
- Separates body-shape transfer from the runtime skeleton.
- Is a useful offline conversion step when the source and target body have related shape semantics.

### 2.3 Limitations visible in the implementation

- The dense pairwise distance/kernel matrix requires quadratic memory and a dense linear solve has cubic time complexity. It is unsuitable as an unbounded per-frame runtime operation.
- The fallback least-squares solve perturbs the whole system with a fixed diagonal value; this is a recovery path, not proof of a well-conditioned fit.
- Filtering small displacements changes the field support and can lose subtle local motion.
- A global smooth field can overshoot around thin structures, garment openings, folds, and disconnected islands unless constrained or post-corrected.
- The code assumes the source and target shape-key vertices have matching correspondence. It is not a general cross-topology surface matcher.
- The Unity-side transform conversion is specific to its Blender-to-Unity coordinate convention; UVW must not copy that axis mapping into its MakeHuman Y-up contract.

### 2.4 UVW decision

Use RBF only as an **offline optional body-shape transfer/baking tool**, never as the primary MHCLO runtime fitter and never as an unbounded per-frame solver.

For production, require:
- explicit source and target topology IDs and versions;
- deterministic control-point selection;
- coordinate-space metadata and unit scale;
- regularization/conditioning diagnostics;
- per-island or per-region fitting for disconnected pieces;
- displacement and Jacobian/strain limits;
- a manual correction shape key;
- pose and collision QA after transfer.

A sparse/local RBF or compact-support kernel should be evaluated before any implementation intended for dense body meshes.

## 3. avatar-cloth-fit: weight refinement and pose-driven QA

Repository: https://github.com/Peppxrr/avatar-cloth-fit

Relevant source:
- https://github.com/Peppxrr/avatar-cloth-fit/blob/main/avatar_cloth_fit/solver.py
- https://github.com/Peppxrr/avatar-cloth-fit/blob/main/avatar_cloth_fit/topology.py
- https://github.com/Peppxrr/avatar-cloth-fit/blob/main/avatar_cloth_fit/geometry.py
- https://github.com/Peppxrr/avatar-cloth-fit/blob/main/avatar_cloth_fit/quality.py
- https://github.com/Peppxrr/avatar-cloth-fit/blob/main/avatar_cloth_fit/engine.py

This project is more valuable to UVW as a weight-transfer/refinement and quality-assurance reference than as a garment fit format.

### 3.1 Constrained skin-weight projection

Its solver:
- keeps explicitly locked influences fixed;
- clamps transferred values to nonnegative weights;
- enforces a configurable maximum influence count (default four);
- projects the remaining weights onto the available normalized weight budget;
- smooths the **change from baseline weights**, rather than repeatedly smoothing the full weights.

The last point matters: repeated smoothing of the full field can blur the original transferred transitions. Smoothing only the refinement update retains the initial transfer's structure.

The graph is geometry-aware: cotangent edge weights and lumped vertex areas make smoothing less dependent on local triangulation density. Disconnected mesh islands do not exchange updates. Degenerate/sliver faces are excluded from reliable angle-based weights.

### 3.2 Pose-driven fitting

The engine evaluates a suite of humanoid poses, estimates deformation/collision evidence, and refines garment weights while preserving locked groups and an influence limit. It distinguishes flexible surfaces, belts, and rigid hardware; hardware can receive a shared correction rather than a vertex-by-vertex bend.

This separation is useful for UVW: a fabric shirt, a belt, a metal buckle, and a rigid shoe sole should not all receive the same fitting and weight-transfer behavior.

### 3.3 Quality metrics worth adopting

The inspected quality module measures:
- edge stretch and compression relative to rest lengths;
- collapsed faces relative to rest area;
- inverted faces using the expected transformed rest normal;
- folds between adjacent faces;
- abrupt weight transitions relative to the source body's own weight-transition rate.

Its current reporting thresholds include edge length above 1.35x rest as stretched, below 0.6x as compressed, and face area below 0.2x rest as collapsed. These are project-specific heuristics, not universal acceptance standards; UVW should expose thresholds and calibrate them against its own avatar and clothing assets.

### 3.4 UVW decision

Adopt these concepts in an offline **Clothing Weight Transfer and Pose QA** stage:
1. Start from MHCLO barycentric interpolation or MHW overrides.
2. Preserve user-locked groups/influences.
3. Optionally refine weights using a topology-aware graph.
4. Keep a strict influence budget for the target runtime profile while preserving the high-precision source weights in the asset.
5. Evaluate a standard pose suite and record strain, collapse, inversion, folds, and weight-transition warnings.
6. Keep the QA report and correction data as separate metadata; do not pollute the bone influence namespace with diagnostic masks.

UVW's asset format currently supports variable influences and signed MHCLO interpolation. Therefore, do not replace its canonical high-precision asset representation with the external tool's four-influence, nonnegative Blender editing representation. Apply any four-influence reduction only as a target-specific runtime/export profile.

## 4. OpenSew 2: garment creation rather than garment fitting

Repository: https://github.com/MarcelloMorettoni/opensew-2

OpenSew is a pattern-first Blender workflow: draft 2D garment panels, sew them, and use Blender cloth simulation to drape the garment onto a fitting body. It includes garment presets and layered outfits.

This solves a different production problem from MHCLO. It can create the initial garment surface, but a simulated garment still needs topology cleanup, UV/material authoring, source-body correspondence, weight transfer, and pose validation before it is ready for UVW.

**UVW decision:** keep pattern-based garment creation as a future content-production path. Do not make cloth simulation a runtime dependency.

## 5. Recommended UVW architecture

### Stage A — Garment authoring
- Start with MPFB2 MakeClothes-compatible authoring for the first supported base topology.
- Provide optional pattern-based garment creation through Blender tools.
- Store source topology identity per body mesh and preserve source IDs through UV seams and material splits.
- Require explicit garment region classification: flexible fabric, belt/strap, rigid hardware, and optional secondary-bone regions.

### Stage B — Surface binding and shape fitting
- Use MHCLO barycentric attachments as the deterministic baseline.
- Keep the scale-reference and coordinate-space contract explicit.
- For different body topologies, run offline correspondence and optional local RBF transfer, then bake the result to a new target-topology garment binding.
- Never silently substitute nearest-vertex guesses for ambiguous surface correspondence.

### Stage C — Skinning
- Interpolate body skinning through the same barycentric map.
- Allow manual MHW-style overrides and locked influences.
- Preserve high-precision variable-influence weights in UVW assets.
- Generate reduced influence profiles only for render backends that require them.

### Stage D — Quality assurance
- Evaluate representative full-body and extreme poses.
- Report stretch, compression, collapsed/inverted faces, fold-over, and abrupt weight transitions.
- Check collision and inter-layer behavior.
- Require a visual review before marking an asset production-ready.

### Stage E — Runtime
- Runtime performs deterministic MHCLO/barycentric evaluation, morph updates, and skeleton skinning.
- Runtime does not solve dense RBF systems or run Blender cloth simulation.
- Cache derived garment positions/frames where possible and invalidate them from explicit body morph/pose revisions.

## 6. Next implementation tasks

1. Add a standalone pose-QA data contract to UVW's clothing asset/tooling layer, including per-pose metrics and acceptance status.
2. Implement topology-aware garment weight refinement as an offline authoring tool, preserving locked influences and source high-precision weights.
3. Add explicit garment part roles so fabric, belts, and rigid accessories use different fitting constraints.
4. Build an offline body-shape transfer prototype with a sparse/local RBF option and a small deterministic test fixture.
5. Add golden tests for disconnected garment islands, thin straps, buckles, degenerate faces, locked weights, and extreme poses.
6. Only after the tooling is validated, expose authoring controls in Blender and add the GLB metadata needed by the runtime.

## 7. Evidence boundaries

The above descriptions come from the cited public source repositories and code paths. They do not establish that the tools are compatible with UVW's asset schema, canonical skeleton, topology fingerprints, or runtime renderer without adaptation and integration tests. No claim is made here that Blender/Unity runtime behavior has been executed inside UVW.
