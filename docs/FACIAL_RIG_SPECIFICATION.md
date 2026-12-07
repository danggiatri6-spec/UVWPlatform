# Facial Rig Specification and Gap Review

**Status: PROPOSED — NOT APPROVED**  
**Scope:** documentation-only architecture review. No BoneID, generated registry, runtime code, asset schema, or normative specification is changed by this document.

## 1. Purpose

Define a single, format-independent facial capability model for UVW. Separate four concepts that must not be conflated:

1. **Facial skeletal joints** — transforms in the actual deform skeleton, used only where rigid/articulated motion is appropriate.
2. **Morph targets / BlendShapes** — mesh-space deltas, including permanent appearance shaping and dynamic expression deformation.
3. **Logical expression channels** — stable semantic controls consumed by the runtime, independent of any source format's names or implementation.
4. **Procedural controllers** — blink, gaze, eyelid follow, lip-sync, and other time-dependent signal generators that write logical channels and/or skeletal controls.

VRM, glTF, ARKit, Bento, and native assets are import/authoring inputs. They must converge on the same AvatarAsset and runtime path; no format-specific facial runtime is permitted.

## 2. Source requirements that this review preserves

The project development document establishes the following requirements:

- P1133: real-time expression animation includes Lip-Sync, Gaze, blinking, and ARKit 52; it is high-frequency per-frame data and additive.
- P1139–P1143: the five-stage pipeline separates skeleton proportion, permanent static morph, clothing adaptation, dynamic expression/Lip-Sync, and animation/skinning. Stage 2 is a persistent appearance operation; Stage 4 is a per-frame dynamic operation.
- P1150: the design document calls for 32+ facial micro-expression bones covering eyes, jaw, upper/lower tongue, upper/lower lips, cheek, and eyebrow subdivisions.
- P1154 and Table 12: appearance parameters are normalized to [0,1], persisted/network-quantized as uint16; face, eyes, nose, mouth, body, and detail controls have distinct driving mechanisms and dependencies.
- P1161: dynamic expression morphs use the `expr_*` namespace and align with ARKit 52 naming.
- P652: all facial expression inputs must pass through one ExpressionMixer; VRM BlendShapes and SL/Bento facial inputs must not use separate runtime drivers.
- P732: ExpressionMixer is an abstract expression system, not merely a BlendShape list. One semantic signal may fan out to bone transforms, Morph weights, material/texture parameters, and eye-direction algorithms.
- P762/P765: Stage 1 freezes the facial/rig contract and Stage 4 implements Morph + Face.

The source also describes 110+ classic appearance sliders. These are not 110+ real-time expression channels and must not be conflated with ARKit 52.

## 3. Current repository audit (main)

### 3.1 Registry

`source/avatar_core/schema/canonical_bones.json` is the registry source of truth. The generated table currently contains 64 entries:

- 22 Core bones.
- 30 finger bones.
- 4 facial Extended bones: `LeftEye` (512), `RightEye` (513), `Jaw` (514), `Tongue` (515).
- 8 twist bones.

The facial entries are optional Extended bones. The registry does not currently define the 32+ facial-joint inventory from P1150. This document does not allocate IDs or propose changing existing IDs.

### 3.2 Existing runtime code (partial implementation, not a completed facial system)

The repository does contain facial and morph runtime code; it must not be described as wholly absent:

- `FacialAnimator` combines Base (blink/eyelid), Speech (15 visemes), and Mood/Override layers.
- `ProceduralBlink` generates a blink weight.
- `EyeGazeController` clamps gaze and generates idle saccades/eyelid-follow weights.
- `LipSyncDriver` accepts viseme weights or a simple audio-amplitude input and derives jaw-open angle.
- `FacialAnimator::update` writes expression IDs into `RuntimeMorphState` and applies transforms to mapped LeftEye, RightEye, and Jaw joints.
- `MorphTargetData` stores per-mesh position/normal/tangent deltas and category metadata.
- `LogicalExpression` maps an expression ID to one or more morph IDs.
- `RuntimeMorphEvaluator` accumulates morph deltas across meshes and applies category/capability gating and weight clamping.
- `AvatarRuntimeTests.cpp` contains a facial test for blink, gaze clamping, viseme, jaw/eye driving, and mood attenuation during speech.

These are useful foundations. They do not yet demonstrate full compliance with the source requirements: there is no verified canonical ARKit-52 channel registry/mapping contract, no frozen 110+ appearance parameter catalogue, no 32+ facial-joint definition, and no evidence here of an asset-backed end-to-end facial conformance suite across VRM, glTF, Bento, and native assets.

### 3.3 Important orthogonality risk to resolve

The current evaluator builds effective weights from allowed MorphTargets, then adds logical-expression bindings by morph ID. A logical expression can therefore potentially bind to a target categorized as Face/Body/Muscle if that target is present in the effective-weight map. The code shown does not itself enforce the required invariant that persistent appearance morphs and dynamic expression morphs are disjoint.

**Required rule:** expression bindings may target only MorphTargets in the Expression category (or a separately declared dynamic-expression domain). Static Face/Body/Muscle targets must not be modified by per-frame expression channels. Enforce this in asset validation/import validation, not merely by convention.

## 4. Proposed facial driver classification

This is a proposed functional classification, not a new mandatory bone list.

| Anatomical/functional area | Preferred representation | When a skeletal joint is justified | Fallback |
|---|---|---|---|
| Eye globe / gaze | Eye joint transform or procedural eye-direction control | Independent eyeball pivot exists and is correctly placed in the asset | Procedural direction mapped to available expression/morph controls; otherwise neutral gaze |
| Upper/lower eyelids | Dynamic expression Morphs, optionally procedural lid controls | Only where the asset has genuine independently deforming lid joints | Blink/eyelid Morph; if unavailable, omit eyelid deformation |
| Jaw | Jaw joint plus optional jaw-related Morphs | Jaw mesh/teeth articulation needs a hinge-like transform | Jaw-open Morph or viseme-only approximation |
| Tongue | One or more tongue joints plus tongue Morphs | Tongue geometry is articulated and weighted for segment motion | Tongue-out / tongue-shape Morphs; otherwise no tongue animation |
| Upper/lower lip | Dynamic Morphs | Only if an asset has independently rigged lip segments with proven deformation quality | Lip seal, funnel, pucker, stretch, and viseme Morphs |
| Cheeks | Static Face Morphs for shape; dynamic Expression Morphs for puff/raise/squint | Only if physical/procedural secondary motion is required and supported by the mesh | Expression Morphs |
| Eyebrows | Dynamic Expression Morphs | Optional brow joints only when asset deformation requires them | Brow raise/lower Morphs |
| Nose | Permanent appearance Morphs | Normally not a skeletal responsibility | Static nose-shape Morphs |
| Teeth / gums | Mesh/material selection and limited Morphs | Avoid skeletal joints unless an independently articulated jaw/teeth rig requires them | Static mesh and jaw transform |

### 4.1 Decision on the “32+ bones” requirement

Do not create 32 bones simply to satisfy a count. The source document names anatomical coverage but does not provide a complete, individually named 32+ bone table, stable IDs, parent topology, or per-bone deformation requirements.

Before any new facial BoneID is proposed, the architecture owner must decide whether P1150 means:
- 32+ actual deform joints in every canonical native rig;
- a capability ceiling / optional facial-joint vocabulary that assets may implement selectively; or
- a broader “facial controls” count that includes non-skeletal channels.

This document recommends option 2: define an optional, capability-declared facial joint vocabulary, while keeping Morph and expression controls independent. This is a proposal only; it does not silently amend P1150.

## 5. Proposed channel and data domains

### 5.1 Persistent appearance domain (Stage 2)

- IDs use a versioned parameter catalogue; names are stable machine identifiers, not display labels.
- Includes face width/length/jaw/cheekbone/chin, eye size/spacing/depth/tilt, nose length/width/bridge, mouth width/upper-lip/lower-lip, body proportions, muscle/detail parameters, and the remaining source-defined 110+ controls.
- Normalized authoring range: [0,1], default 0.5 unless a parameter definition says otherwise.
- Persist/network quantization follows the source requirement: uint16 range 0–65535.
- Outputs may affect static Morphs, canonical rest transforms, eye pivots, attachment offsets, and clothing adaptation, but must be evaluated only in the appearance pipeline and then treated as the new persistent baseline.

### 5.2 Dynamic expression domain (Stage 4)

- A versioned semantic channel registry covers ARKit 52 names and UVW abstract controls.
- ARKit names are source/input aliases, not runtime-specific code paths.
- VRM Expression names (happy, angry, sad, relaxed, surprised, phonemes, blink, look directions) map into the same logical channels.
- Bento facial joints and legacy face data are translated at import time into the same expression/joint/morph domains.
- Dynamic weights are per-frame, additive over the Stage-2 baseline, clamped by declared channel/target ranges, and never written back into persistent appearance parameters.
- A source asset may expose only a subset. Unsupported channels are explicitly reported and use deterministic fallback or no-op behavior.

### 5.3 Procedural domain

- Blink, gaze/saccade, eyelid follow, viseme generation, and mood/override are producers of logical controls.
- Procedural controllers do not write mesh vertices directly and do not bypass ExpressionMixer.
- External face tracking and procedural blink must have an explicit arbitration/suppression policy; two independent producers must not blindly sum to an over-closed eye.
- Lip-sync must define priority relative to mood/override and jaw articulation.

### 5.4 Unified ExpressionMixer output

One logical channel may fan out to:
- one or more Expression-category MorphTargets across multiple meshes;
- optional mapped facial-joint transforms;
- material/texture parameters where semantically justified;
- procedural eye-direction or eyelid controls.

The mixer must operate on declared bindings and capability metadata, not on source-format checks. Deformation bindings must not target persistent appearance MorphTargets.

## 6. Import and fallback contract

For every imported asset, record:
- source expression names and source format/version;
- canonical logical channel mapping and mapping confidence;
- MorphTarget category and target mesh index;
- facial joint mapping (BoneID to actual JointIndex) where present;
- unsupported/unmapped channels and diagnostics;
- whether the asset supports gaze, blink, jaw, tongue, visemes, ARKit 52, and each relevant appearance category.

Fallback must be deterministic:
- no eye joints: use supported gaze expression/Morph; otherwise neutral gaze;
- no eyelid Morphs/joints: no geometric blink, but retain logical blink state for UI/animation consumers;
- no jaw joint: use jaw-open Morph if available;
- no viseme Morphs: retain speech activity and use jaw-only approximation if available;
- no facial controls: avatar remains valid and loads normally; capability flags accurately report missing features.

Never fabricate joints, MorphTargets, or successful mappings merely to make a capability flag true.

## 7. Required validation and acceptance gates

1. **Registry integrity:** stable IDs, unique IDs, parent existence, topological ordering, optionality, and no accidental promotion of facial joints to Core.
2. **Morph domain separation:** validator rejects an Expression binding to Body/Face/Muscle persistent MorphTargets; Stage-2 values remain unchanged after any Stage-4 update.
3. **ARKit 52 conformance:** all 52 canonical names are represented in the mapping catalogue; unsupported target channels are diagnosed, not silently dropped.
4. **VRM mapping:** VRM expressions and preset/custom expressions map into the same logical channel domain.
5. **Bento mapping:** legacy face bones/controls are converted at import boundary; no Bento-specific runtime evaluator.
6. **Multi-mesh behavior:** face, teeth, tongue, and eye meshes can receive coordinated expression outputs with per-target range clamping.
7. **Capability degradation:** assets missing eyes, jaw, tongue, eyelids, or visemes remain loadable; reported capabilities match actual bindings.
8. **Determinism:** identical input state and delta-time sequence produce identical output; no dependence on wall-clock time.
9. **Conflict arbitration:** external face tracking, procedural blink, lip-sync, and mood/override have explicit precedence and bounded output.
10. **Asset evidence:** run the same headless test harness against at least one native male, one native female, one VRM 1.0, one generic glTF, and one Bento-derived facial asset. Mock-only tests are not sufficient for production acceptance.
11. **Visual acceptance:** validate neutral, blink, gaze extremes, jaw open, visemes, smile/frown, brow raise, cheek puff, tongue out, and combined speech+emotion; inspect eye pivots, teeth gaps, lip penetration, and mesh seams.
12. **Performance:** measure CPU evaluation and per-frame morph upload cost at representative mesh/vertex counts; avoid assuming that 52 channels are cheap without measurement.

## 8. Implementation sequencing proposal

- **F0 — Contract freeze:** approve semantic domains, naming/versioning, ARKit 52 catalogue, 110+ persistent parameter catalogue, optional facial joint policy, and conflict arbitration.
- **F1 — Asset validation:** add category-safe expression binding validation and explicit mapping diagnostics.
- **F2 — ExpressionMixer:** centralize channel arbitration and fan-out; adapt existing FacialAnimator as a producer, not a second mixer.
- **F3 — Import adapters:** map VRM/glTF/Bento/native inputs to the same asset representation.
- **F4 — Asset conformance:** validate real male/female and imported head assets.
- **F5 — Renderer integration:** verify Stage-2 baseline plus Stage-4 dynamic deltas remain orthogonal in the actual GPU path.

No new facial BoneID should be assigned before F0 is approved and the required joint table is supplied.

## 9. Open architecture decisions

1. Does “32+ facial bones” mean required native deform joints, optional canonical vocabulary, or a combined facial-control inventory?
2. Is the ARKit 52 list the only normative dynamic morph catalogue, or does UVW define a superset with explicit versioning?
3. How are the source-defined 110+ persistent appearance parameters named, versioned, and mapped to native MakeHuman sliders?
4. Which expression channels may drive joints, and what is the precedence when a channel has both joint and Morph bindings?
5. What is the arbitration order between face tracking, procedural blink, lip-sync, mood, and user override?

**Approval rule:** This proposal must be reviewed against the source development document. Until approved, it is not a normative replacement for P1150 or the existing Canonical Rig specification.


## 10. ARKit 52 source-name inventory (research appendix)

This inventory transcribes Apple's documented `ARFaceAnchor.BlendShapeLocation` identifiers. It is a source-name catalogue, not an allocation of UVW numeric IDs and not a requirement that every AvatarAsset contain 52 MorphTargets.

Apple documents each coefficient as a floating-point value from `0.0` (neutral) to `1.0` (maximum movement). Left/right directions are relative to the tracked person's face, not the mirrored camera preview. Import adapters must preserve that anatomical convention.

### 10.1 Left eye (7)

- `eyeBlinkLeft`
- `eyeLookDownLeft`
- `eyeLookInLeft`
- `eyeLookOutLeft`
- `eyeLookUpLeft`
- `eyeSquintLeft`
- `eyeWideLeft`

### 10.2 Right eye (7)

- `eyeBlinkRight`
- `eyeLookDownRight`
- `eyeLookInRight`
- `eyeLookOutRight`
- `eyeLookUpRight`
- `eyeSquintRight`
- `eyeWideRight`

### 10.3 Jaw and mouth (27)

- `jawForward`
- `jawLeft`
- `jawRight`
- `jawOpen`
- `mouthClose`
- `mouthFunnel`
- `mouthPucker`
- `mouthLeft`
- `mouthRight`
- `mouthSmileLeft`
- `mouthSmileRight`
- `mouthFrownLeft`
- `mouthFrownRight`
- `mouthDimpleLeft`
- `mouthDimpleRight`
- `mouthStretchLeft`
- `mouthStretchRight`
- `mouthRollLower`
- `mouthRollUpper`
- `mouthShrugLower`
- `mouthShrugUpper`
- `mouthPressLeft`
- `mouthPressRight`
- `mouthLowerDownLeft`
- `mouthLowerDownRight`
- `mouthUpperUpLeft`
- `mouthUpperUpRight`

### 10.4 Eyebrows (5)

- `browDownLeft`
- `browDownRight`
- `browInnerUp`
- `browOuterUpLeft`
- `browOuterUpRight`

### 10.5 Cheeks (3)

- `cheekPuff`
- `cheekSquintLeft`
- `cheekSquintRight`

### 10.6 Nose (2)

- `noseSneerLeft`
- `noseSneerRight`

### 10.7 Tongue (1)

- `tongueOut`

**Count check:** 7 + 7 + 27 + 5 + 3 + 2 + 1 = 52 unique source identifiers.

### 10.8 UVW mapping rules proposed

1. Preserve the Apple source identifier exactly in import diagnostics and provenance.
2. Map source identifiers to versioned UVW logical expression channels; do not make Apple enum names runtime implementation dependencies.
3. Generate the corresponding asset MorphTarget names using the project contract, e.g. `expr_eyeBlinkLeft` and `expr_jawOpen`, only when the target asset actually contains those deformations.
4. A channel may fan out to MorphTargets, facial-joint transforms, eye-direction controls, or material parameters through the unified ExpressionMixer. The source coefficient itself does not imply a one-to-one MorphTarget.
5. Missing target support is a capability/diagnostic result, not a fabricated target or a reason to reject an otherwise valid avatar.
6. The 52 input channels are distinct from the 110+ persistent `morph_*` appearance parameters and from the proposed 32+ facial skeletal joints.

**Primary source:** [Apple Developer Documentation — ARFaceAnchor.BlendShapeLocation](https://developer.apple.com/documentation/arkit/arfaceanchor/blendshapelocation). Apple's `blendShapes` property documentation describes the coefficient range and its use for expression animation: [ARFaceAnchor.blendShapes](https://developer.apple.com/documentation/arkit/arfaceanchor/blendshapes).

This appendix records external source names for review. It does not approve the UVW channel IDs, versioning policy, mapping weights, or target deformations; those remain F0 architecture decisions.
