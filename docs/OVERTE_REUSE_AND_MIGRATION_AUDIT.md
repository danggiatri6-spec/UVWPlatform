# Overte Reuse and Migration Audit

> Status: initial source-backed audit; not an integration approval.
> Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`.
> UVW repository baseline for this audit branch: `main`.
> License note: the audited Overte source files carry Apache-2.0/SPDX headers where inspected. Verify each file's current license/header and third-party notices before copying code.

## 1. Purpose and decision rules

UVW should treat Overte as an implementation base to inherit wherever practical, not merely as a design reference. New UVW interfaces should normally be introduced **after** a candidate implementation has been inspected and its real dependencies have been measured.

Each candidate is classified as:

- **Reuse host**: keep the existing Overte application/library as the executable implementation; add UVW capabilities around it.
- **Reuse algorithm / refactor boundary**: retain proven algorithms and data flow, but isolate Qt, legacy services, serialization, or renderer dependencies.
- **Replace outer service**: retain useful protocol/worker concepts but replace deployment, identity, persistence, authorization, or control-plane assumptions.
- **Defer**: do not port until a concrete product requirement justifies it.

“Reuse” does not mean copy an entire CMake target. A target is only independently reusable after its transitive build dependencies and runtime ownership have been demonstrated.

## 2. Source baseline and document alignment

The uploaded UVW technical development document contains several relevant decisions:

- Its initial reuse policy defines Keep / Refactor / Replace / Defer (chapter 2).
- Its module matrix proposes retaining Octree/EntityTree, Avatar animation/IK, Audio Mixer, Avatar Mixer, Bullet, and selected networking capabilities while replacing the old control plane and asset service.
- Chapter 18 requires one internal Avatar representation and confines VRM/glTF/SL formats to import/export boundaries.
- Chapter 18.2 explicitly calls for retaining validated absolute-joint transform, eye-space, GPU skinning, and Cauterized-model logic while removing the old Model/SkeletonModel inheritance architecture.
- Chapter 17 describes AvatarMixer's high-rate broadcast, worker-pool, prioritization, and traits flow.

**Revision discrepancy requiring resolution:** the uploaded document's chapters 17 and 18 cite Overte commit `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`, while this audit and the existing UVW Overte host patch work use `c06508dfa2adb1db9e52350247e1a1177df3d0fe` for source inspection and `3b8f0feff1ef95a14d8d18030dee7601826138ba` for the pinned host patch. These are distinct baselines. Do not combine findings as if they came from one revision. Before production migration, select one canonical upstream revision and run a diff-focused re-audit for every copied file.

The module-decision column in the uploaded document's first module matrix is blank in the extracted table; this audit therefore does not pretend that those blank cells contain approved Keep/Refactor decisions.

## 3. Initial source-backed reuse matrix

| Area | Inspected source evidence | Initial decision | What UVW should do |
|---|---|---|---|
| Desktop Viewer / Interface | `assignment-client/CMakeLists.txt` and existing host integration approach | **Reuse host** | Keep Overte desktop Viewer as the first working client/render host. Do not build a second desktop viewer before a demonstrated blocker. |
| Octree | `libraries/octree/CMakeLists.txt`, `src/Octree.h`, `src/Octree.cpp` | **Reuse algorithm / refactor boundary** | Retain tree traversal, spatial subdivision, query and culling algorithms. Separate persistence, network packet encoding, Qt containers/objects and world-coordinate conversion. |
| EntityTree | `libraries/entities/CMakeLists.txt`, `src/EntityTree.h` | **Reuse host first; refactor incrementally** | Preserve entity-tree behavior and compatibility with Overte content. Isolate entity identity, persistence, authorization and simulation ownership before any replacement. |
| Animation / IK | `libraries/animation/CMakeLists.txt`, `src/Rig.h` | **Reuse algorithm / refactor boundary** | Extract and test AnimPose/AnimNode/IK math where dependencies permit. Do not transplant `Rig` wholesale: its public surface includes QObject, Qt locks/containers, ScriptValue and HFM-related types. |
| Avatar renderer | `libraries/avatars-renderer/CMakeLists.txt`, `SkeletonModel.cpp` | **Reuse renderer host; extract selected logic** | Retain tested DQS/skinning and avatar presentation behavior inside the existing host initially. Keep Avatar evaluation separate from the long-term UVW internal data model. |
| glTF import | `libraries/model-serializers/src/GLTFSerializer.h/.cpp` | **Reference / partial algorithm reuse** | Do not treat it as a UAS importer: it derives from QObject and HFMSerializer, uses QtNetwork and returns HFMModel. Reuse only audited parsing/conversion logic behind UVW's importer boundary. |
| Model baking | `libraries/baking/CMakeLists.txt`, `src/ModelBaker.cpp` | **Reuse tools selectively** | Evaluate the baking pipeline and compression tools as offline asset tooling. Its current dependency set includes networking, graphics, scripting, HFM and Qt JSON; it is not a clean runtime asset library. |
| Model cache / resources | `libraries/model-networking/CMakeLists.txt`, `ModelCache` | **Reuse host initially; replace asset service boundary** | Keep cache/loading behavior while integrating; later move immutable content-addressed assets to UAS/CAS/CDN with explicit lifecycle and cache contracts. |
| Audio DSP / streams | `libraries/audio/CMakeLists.txt`, `PositionalAudioStream.h` | **Reuse algorithm / refactor boundary** | Prioritize positional stream, ring-buffer, attenuation and spatial DSP code. Audit codecs and HRTF implementation/licensing separately before porting. |
| Audio Mixer service | `assignment-client/src/audio/AudioMixer.cpp` | **Reuse algorithm / replace service shell** | Retain mix behavior and worker concepts; replace NodeList/Assignment/Qt/plugin ownership only after a service contract and real-time load tests exist. |
| Avatar Mixer service | `assignment-client/src/avatars/AvatarMixer.cpp`, `AvatarMixerWorkerPool.cpp` | **Reuse algorithm / replace service shell** | Preserve high-rate avatar routing, worker-pool processing, prioritization and trait-flow ideas. Replace legacy node/session/control-plane coupling and validate scaling with real traffic. |
| Physics / Bullet | `libraries/physics/CMakeLists.txt`, `PhysicsEngine.h` | **Reuse engine / adapt ownership** | Keep Bullet initially. Introduce a narrow physics adapter and test headless simulation before considering another physics engine. |
| Networking / UDT | `libraries/networking/CMakeLists.txt`, `src/udt/*` | **Selective reuse / security review** | Reuse packet scheduling/reliability concepts only after protocol, cryptography, NAT traversal and abuse-resistance review. Do not assume the legacy transport is secure by default. |
| Control plane / assignments | `assignment-client/CMakeLists.txt` and assignment service model | **Replace outer service** | Preserve worker-role concepts where useful; implement UVW identity, global/regional control plane, placement, authorization and orchestration separately. |
| V8 Entity Scripts | Entity/script-engine dependencies in `entities`, `assignment-client`, and renderer targets | **Replace** | Do not expose legacy unrestricted script execution as the UGC sandbox. Define a capability-limited sandbox separately. |
| Renderer internals | `libraries/render-utils/CMakeLists.txt` | **Reuse host first; upgrade selectively** | Keep current renderer operational while auditing materials, shadows, reflection, skinning, texture streaming and GPU resource lifetime. Do not commit to a wholesale Vulkan rewrite without side-by-side visual/performance evidence. |

## 4. Verified dependency observations

These observations come from the pinned source files inspected in this audit:

1. `libraries/octree/CMakeLists.txt` links `shared` and `networking`. `Octree.h` includes QObject, QHash and Qt JSON types; `Octree.cpp` includes Qt file, JSON and network APIs. The data structure is valuable, but the current implementation is not a Qt-free spatial-index library.
2. `libraries/entities/CMakeLists.txt` links audio, shared, shaders, networking, octree, avatars, graphics, model-networking and script-engine. The existing EntityTree is therefore not a standalone storage component.
3. `libraries/animation/CMakeLists.txt` links shared, graphics, model-serializers and script-engine. `Rig.h` exposes QObject, QMutex, QReadWriteLock, ScriptValue, Qt containers and HFM joint-shape types.
4. `libraries/avatars-renderer/CMakeLists.txt` links graphics, animation, model/material networking, render, entities-renderer, physics, recording and script-engine-related headers. It is an avatar rendering integration target, not a pure Avatar Runtime.
5. `GLTFSerializer` derives from QObject and HFMSerializer; its read method returns HFMModel. The implementation includes Qt Network and Qt JSON APIs. This confirms that “Overte supports glTF” does not mean its importer already emits UVW's canonical AvatarAsset.
6. `libraries/audio/CMakeLists.txt` links networking, shared, plugins and script-engine. The service implementation in `assignment-client/src/audio/AudioMixer.cpp` also depends on NodeList, packet headers, plugin management, Qt JSON and Assignment infrastructure.
7. `AvatarMixer.cpp` registers legacy packet listeners through NodeList, initializes ModelCache/ResourceManager and uses a 45 Hz broadcast target. `AvatarMixerWorkerPool.cpp` uses a queue and worker threads, but this implementation is integrated with its legacy threading/locking model.
8. `libraries/physics/CMakeLists.txt` links entities and a wide set of engine modules and invokes Bullet integration. `PhysicsEngine.h` directly exposes Bullet types and QUuid.
9. `libraries/render-utils/CMakeLists.txt` builds with Qt Gui/Network/Qml/Quick and links a broad rendering/model/animation stack. This argues for retaining the existing Viewer/render host first rather than attempting an isolated renderer extraction as the first migration task.


## 4A. “Use in host” versus “extract into UVW”

These are different migration operations and must not be conflated:

| Component | Use inside the existing Overte host | Extract as an independent UVW library/service |
|---|---|---|
| Desktop Viewer + renderer | **Yes, preferred first step** | Not required initially; a replacement client is a separate product decision. |
| EntityTree + Octree | **Yes, preserve existing runtime behavior** | Not yet; Qt, packet, persistence and world-coordinate boundaries must be separated and tested. |
| Model loading/cache | **Yes, preserve compatibility** | Not yet; resource/network/cache ownership and HFM conversion need an explicit boundary. |
| Audio Mixer | **Yes, retain as an existing assignment** | Not yet; DSP, codec, plugin, device and network responsibilities need separation. |
| Avatar Mixer | **Yes, retain as an existing assignment** | Not yet; identity/session, packet transport, worker scheduling and regional placement need separation. |
| Animation/IK | **Yes, within current avatar stack** | Selected math only, after dependency isolation and golden tests. |
| Bullet Physics | **Yes, retain current integration** | Prefer reusing the upstream Bullet dependency and adapter boundary rather than copying Overte's PhysicsEngine wholesale. |
| GLTF/HFM import | **Yes, as current compatibility path** | No direct UAS adoption; create/validate a new importer adapter that emits canonical UVW data. |

**Current conclusion:** the strongest “direct reuse” is retaining Overte as the running host and using its existing integrated libraries and assignment services. This audit has not yet proven any large Overte CMake target can be copied into a standalone UVW process without its legacy dependency closure.

## 4B. Build dependency closure observed at the target level

The following is a target-level dependency sketch, not a complete compiler-generated transitive graph:

| Overte target | Declared dependencies observed | Consequence for extraction |
|---|---|---|
| `octree` | `shared`, `networking` | Small declared CMake edge list, but source-level Qt JSON/file/network and QObject use prevents calling it a pure spatial library. |
| `entities` | `audio`, `shared`, `shaders`, `networking`, `octree`, `avatars`, `graphics`, `model-networking`, `script-engine`; HFM/model serializers/GPU/image/KTX/material/procedural headers | EntityTree extraction has a broad runtime and data-format closure. Keep it in-host first. |
| `animation` | `shared`, `graphics`, `model-serializers`, `script-engine`; networking/GPU/HFM/image headers | Do not copy the whole target for pose math. Identify the smallest algorithm subset and its true include/link closure. |
| `avatars-renderer` | shared/shaders/GPU/graphics/animation/material+model networking/render/render-utils/image/entities-renderer/physics/recording; additional avatar/network/HFM/serializer/audio/entity/octree/task/workload/script headers; Bullet | This is a renderer integration layer, not the portable Avatar Core. |
| `audio` | `networking`, `shared`, `plugins`, `script-engine` | Separate reusable DSP/stream code from plugin, device and service dependencies. |
| `model-serializers` | `shared`, `graphics`, `networking`, `image`, `hfm`, `procedural`, `material-networking`, `ktx`, `shaders`; Draco and cgltf | The serializer target is not a lightweight canonical asset importer. |
| `model-networking` | `shared`, `shaders`, `networking`, `graphics`, `model-serializers`, `procedural`, `model-baker`; HFM/task/GPU/image/KTX/material headers | Model cache and network loading are deeply tied to the legacy resource pipeline. |
| `render-utils` | Qt Gui/Network/Qml/Quick; shared/task/KTX/GPU/shaders/graphics/graphics-scripting/material+model networking/render/animation/model-serializers/image/procedural/audio/networking/octree/script-engine/HFM | Retain with Viewer first; do not use as the starting point for a new standalone renderer library. |
| `physics` | shared/workload/entities; audio/networking/GPU/avatar/octree/material/model networking/procedural/image/KTX/HFM/model serializers/graphics/script/entities headers; Bullet | Retain Bullet integration; extract a stable adapter, not this entire target. |
| `assignment-client` | Qt Core/Gui/Network/Quick/WebSockets; audio/avatar/octree/GPU/graphics/shaders/model serializers/HFM/entities/networking/animation/recording/shared/script-engine/webserver/controllers/physics/plugins/MIDI/image/material+model networking/KTX | AudioMixer and AvatarMixer are deployed within this broad assignment executable and inherit its service dependencies. |

## 4C. Initial extraction candidates ranked by practical value

1. **High value, lower risk:** selected animation math (AnimPose/AnimNode primitives) and spatial query algorithms, provided each is isolated with tests and without changing existing host behavior.
2. **High value, medium risk:** audio DSP/positional stream primitives and avatar replication prioritization/LOD logic. Keep the existing service as a behavior oracle while extracting.
3. **High value, high integration risk:** EntityTree/Octree. Preserve the in-host implementation while separating global coordinate conversion, persistence and authorization around it.
4. **High value, high validation cost:** model import and renderer skinning/material pipeline. Preserve Overte loading compatibility, but validate canonical UAS import and visual quality against actual VRM/glTF/SL assets before replacing any path.
5. **Do not wholesale-copy:** `Rig`, `SkeletonModel`, `GLTFSerializer`, `ModelBaker`, `AudioMixer`, `AvatarMixer`, or `EntityTree` as if each were a self-contained portable library. The inspected interfaces and CMake dependencies show substantial framework coupling.

## 5. Migration order

### Track A — Keep Overte running as the host
- Build and run the pinned Overte desktop client and relevant server assignments.
- Keep existing scene/entity/avatar/audio behavior working while UVW services are introduced around it.
- Avoid parallel replacement of Viewer, renderer, model cache and entity tree.

### Track B — Extract only proven reusable cores
- Animation: isolate math and pose evaluation with golden tests.
- Spatial: isolate spatial query/index algorithms from packet and persistence concerns.
- Audio: isolate DSP/stream processing from device, plugin and assignment lifecycle.
- Avatar replication: specify transport-neutral state messages while preserving the observed prioritization/worker flow.

### Track C — Replace platform-specific outer services
- Identity, global/regional control plane, authorization, durable storage and asset governance.
- Secure UGC runtime and deployment/orchestration.
- Global coordinates and regional partitioning, without forcing those semantics into Overte's existing local coordinate structures.

### Track D — Visual-quality upgrade
- Establish a fixed reference scene and representative avatar/skin assets.
- Compare the current Overte renderer against the desired Second Life PBR/HDR visual target using the same assets, camera, lighting and output settings.
- Measure frame time, GPU memory, texture residency and load time alongside image quality.
- Preserve the project's ordinary 2048x2048 texture ceiling unless a measured exception is approved. Prefer material/normal/roughness detail, LOD and streaming improvements over indiscriminate larger textures.

## 6. Required proof before a component is marked “directly reusable”

For each component, record:

- exact upstream commit and file list;
- license and third-party notice review;
- CMake target and full transitive dependency closure;
- whether it compiles in the pinned Overte host;
- whether it compiles in the intended UVW target;
- Qt/QObject/V8/OpenGL/Viewer symbol scan where relevant;
- headless functional tests and golden behavior comparisons;
- threading, ownership, lifetime and failure semantics;
- performance under representative workload;
- migration/rollback strategy.

A module remains **candidate reuse** until these checks pass. A static code review alone is not proof of independent buildability or production readiness.

## 7. Immediate next audit tasks

1. Freeze one canonical Overte revision and reconcile the document's `306d7a9` references with the existing `c06508d` audit and `3b8f0fe` host patch baseline.
2. Produce full dependency graphs for Octree/EntityTree, animation/IK, audio, avatar replication, model import/cache and renderer.
3. Run a clean pinned Overte build and record the exact build preset, dependencies and outputs.
4. Create small extraction PoCs only for the most promising pure algorithms; do not create empty module interfaces in advance.
5. Build a visual benchmark scene and compare Overte with current Second Life PBR/HDR reference material under controlled conditions.

## 8. Explicit non-claims

This document is an initial source-backed static audit. It does **not** claim that:
- any listed component has already been copied into UVW;
- the listed libraries independently build without Qt or other Overte dependencies;
- a production Avatar/Audio/Spatial service is integrated;
- the current renderer matches Second Life's latest visual quality;
- the pinned host patches have passed a real Qt-backed host build or live EntityTree test.

The existing UVW PR #42 remains separate from this audit and is not merged by this work.

## 9. File-level animation / IK extraction audit

Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`.
The UVW transform/FK source comments cite `306d7a9f1aeb2877fec531227adaaa9d0f828dd2`. For the files checked in both revisions, Git blob SHAs match exactly: `AnimPose.cpp` (`8649db8233035b0a10cc365ee64a9779705e89eb`), `AnimSkeleton.cpp` (`bd338aae4a7cb60a084a46ef0815724273764435`), `AnimTwoBoneIK.cpp` (`005e69d70a745be6df491f2e59bd88193813ce55`), and `AnimPoleVectorConstraint.cpp` (`c0600ee2539c7cb96efa79fd4b6725fca62580f2`). This narrows the discrepancy for these files only; it does not resolve the repository-wide baseline discrepancy.

### 9.1 Existing UVW implementation: do not duplicate

The current `source/avatar_core/CMakeLists.txt` builds a standalone C++20 `uvw_avatar_core` with GLM as its only declared public library dependency. Its compiled sources include `Transform.cpp`, `SkeletonDefinition.cpp`, `BindPose.cpp`, `PoseBuffer.cpp`, `SkeletonValidator.cpp`, `CanonicalBoneRegistry.cpp`, and `CanonicalReferencePose.cpp`.

| UVW file | Existing responsibility | Overte relationship | Audit result |
|---|---|---|---|
| `source/avatar_core/src/Transform.cpp` | TRS matrix conversion, composition, inverse, mirror-X, blend, finite/scale/rotation validation | Header comment attributes selected inverse/mirror/blend operations to Overte `AnimPose.cpp` | Already adapted; do not add a second AnimPose class. |
| `source/avatar_core/src/PoseBuffer.cpp` | Local transforms, parent-before-child FK, absolute-pose query, skin matrices | Header comment attributes absolute-pose evaluation to Overte `AnimSkeleton::getAbsolutePose` | Already adapted to UVW types; do not duplicate FK. |
| `source/avatar_core/src/SkeletonDefinition.cpp` | Ordered joint topology and name-to-index lookup | Replaces the relevant topology/index role of AnimSkeleton | Existing UVW-owned representation. |
| `source/avatar_core/src/BindPose.cpp` | Reference local transforms, model bind matrices, inverse bind matrices | Replaces HFM/cluster-bound portions of AnimSkeleton | Existing UVW-owned bind-pose layer. |
| `source/avatar_core/tests/AvatarCoreTests.cpp` | TRS, bind/inverse-bind consistency, FK, skin-matrix identity and skeleton validation | Existing golden-test foundation | Extend this test target for extracted IK math. |

The inspected `avatar_core` CMake target has no Qt, QObject, HFM, ScriptEngine, renderer, or Overte target dependency. The inspected source list contains no IK solver or animation graph implementation. Therefore UVW already owns the minimal transform/skeleton/FK foundation, but does not yet have a demonstrated IK extraction.

### 9.2 Overte source file matrix

| Overte file | Responsibility observed | Coupling / extraction assessment | Recommendation |
|---|---|---|---|
| `libraries/animation/src/AnimPose.h/.cpp` | TRS pose, point/vector transform, composition, inverse, mirror, blend | Header exposes `QtGlobal` and `QDebug`; implementation includes `GLMHelpers.h` and `AnimUtil.h`. The UVW Transform already contains the selected math without those dependencies. | **Already extracted in part; no wholesale copy.** Only add missing behavior if a test demonstrates a semantic gap. |
| `AnimSkeleton.h/.cpp` | Joint topology, name lookup, relative/absolute pose conversion, mirroring, FBX pre/post rotations and cluster bind-matrix handling | Constructor/API consumes `HFMModel`, `HFMJoint`, `QMap`, `QHash`, `QString`, and HFM cluster types. | **Do not copy.** Keep UVW SkeletonDefinition/BindPose/PoseBuffer as canonical internal types. Revisit only isolated algorithms with golden tests. |
| `AnimNode.h/.cpp` | Shared animation graph node, child hierarchy, skeleton propagation, frame/active propagation, triggers | Public API uses `QString`, `AnimVariantMap`, `AnimContext`; implementation includes Qt. | **Do not copy as-is.** UVW needs its own graph/runtime only when an actual animation-graph milestone is authorized. |
| `AnimChain.h` | Bounded ancestor chain, cached absolute poses, dirty propagation and relative-pose blending | Template math is relatively small, but it is coupled to `AnimSkeleton`, `AnimPose`, and `DebugDraw.h`. | **Best near-term algorithm candidate.** Re-express on UVW SkeletonDefinition/Transform/PoseBuffer; remove debug drawing; test chain ordering, invalid indices, dirty propagation and blend. |
| `AnimTwoBoneIK.h/.cpp` | Two-segment end-effector IK, target rotation/position, hinge axis, enable/alpha and transition interpolation | Node implementation depends on AnimNode, AnimChain, AnimVariantMap, AnimContext, QString, DebugDraw and AnimUtil. Its math is separable from the graph/configuration shell. | **First IK candidate.** Extract a pure solver function operating on joint indices, local transforms, target, hinge axis and solver options; keep animation-variable lookup and interpolation out of the solver. |
| `AnimPoleVectorConstraint.h/.cpp` | Selects limb bend plane by projecting reference and pole vectors around the base-tip axis | Core vector projection/angle math is separable; node shell depends on AnimNode/AnimChain/AnimContext/AnimVariantMap and debug utilities. | **Second IK candidate.** Extract after two-bone solver, with explicit degeneracy and zero-length guards. |
| `AnimSplineIK.h/.cpp` | Spine/chain spline fitting and pose distribution | Depends on AnimNode, AnimChain, IKTarget, CubicHermiteSpline, AnimContext and debug drawing. More extensive than two-bone IK. | **Defer until core limb IK is validated.** Consider spline math independently later. |
| `AnimInverseKinematics.h/.cpp` | Multi-target IK, joint chains, rotation/translation accumulation, constraints, secondary targets, convergence and blending | Large orchestration layer; uses AnimNode, IKTarget, accumulators, skeleton names, context transforms, logging and debug drawing. | **Do not port wholesale.** Decompose requirements after simple IK is working and real avatar targets are defined. |
| `RotationAccumulator.h`, `TranslationAccumulator.h` | Weighted rotation/translation accumulation | Small GLM-only public headers; implementation and numerical semantics still need review. | **Low-cost candidate**, but port only alongside a specific multi-target IK requirement and tests. |
| `AnimContext.h`, `AnimVariant.h` | Per-frame transforms, animation variables and typed values | Qt strings/lists, ScriptValue and script-engine semantics enter the runtime boundary. | **Do not import into avatar_core.** Define a transport-/engine-neutral frame input later if needed. |

### 9.3 What the actual two-bone and pole-vector nodes do

The inspected two-bone node is not just a closed-form solver. It:
- evaluates one child node to obtain under-poses;
- resolves base/mid/tip joint names when a skeleton is attached;
- obtains absolute chain poses through `AnimChain`;
- resolves target rotation/position from animation variables or prior node triggers and converts them between rig and geometry spaces;
- supports enable/disable transitions and alpha blending;
- retains snapshots and interpolation state;
- can draw debug targets.

The pole-vector node similarly evaluates a child pose graph, resolves joint indices, transforms pole/reference vectors into geometry space, projects them onto the plane perpendicular to the base-tip axis, computes a signed angle, then updates the base rotation. Its vector math is portable, but the surrounding node lifecycle is not.

Consequently, the UVW extraction boundary should be a deterministic solver API, not an Overte-compatible `AnimNode` class. Solver inputs and outputs should use UVW `JointIndex`, `Transform`, and `PoseBuffer` conventions; no `QString`, `AnimVariantMap`, `AnimContext`, `HFMModel`, or renderer debug types should cross that boundary.

### 9.4 Recommended extraction order and acceptance tests

1. **Do not reimplement Transform/FK.** Add tests only where comparison with Overte reveals a missing or intentionally different semantic.
2. **Extract a minimal chain view** over UVW SkeletonDefinition/PoseBuffer. Verify parent traversal, base-to-tip ordering, cached absolute transforms and invalid chain handling.
3. **Extract pure two-bone IK** as a separate, testable algorithm. Test reachable and unreachable targets, straight and folded limbs, zero-length segments, hinge orientation, mirrored left/right limbs, and deterministic output.
4. **Extract pole-vector plane selection**. Test parallel/near-parallel vectors, zero vectors, sign stability and mirrored limbs.
5. **Add temporal blending at the AvatarInstance/animation-runtime layer**, not inside the mathematical solver. Keep immutable AvatarAsset data untouched.
6. **Only then evaluate spline IK and multi-target IK**, driven by actual product requirements and real avatar rigs.

Minimum golden tests for the first IK extraction:
- preserve the original under-pose when IK weight is zero or target is invalid;
- end-effector positional error within a declared tolerance for reachable targets;
- no NaN/Inf for unreachable, degenerate or zero-length chains;
- stable bend direction under pole-vector changes;
- left/right mirrored cases produce mirrored solutions;
- repeated identical input produces identical output;
- solver does not mutate SkeletonDefinition, BindPose or shared AvatarAsset data;
- compile/link without Qt, HFM, ScriptEngine, DebugDraw, Viewer or renderer targets.

### 9.5 Decision

**Proceed with a small, isolated UVW IK proof-of-concept only after confirming the current Avatar Core milestone permits it.** The highest-value first slice is `AnimChain`-style chain evaluation plus pure two-bone IK, not the complete Overte animation graph. No production animation runtime, retargeting system, spline solver or full-body IK is claimed by this audit.

This is a static file/dependency review. No Overte source was copied in this audit update, no UVW runtime code or CMake target was changed, and no build/test result is claimed.


## 10. Animation graph and bundled motion-asset audit

Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`.

### 10.1 Which graph is actually used

The inspected `interface/src/avatar/MyAvatar.cpp` selects `avatar/avatar-animation.json` as the normal graph and selects `avatar/avatar-animation-optimized-ik.json` when `Q_OS_ANDROID` or `HIFI_USE_OPTIMIZED_IK` is defined. `Rig.cpp` separately loads `network-animation.json` for network/user animation handling. `old-avatar-animation.json` is present in the same resource directory, but should not be mistaken for the normal default graph.

Static JSON traversal produced these counts:

| Resource | State machine | Clip | Blend / overlay / directional / move | IK / constraints | Random switch | Total nodes | Unique bundled FBX references |
|---|---:|---:|---:|---:|---:|---:|---:|
| `avatar-animation.json` | 7 | 201 | 40 | 5 | 27 | 272 | 125 |
| `avatar-animation-optimized-ik.json` | 6 | 197 | 36 | 9 | 27 | 270 | 121 |
| `network-animation.json` | 2 | 6 | 0 | 0 | 0 | 8 | 2 |
| `old-avatar-animation.json` | 5 | 92 | 15 | 5 | 6 | 130 | 72 |

The combined `interface/resources/avatar/animations/` directory contains 127 FBX files (68,994,336 bytes in the inspected Git tree). Every unique local FBX reference found in the two main graphs exists in that directory. The old graph has one unresolved reference, `emote_disagree_defeated.fbx`, which is not present in that directory; this is a legacy-graph/resource consistency issue, not evidence that the main graph is broken.

The normal graph is substantially more than a locomotion state machine. It includes idle variation, forward/backward/lateral locomotion, walk/jog/run blends, turns, jump/takeoff/apex/landing, seated actions, emotes, hand poses, random-switch states and IK overlays. These graph counts describe JSON nodes and references, not unique animation quality or runtime performance.

### 10.2 Loader and runtime dependency boundary

The graph loader is `libraries/animation/src/AnimNodeLoader.cpp`. It parses `QJsonDocument/QJsonObject/QJsonArray`, resolves clip URLs relative to the graph URL, and constructs nodes including Clip, BlendLinear, BlendLinearMove, Overlay, StateMachine, RandomSwitchStateMachine, Manipulator, InverseKinematics, DefaultPose, TwoBoneIK, SplineIK, PoleVectorConstraint and BlendDirectional. The loader class is a `QObject`; asynchronous resource loading and URL handling remain part of the Qt/resource framework.

The graph is therefore a real reusable behavior/configuration asset, but its current loader and runtime are not a portable JSON-to-UVW graph implementation. Keep it running in the Overte host for now. Do not copy the JSON and claim it is executable in UVW until node semantics, animation variables, coordinate spaces, graph timing, transition/easing rules, resource loading and network animation inputs have been mapped.

### 10.3 Existing UVW animation implementation: partial capability already exists

The current UVW branch contains:
- `source/avatar_runtime/include/uvw/runtime/avatar/AnimationClip.hpp` and `src/AnimationClip.cpp`: in-memory keyframe tracks for translation, rotation and scale, keyed by stable canonical `BoneID`; vector interpolation and quaternion SLERP are implemented.
- `source/avatar_runtime/include/uvw/runtime/avatar/AnimationPlayer.hpp` and `src/AnimationPlayer.cpp`: single-clip play/pause/stop, looping, playback speed, time wrapping and pose evaluation on an `AvatarInstance`.
- `source/avatar_runtime/tests/AvatarRuntimeTests.cpp`: test case 16 constructs a clip in memory and verifies 45-degree interpolation, playback on both NativeMakeHuman and ImportedExternal rigs, loop wrapping, and rejection by a static OBJ avatar.
- `source/avatar_runtime/CMakeLists.txt`: the runtime target is C++20 and links `uvw::avatar_asset`; the inspected target does not declare Qt, Overte animation, Viewer or renderer dependencies.
- `source/avatar_asset/include/uvw/asset/AvatarAsset.hpp`: explicitly describes AvatarAsset as static and contains no animation-clip collection or mutable animation state.
- `source/avatar_import/src/GlbVrmImporter.cpp` and its public header: the inspected implementation contains no animation/track/keyframe parsing references.

Therefore UVW is **not starting from zero**: it already has a basic canonical-BoneID clip sampler and player. It does **not** yet have an importer that extracts animation tracks from glTF/VRM, an animation graph/state machine, blend-space evaluation, random-switch behavior, animation-variable schema, or Overte graph compatibility.

There is a specification alignment item to resolve explicitly: the uploaded development document's chapter 19 AvatarAsset example includes `std::vector<AnimationClip> animations`, while the current UVW AvatarAsset header explicitly excludes runtime animation state and stores no clips. Do not silently change either side. Decide whether immutable clip assets belong in AvatarAsset (with player state remaining in AvatarInstance) or in a separately referenced animation-asset collection.

### 10.4 Recommended reuse path

1. **Keep Overte's existing graph and bundled FBX resources working in the host.** They are a ready-made behavior oracle and motion library; do not port 127 binary files into UVW yet.
2. **Keep the current UVW AnimationClip/AnimationPlayer.** Extend only where a test demonstrates a missing semantic; do not replace them with AnimNode classes.
3. **Audit glTF/VRM animation import separately.** Define how source skeleton nodes map to stable UVW BoneIDs, preserve animation channels/interpolation/timestamps, report unsupported channels, and validate bind/reference-pose compatibility. The current importer has no demonstrated animation parsing.
4. **Specify a small graph subset before implementing a graph runtime.** Start with Clip, BlendLinear, StateMachine and Overlay only if a product behavior requires them. Treat RandomSwitch, BlendDirectional, IK nodes and network/user animation as separately gated features.
5. **Use the normal and optimized Overte graphs as behavior fixtures.** Compare selected inputs/animation variables and sampled joint transforms against the Overte host before claiming compatibility. The Android/optimized graph is a separate fixture, not an alias for the normal graph.
6. **Check licensing and redistribution rights for every FBX and graph file.** Their presence in the Overte repository does not, by itself, establish that UVW may redistribute them as a standalone motion pack. Preserve provenance and notices; do not copy assets until the applicable license and third-party content terms are confirmed.

### 10.5 Phase gate and decision

This is a static source/resource audit only. No Overte FBX or JSON graph has been copied into UVW; no animation importer, graph runtime, or IK code has been added; no build or test result is claimed.

The uploaded project plan explicitly says Phase 1 Inspector diagnostics must state that Animation Clip parsing is omitted in Phase 1, and that the Phase 1 gate precedes the next importer/adapter stage. Accordingly, the next implementation task remains completion and independent verification of the authorized Avatar Core/Import/Inspector Phase 1 deliverables. Animation graph compatibility remains a documented follow-on track, not a reason to widen Phase 1.


## 11. Binary FBX sample inspection and UVW track compatibility

Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`.

### 11.1 Inspected sample and what the binary proves

A first binary-level inspection was performed on the graph-referenced resource:

- File: `interface/resources/avatar/animations/idle.fbx`
- Git blob: `e5a08ec600087eaeed4c895805e43a85284a1d10`
- Size: 406,182 bytes
- FBX binary version: 7300 (FBX 7.3)
- The binary contains AnimationStack, AnimationCurve and AnimationCurveNode records, plus local transform property names for translation, rotation and scaling.
- A bounded marker scan found two `AnimationStack` name hits, 41 `AnimationCurve` name hits, and 24 `AnimationCurveNode` name hits. The scan also decoded seven `Model` object names: `Spine1`, `LeftHand`, `LeftHandIndex2`, `LeftHandRing1`, `RightHandPinky3`, `LeftUpLeg`, and `LeftFoot`. The curve-name marker is a substring of the curve-node name, so these marker counts are not presented as independently parsed FBX node totals.

These counts and names come from a bounded binary-record/string inspection of this one FBX, not a complete FBX SDK import, Blender evaluation, or a full reconstruction of its hierarchy. In particular, the seven Model records observed here must not be treated as the complete avatar skeleton or as proof that the clip contains only seven animated channels. Clip duration, exact key counts, frame rate, tangent/interpolation modes, root-motion semantics, parent hierarchy, and bind-pose transforms have not yet been decoded and verified.


A second pass sampled four additional graph-referenced FBX files. The following are raw binary name/property marker hits, not fully parsed FBX object or key counts:

| File | Bytes | FBX version | `AnimationCurve` marker hits | `AnimationCurveNode` marker hits | `Lcl Translation` hits | `Lcl Rotation` hits | `Lcl Scaling` hits | Blob SHA |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| `walk_fwd.fbx` | 219,489 | 7300 | 44 | 24 | 25 | 18 | 3 | `d128b4228e4aaa140740744dcb84d4921a87cdfc` |
| `run_fast_fwd.fbx` | 195,770 | 7300 | 43 | 25 | 20 | 25 | 3 | `c227428985bda599646e5da8924371ca5381395b` |
| `jump_standing_launch_all.fbx` | 303,569 | 7300 | 70 | 38 | 23 | 27 | 15 | `e75c85431b959b2963fa8d4de3b5ef485b4542df` |
| `emote_agree_headnod.fbx` | 507,311 | 7300 | 80 | 38 | 29 | 30 | 6 | `dbb46c1c5f8670c67d4a1a4f3f713f2b93fed419` |

This confirms that the selected locomotion, jump and gesture resources are binary FBX 7.3 files with different transform-property and curve-marker profiles. It does not establish frame counts, sampling rates, clip durations, or complete animated-bone coverage; those still require a real FBX parser/SDK or Blender-based inspection.


### 11.2 Direct comparison with the current UVW animation data model

The current UVW runtime already has a useful minimal destination representation:

- `BoneTrack` targets a stable `BoneID` and stores translation (`vec3`), rotation (`quat`) and scale (`vec3`) key arrays.
- Each key stores a `float` time value; `AnimationClip` stores `durationSeconds`.
- The current sampler uses linear `glm::mix` for vector channels and quaternion SLERP for rotations. The implementation does not carry source curve tangents or a per-track interpolation mode.
- `AnimationPlayer` resolves each track's `BoneID` against the target instance's pose and silently skips a track when that target bone is absent.

This means the destination runtime is not the blocker for a basic sampled clip. The missing work is at the conversion boundary: decode FBX animation objects and connections, associate scalar X/Y/Z curves with transform channels, convert source time units to seconds, convert source Euler/local transform conventions to UVW transforms, resolve source joint names to stable Canonical BoneIDs, and report unsupported or unmapped channels. The present sample inspection has not validated those conversions.

### 11.3 Compatibility matrix (evidence status)

| Source feature | UVW destination | Current assessment |
|---|---|---|
| Translation curves | `BoneTrack::translations` | Structurally representable after axis/unit conversion and curve sampling |
| Rotation curves | `BoneTrack::rotations` | Structurally representable after Euler/order/coordinate conversion and quaternion normalization |
| Scale curves | `BoneTrack::scales` | Structurally representable; non-uniform scale and negative-scale policy still need validation |
| Stable target joint | `BoneTrack::targetBoneId` | Requires explicit source-name-to-BoneID map; no evidence yet that all Overte source names map |
| Source curve interpolation/tangents | Current linear/SLERP sampler | Not preserved by the current data model; either bake samples to a declared tolerance or extend immutable clip data with interpolation metadata |
| Source timebase and duration | seconds / `durationSeconds` | Not yet decoded in this sample |
| Root translation / locomotion | ordinary translation track today | Product semantics (in-place vs root motion, world displacement ownership) are not specified by this sample |
| Different avatar proportions | same BoneID track | Bone identity alone does not solve retargeting; reference-pose and limb-length correction remain necessary |

The mapping examples in this sample are mixed: `LeftHand` and `LeftFoot` are semantically familiar canonical targets, while `Spine1` and finger-joint names require exact registry-level mapping. Do not infer mapping from string similarity or use nearest-joint matching as a substitute for semantic retargeting.

### 11.4 Decision and next proof

1. Keep the current UVW `AnimationClip` / `AnimationPlayer`; do not replace the runtime or introduce Overte `AnimNode` types.
2. Keep FBX parsing out of Avatar Phase 1, consistent with the project gate and the new Inspector deferred-capability diagnostic.
3. After the Phase 1 gate, inspect a representative set of idle, walk, run, jump and gesture FBX files with a real FBX parser/SDK or Blender in headless mode. Record full hierarchy, animation stacks/layers, duration, key counts, interpolation/tangent modes, animated joints and root motion.
4. Build an explicit source-joint-name to Canonical BoneID mapping report. Classify every source joint as mapped, intentionally ignored, or unsupported; fail with diagnostics rather than silently dropping unknown animated joints.
5. Compare sampled source poses against UVW poses on at least one matching rig, then test retargeting on rigs with different proportions. Measure joint/end-effector error and inspect foot sliding and hand alignment.
6. Do not redistribute the FBX files as a UVW motion pack until license and third-party content rights have been confirmed.

This is a narrow binary inspection of one FBX plus a source-level comparison with UVW's current headers/implementation. It is not a complete FBX importer, a full compatibility result, a build/test run, or an asset-license determination.


## 12. FBX asset licensing and redistribution checkpoint

At the pinned Overte source baseline, the repository-root `LICENSE` states that the software is licensed under Apache License 2.0 and separately warns that the software includes third-party and other platform software whose individual licenses must be consulted. The root license alone is therefore not sufficient evidence that every bundled avatar animation FBX may be extracted and redistributed as a standalone UVW motion pack.

A targeted path check did not find an `interface/resources/avatar/animations/README.md` or `interface/resources/avatar/README.md` at this commit. This is not proof that no separate attribution or upstream content terms exist elsewhere; it only means those two obvious per-directory documentation paths did not provide an asset-specific grant in this check.

**Decision:** retain Overte's FBX files as read-only audit fixtures and behavior references. Before copying any file into UVW, trace its provenance and applicable license/third-party terms, preserve notices, and record the permission basis for redistribution. If the rights cannot be established, use the files only within the permitted Overte-host workflow and create or license a separate UVW motion set.


## 13. Overte FBX loading and cross-skeleton retargeting pipeline

Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`.

### 13.1 Actual FBX loading path

The inspected host path is:

1. `AnimationCache` obtains and caches an `Animation` resource through the Qt `ResourceCache` / `QUrl` framework.
2. When the download completes, `Animation::downloadFinished` starts an `AnimationReader` on `QThreadPool`.
3. `AnimationReader::run` calls `FBXSerializer().read(_data, QVariantHash(), _url.path())` for `.fbx` resources.
4. The parser returns an `HFMModel`; the resource exposes its joint names and `HFMAnimationFrame` data.
5. `AnimClip` waits for the resource to load, then converts and retargets the source animation onto the active avatar skeleton. Once baked, it releases the original animation resource pointer.

This is a mature host pipeline, but it is not a standalone FBX library boundary: the implementation depends on Qt resource/network classes, `DependencyManager`, `QThreadPool`, HFM types and Overte's `FBXSerializer`. UVW should not link these into `avatar_runtime`.

### 13.2 Retarget algorithm worth extracting conceptually

The function `copyAndRetargetFromNetworkAnim` in `libraries/animation/src/AnimClip.cpp` contains a concrete retargeting algorithm:

- Build a name-based source/target joint index map.
- For every source frame, combine each joint's pre-rotation, sampled rotation and post-rotation.
- Convert source relative rotations to absolute rotations.
- For joints present in both rigs, copy the source absolute rotation to the target joint.
- For target joints missing from the animation, preserve the target default relative rotation composed with the already-evaluated parent absolute rotation.
- Convert the completed target absolute rotations back to target-relative rotations.
- Preserve each target joint's default scale.
- Retarget translation as `targetDefaultTranslation + boneLengthScale * (sourceFrameTranslation - sourceFirstFrameTranslation)`.
- Derive `boneLengthScale` from avatar/source Hips height, geometry/model unit scale and Hips-parent scale, with epsilon guards.

This is materially better than nearest-vertex or nearest-joint matching. It provides a useful baseline for semantic joint-name mapping, preserving target defaults, and scaling translation deltas between different avatar sizes. It is still a simple name-based correspondence plus global translation scale: it does not by itself solve differing limb proportions, different joint hierarchies, twist distribution, retarget pose mismatch, or foot/hand contact constraints.

### 13.3 Sampling, mirroring and additive behavior

Additional behavior in `AnimClip`:

- The header documents start/end positions as frames at 1/30 second.
- It evaluates between neighboring baked poses using fractional frame interpolation.
- It can lazily build mirrored pose frames through the target skeleton's mirror operation.
- It supports additive animation relative to a base animation, with separate relative-delta and absolute-delta baking paths.
- A source comment explicitly leaves mirrored relative animations as a TODO.

The current UVW clip sampler is different: it stores time in seconds and samples explicit vector/quaternion key arrays. The two representations can interoperate after conversion, but they are not equivalent. A conversion policy must choose between preserving supported source interpolation metadata or baking source curves to a documented sample rate and error tolerance. Do not assume Overte's 30-fps graph frame convention is the source FBX's native frame rate.

### 13.4 UVW reuse decision

1. Reuse the **algorithmic lessons**, not the Qt/HFM classes: explicit joint map, source/target reference-pose handling, missing-joint default preservation, rotation-space conversion, translation-delta scaling and golden-pose comparison.
2. Implement any future retargeter as a pure UVW module over canonical rig bindings, skeleton definitions, reference poses and pose buffers. It must return diagnostics for unmapped or ambiguous joints.
3. Do not copy Overte's exact Hips-height formula without tests. First compare it against limb-length-aware alternatives on short/tall, broad/narrow and proportionally different rigs.
4. Preserve target default scale unless a deliberate scale-retarget policy is specified; test non-uniform and negative scale separately.
5. Add regression fixtures for same-rig playback, missing optional joints, extra source joints, different proportions, root translation, mirrored left/right limbs, additive deltas and foot/hand end-effector error.
6. Keep this work outside Avatar Phase 1. It becomes eligible only after the project's Phase 1 gate and after the FBX importer/licensing boundary is decided.

No Overte source code was copied into UVW by this audit. This section documents behavior from a static review of the pinned host implementation; no retargeter was implemented or tested here.


## 14. Retargeting algorithm limitations and UVW acceptance requirements

A closer read of `buildJointIndexMap`, `copyAndRetargetFromNetworkAnim` and `AnimSkeleton::buildSkeletonFromJoints` narrows the reuse conclusion. Overte provides a practical baseline, not a complete general-purpose retargeting solution.

### 14.1 Mapping is exact-name based, not semantic or topology aware

- `buildJointIndexMap(dstSkeleton, srcSkeleton)` iterates every source joint and stores the destination index returned by exact string lookup. In the call site, the destination is the animation skeleton and the source is the avatar skeleton, so the resulting vector is indexed by avatar joint index and contains the matching animation joint index (or -1).
- The map does not validate parent-child correspondence, chain topology, bone direction, rest orientation, or duplicate semantic aliases.
- `AnimSkeleton` builds its name lookup by string. If names collide, it prefers an entry marked as a skeleton joint over a non-skeleton joint, but the mapping layer does not produce an ambiguity diagnostic.
- The algorithm therefore works best when source and target rigs share compatible names and broadly compatible hierarchy conventions. It is not evidence that arbitrary VRM, MakeHuman, SL/Bento or scanned rigs can be retargeted safely by name alone.

### 14.2 Rotation retargeting has a reference-pose compatibility assumption

The source path combines FBX pre-rotation, sampled frame rotation and post-rotation, then converts source local rotations into source absolute rotations. For mapped joints it copies those absolute rotations directly into the target absolute-rotation array, then converts that array to target-relative rotations. For unmapped target joints it preserves the target's default relative rotation under the already evaluated target parent.

This is a useful hierarchy-space transfer technique, but the inspected function does not calculate an explicit source-rest-to-target-rest rotational correction (for example, a per-joint rest-orientation delta). Therefore different local bone axes, bind orientations or authoring conventions may yield incorrect target-relative rotations even when names match. This must be tested, not assumed away. UVW should represent source and target reference poses explicitly and define a correction transform per mapped joint where needed.

### 14.3 Translation scaling is a heuristic, not limb-aware retargeting

The scale factor uses Hips absolute-default Y translation, geometry/model unit scales and Hips-parent scale. This is a compact global scale heuristic. It is not a direct measurement of full avatar height and does not account for per-chain proportions such as upper-arm/forearm or thigh/calf ratios. It also applies source-frame translation deltas relative to the first animation frame, rather than deriving a separate scale for every bone segment.

UVW should initially compare this global scale baseline with a limb-length-aware method. The acceptance set must include avatars with different total height and different proportions, not only uniformly scaled copies.

### 14.4 Hierarchy and unmapped-joint policy

Overte's missing-target-joint path preserves the target default local rotation and translation, which is a sound fallback. However, the algorithm does not reject a source/target pair whose mapped joints have incompatible parent chains, and the mapping result is not surfaced as a user-facing diagnostic report.

UVW's importer/retargeter should emit, at minimum:
- exact source joint name and source parent;
- resolved Canonical BoneID / target joint and target parent;
- mapping method (explicit alias, exact canonical name, or rejected);
- duplicate/ambiguous name status;
- unmapped animated source joints;
- missing optional target joints;
- hierarchy mismatch and rest-pose correction status.

Do not silently discard animated source joints or claim successful retargeting when critical torso/limb chains are unresolved.

### 14.5 Required UVW retarget test matrix

Before accepting a UVW retargeter, test:

1. Same rig, same rest pose: source and target end-effector positions should agree within a declared tolerance.
2. Same topology, different global scale: verify translation scaling and foot contact.
3. Different proportions: independently vary upper/lower arm and upper/lower leg lengths.
4. Different rest orientation: rotate local bone axes while preserving semantic joint identity; verify rest-pose correction.
5. Different hierarchy: insert helper/twist bones and test explicit chain mapping behavior.
6. Missing optional bones and extra source bones: preserve target defaults and report all omissions.
7. Duplicate joint names: reject ambiguity or require explicit path-qualified mapping.
8. Root motion and in-place locomotion: distinguish pose translation from world displacement ownership.
9. Mirroring: verify left/right semantic swaps and reflection conventions; do not assume name-prefix swapping alone is sufficient.
10. End-effectors: measure feet, hands and head positions as well as joint angular error.

**Updated conclusion:** reuse Overte's source/target mapping pattern, absolute/local pose conversion, missing-joint default preservation and translation-delta baseline as reference behavior. Do not port its algorithm verbatim as UVW's final retargeter. UVW requires explicit rest-pose correction, hierarchy validation, alias/ambiguity diagnostics and proportion-aware validation. No retargeter code was added in this audit.


## 15. UVW AnimationPlayer behavior audit: direct track application vs full-pose retargeting

A source review of UVW `AnimationPlayer.cpp`, `AnimationClip.cpp` and `RuntimePoseState.cpp` identifies an important distinction that must remain explicit in future integration work.

### 15.1 Current behavior

- `AnimationPlayer::evaluateCurrentPose` iterates only the tracks present in the clip.
- Each track resolves its target `BoneID` to a runtime `JointIndex`. If the target bone is missing, the track is silently skipped.
- The player reads the joint's current local transform, samples only channels that contain keys, and writes the result back.
- `AnimationClip::sampleTrack` uses the existing in/out transform as fallback for an empty translation, rotation or scale channel.
- `RuntimePoseState::resetToBindPose()` exists, but `AnimationPlayer::evaluateCurrentPose()` does not call it or otherwise restore a reference pose before applying the clip.

This is a valid minimal direct-track player when the caller deliberately manages the starting pose and the clip contains the expected tracks/channels. It is not yet a full-pose retargeting system.

### 15.2 Observable edge case

If clip A animates a joint and clip B omits that joint, evaluating B after A leaves the joint at A's last transform, because B never touches it. The same can happen when a track contains no keys for one transform channel: that channel retains whatever value was already in the mutable pose. A caller can avoid some cases by resetting the pose to BindPose before evaluation, but this policy is not owned or enforced by the player today.

This differs from the inspected Overte retarget path, which builds a target pose for every target joint and explicitly preserves the target default transform for joints absent from the source animation.

### 15.3 Required decision before graph/blend integration

After the Avatar Phase 1 gate, define a clear pose-evaluation contract:

1. **Base pose source:** bind pose, canonical reference pose, animation base clip, or an explicit upstream pose buffer.
2. **Per-frame initialization:** whether the player resets a working pose from that base or consumes an immutable input pose and writes a separate output pose.
3. **Sparse channel semantics:** define whether a missing channel means preserve base pose, preserve previous frame, or zero/identity; do not leave this implicit.
4. **Missing BoneID policy:** report missing/unsupported tracks with diagnostics and decide whether critical tracks fail the clip.
5. **Clip transitions:** test switching from a clip with many tracks to one with fewer tracks, including joints and channels omitted by the second clip.
6. **Multiple layers:** specify whether clips blend into a shared pose buffer, apply additive deltas, or override by explicit masks/weights.

Prefer a pure evaluation function of the form conceptually `evaluate(basePose, clip, time, layerConfig) -> outputPose + diagnostics`, so evaluation is deterministic and does not depend on stale mutable pose values from the previous frame. The exact API is intentionally not prescribed here.

### 15.4 Scope boundary

Do not expand Avatar Phase 1 to fix or extend animation playback. The current Inspector must continue to report animation clip parsing as deferred. Treat this as a documented post-Phase-1 correctness requirement, not as an implementation claim.


## 16. Retarget Profile architecture: one algorithm, pair-specific data

This section is a post-Phase-1 architecture proposal derived from the uploaded technical development document and the Overte/UVW source audits above. It is not an approved implementation change, and the uploaded document does not currently define a concrete `RetargetProfile` type.

### 16.1 Constraints already established by the technical document

The uploaded document establishes these requirements:

- Chapter 18 requires one Universal Avatar System: external formats are import/export boundary concerns and must not introduce format-specific runtime branches (paragraphs 640-647).
- Heterogeneous rigs must be extended/fallback-handled through one shared mechanism; absent bones or expressions must not create a second legacy avatar evaluator (paragraph 646).
- The three-layer model separates immutable shared `AvatarAsset`, mutable `AvatarInstance`, and immutable per-frame `AvatarFrameState` (paragraphs 694-729).
- The document schedules Animation + Retargeting + IK as Stage 3, after Avatar Core + Skeleton (paragraphs 761-764).
- Chapter 19's Phase 1 scope defines `JointDefinition`, `SkeletonDefinition`, `AvatarAsset`, and pose data, but does not define a retarget-profile schema (paragraphs 1463-1486).

Therefore a Retarget Profile must not become a format-specific runtime, and this proposal must not be implemented as part of Avatar Phase 1.

### 16.2 Separate import normalization from rig-to-rig retargeting

Do not combine these two responsibilities into one profile.

**A. Import normalization (source-boundary conversion)**

The importer converts source-native data into canonical UVW units and conventions before it reaches Avatar Runtime:

- coordinate handedness and axis conversion;
- unit scale (for example, centimetres to metres);
- transform and matrix convention conversion;
- source joint hierarchy and stable joint identity;
- source rest/bind transforms;
- source animation timebase and interpolation conversion;
- source-format aliases and source-specific parsing diagnostics.

This conversion belongs to the importer/asset-building boundary. Format names and parser-specific objects may exist here; they must not leak into Runtime data or branches.

**B. Retarget binding (source-rig to target-rig pair)**

A retarget binding describes how one already-normalized canonical source skeleton maps onto one target skeleton. It is pair-specific data, not a format adapter and not a second algorithm.

It should contain, at minimum:

- source and target canonical skeleton fingerprints/IDs;
- explicit source-joint to target-joint correspondence using stable IDs or path-qualified identities, never array indices as persistent identity;
- mapping provenance: explicit semantic mapping, approved alias, exact canonical identity, or unmapped;
- source and target reference-pose transforms for mapped joints;
- per-joint orientation/basis correction where required;
- parent-chain and semantic-chain validation results;
- optional per-chain translation scale policy and measured segment lengths;
- missing-target-joint fallback policy;
- left/right semantic pairing and mirror metadata where applicable;
- profile schema and algorithm version for deterministic cache invalidation.

The binding contains data and validated decisions. It must not contain FBX/VRM/SL-specific code, parser objects, Qt types, or format-specific execution paths.

### 16.3 Ownership and lifetime

Recommended ownership:

1. `AvatarAsset` owns its immutable `SkeletonDefinition`, canonical semantic bone assignments, and reference/bind pose. This matches the uploaded document's immutable asset model.
2. A `RetargetBinding` belongs to a source-skeleton/target-skeleton pair. It should not be embedded as a single universal profile inside either AvatarAsset because the same source rig can target many body rigs and one target can receive many source rigs.
3. A validated binding may be cached as an immutable derived resource, keyed by source skeleton fingerprint + target skeleton fingerprint + mapping-policy version + retarget-algorithm version.
4. `AvatarInstance` may hold the selected binding handle as runtime configuration/state, but not mutable mapping tables or source-format parser state.
5. Per-frame retarget evaluation consumes the binding and source pose and writes a complete target pose result/diagnostics. It must not mutate the shared binding.

This keeps asset sharing, pair-specific compatibility, and per-instance playback state separate.

### 16.4 Retarget evaluation model

The target output must be a complete pose, not a sparse mutation of whatever pose happened to be left by the previous clip.

Conceptual flow:

1. Start from the target skeleton's declared reference/bind pose or an explicit base pose supplied by the animation layer.
2. Evaluate the normalized source animation into a source pose.
3. Resolve each mapped source joint through the validated binding.
4. Convert source local motion relative to its source reference pose into a motion delta.
5. Apply the binding's joint-frame correction and target reference pose to obtain target local motion.
6. Apply the declared translation policy for root and mapped chains.
7. Preserve target reference/base transforms for unmapped optional target joints; report unsupported or critical unmapped animated source joints.
8. Recompute target absolute/model-space pose in parent-before-child order.
9. Return output pose plus structured diagnostics; do not silently skip a track or leave stale values from a prior clip.

For rotations, the implementation must document its multiplication convention and the coordinate frame in which each delta is defined. A candidate local-delta formulation is:

- source local motion delta = inverse(source reference local rotation) × source animated local rotation;
- convert that delta through the per-joint source-to-target local-frame correction;
- compose the corrected delta with the target reference local rotation.

The exact multiplication order and correction transform must be fixed by unit tests using known rotations; the formula above is a design sketch, not a claim that a specific implementation already exists.

Translation must not be reduced to one global avatar-height multiplier for every joint. Root displacement, pelvis motion, limb-chain motion, and in-place locomotion need explicit semantics. Start by comparing a global scale baseline with per-chain segment ratios; add more complex IK/contact correction only when measured end-effector error demonstrates the need.

### 16.5 Mapping and fallback rules

- Prefer explicit semantic mapping to canonical joint identities.
- Accept aliases only when they are declared, versioned, and unambiguous.
- Exact string equality may be a fallback lookup, not proof of anatomical equivalence.
- Use path-qualified identities when duplicate joint names occur.
- Reject or mark ambiguous mappings; never choose the first duplicate silently.
- Helper/twist bones require explicit chain policy (preserve, distribute, collapse, or ignore with diagnostics); do not map them to an unrelated canonical joint.
- Missing optional target joints retain target base/reference transforms.
- Unknown animated source joints are classified as mapped, intentionally ignored, or unsupported. Critical torso/root/limb omissions must fail validation or lower the compatibility result, not disappear silently.
- Classic SL/Bento rigs with fewer joints must use the same target-pose fallback and extension semantics described in chapter 18; they must not route through a legacy runtime.

### 16.6 Required diagnostics and compatibility result

A retarget validation report should include:

- source/target skeleton fingerprints and profile version;
- each source joint name/path/parent and its target joint/path/parent;
- mapping method and confidence/status;
- duplicate names, alias collisions, and unresolved animated joints;
- missing optional and missing critical target joints;
- parent-chain/topology mismatch;
- reference-pose correction availability and magnitude;
- translation scale policy and per-chain ratios;
- root-motion policy;
- preserved, distributed, collapsed, and ignored helper/twist joints;
- final compatibility classification and reasons.

Do not report a single boolean “retarget succeeded” without the underlying mapping and fallback diagnostics.

### 16.7 Post-Phase-1 acceptance tests

Before the retargeter is accepted in Stage 3, add deterministic tests for:

1. Same skeleton and same reference pose: source/target poses and end-effectors agree within a declared tolerance.
2. Same topology with different global scale.
3. Different limb proportions (upper/lower arm and thigh/calf varied independently).
4. Different local rest orientations with identical semantic joints.
5. Different parent hierarchies and inserted helper/twist joints.
6. Missing optional target joints and extra source joints.
7. Duplicate names and ambiguous aliases.
8. Root motion versus in-place locomotion.
9. Left/right mirroring and semantic pairing.
10. Sparse clip A to sparse clip B transition: omitted joints/channels return to the declared base-pose semantics, not stale prior values.
11. Non-uniform/negative scale policy.
12. End-effector position/orientation error for feet, hands and head, plus joint angular error.

Use synthetic rigs first, then licensed real VRM, glTF and SL/Bento assets. The uploaded document's Architecture Gate additionally requires the three real asset classes to run through the same animation/IK path and specifies a joint-distance threshold below 0.0005 m (paragraph 759); the synthetic suite does not replace that gate.

### 16.8 Recommended decision

Adopt the two-layer model conceptually:

- **Importer normalization profile:** source-specific conversion at import time, producing only canonical asset/skeleton/animation data.
- **Retarget binding:** immutable, versioned, source-rig/target-rig pair data consumed by one format-agnostic retarget algorithm.

Do not create one RetargetProfile per external format, and do not put pair-specific bindings directly into the shared AvatarAsset as if they were intrinsic to that asset. Keep this as Stage 3 design work after the Phase 1 gate. No Retarget Profile code, importer changes, runtime changes, or tests were added by this documentation update.


## 17. Product scope correction: Second Life Mesh Avatar compatibility first

This section records the narrowed product direction discussed after section 16. It is a scope recommendation for architecture review, not an implementation claim and not yet a revision to the uploaded master technical specification.

### 17.1 Supported target

UVW should not commit to broad, first-class support for every external avatar format. The first external compatibility target should be the Second Life (SL) avatar content ecosystem, with emphasis on rigged Mesh Avatars and Project Bento compatibility.

VRM, generic glTF avatar conventions, MakeHuman, arbitrary FBX rigs, and scanned-human rigs should not be treated as equal product requirements or mandatory release gates. They may remain internal authoring/test inputs or optional future importers, but they should not drive the core data model or multiply runtime branches.

This is a deliberate reduction in product scope, not a reduction in the quality of the unified internal Avatar Runtime.

### 17.2 What SL compatibility actually means

SL mesh avatars are commonly assembled from multiple worn mesh objects rather than one monolithic body mesh. A practical compatibility target must therefore account for:

- multiple independently stored mesh parts (for example body, head, hair, clothing and footwear);
- shared rig/skeleton evaluation across those parts;
- per-part skin weights and bind data;
- legacy SL skeleton joints plus optional Project Bento extensions;
- attachment points and rigid/rigged attachments;
- joint-position overrides, including conflict resolution when more than one worn item supplies an override;
- per-part material/texture assignments and appearance layering;
- alpha masking / hiding the classic system body where required by the appearance composition;
- partial skeleton usage: a mesh part need only reference the joints it actually uses;
- SL-specific import constraints and diagnostics.

The product should distinguish a mesh-part asset from the assembled avatar appearance. An assembled avatar is a composition of body/head/clothing/accessory mesh parts, skeleton configuration, material/texture layers, alpha masks, and attachment bindings. It is not necessarily a single geometry or a single texture atlas.

### 17.3 SL boundary and format policy

The documented SL mesh upload path uses COLLADA (.dae) with rigging information. Treat SL COLLADA parsing and SL-specific skeleton/weight/joint-override interpretation as an importer-boundary concern. Convert the result into UVW's canonical mesh-part, skeleton-binding, material and appearance data.

Do not carry COLLADA types, SL inventory concepts, viewer-specific parser objects, or SL-specific conditionals into the shared Avatar Runtime.

The importer should preserve enough source provenance to explain unsupported data and conversion loss. It must not silently discard joint overrides, weights, materials, or attachment semantics.

A future importer for another format is justified only by a concrete product requirement and must map into the same internal asset and appearance model.

### 17.4 Consequences for the internal architecture

Prioritize the following reusable primitives:

1. **AvatarSkeleton:** the stable SL-compatible base joint set, with Bento joints represented as supported extensions rather than forcing every asset to contain every joint.
2. **MeshPartAsset:** independent geometry, skin weights, bind data, material slots and source diagnostics.
3. **SkinBinding:** per-mesh-part mapping from its local skin joint palette to the shared avatar skeleton. This is not the same as an animation RetargetBinding.
4. **JointOverrideSet:** per-wearable candidate joint-position overrides plus deterministic composition/conflict policy. Do not silently apply whichever mesh happens to load last.
5. **AttachmentBinding:** rigid attachment point or rigged mesh-part relationship.
6. **AvatarAppearanceComposition:** ordered set of worn parts, material/texture layers, alpha masks, and visibility rules.
7. **AnimationPose:** one shared skeleton pose evaluated once and consumed by all rigged mesh parts.

This is narrower than a universal cross-format Retarget Profile system. For SL-compatible mesh parts already rigged to the SL skeleton, the first requirement is correct shared-skeleton skinning and joint override handling, not arbitrary source-to-target retargeting. General retargeting remains a later capability for animation/rig interoperability when a real product case requires it.

### 17.5 Compatibility tiers

Use explicit acceptance tiers so that “SL compatible” is testable:

- **Tier 1 — Renderable mesh part:** load geometry, materials, UVs, skin weights and bind transforms; render a single rigged part on the SL-compatible skeleton.
- **Tier 2 — Assembled Mesh Avatar:** compose multiple body/head/clothing/accessory parts; share one pose; support attachment points, alpha masks and per-part materials.
- **Tier 3 — Bento and appearance behavior:** support Bento joint extensions, partial joint palettes, joint-position overrides and deterministic conflict diagnostics/resolution.
- **Tier 4 — SL appearance fidelity:** reproduce the agreed subset of SL wearable/texture layering, shape-driven appearance and animation behavior using licensed fixtures and documented tolerances.

Do not claim full SL compatibility merely because a DAE file parses or a skinned mesh deforms.

### 17.6 Required decision against the current master specification

The uploaded master technical document currently names real VRM, SL Bento and glTF assets as the Architecture Gate fixture set (paragraph 758) and asks for the same animation/IK path across those three classes (paragraph 759). That requirement conflicts with the narrowed product scope proposed here.

Before changing release gates or deleting importer work, the architecture owner must explicitly revise the master specification: replace the three-format gate with representative SL mesh-avatar fixtures covering legacy skeleton, Bento extensions, multi-part assembly, joint overrides, materials/alpha masks and animation. Until that revision is approved, this audit records a proposed scope change only; it does not silently reinterpret the existing gate.

### 17.7 Evidence basis and limitations

Second Life's official Knowledge Base describes mesh avatars as custom rigged mesh attachments worn over the classic avatar skeleton, often with the classic body hidden by alpha masks; it also describes layered worn appearance items. Project Bento extends the existing skeleton and attachment points while preserving compatibility with existing content. SL mesh upload documentation describes skin weights and optional joint-position overrides, and the Bento documentation specifies a per-mesh joint limit.

These facts establish the shape of the compatibility problem. They do not establish that UVW currently imports SL COLLADA, implements the SL wearable system, or reproduces every commercial mesh-body vendor's proprietary material/UV conventions. Vendor-specific body UV layouts, skin appliers and proprietary products require separate licensing and compatibility review.


## 18. UVW main-branch implementation audit against the SL Mesh Avatar target

Audit scope: read-back of the current `main` branch source files listed below. This is a source-level implementation audit, not a local build, CTest, CI, real-asset, or runtime acceptance report. The file SHA values identify the exact blobs inspected.

### 18.1 Source files inspected

| File | Blob SHA | Evidence used |
|---|---|---|
| `source/avatar_asset/include/uvw/asset/AvatarAsset.hpp` | `5710a849663b08929f086c01a81532e945c34df7` | One deform skeleton and BindPose; vectors of MeshData, MaterialData and SkinningData; AppearanceData |
| `source/avatar_asset/include/uvw/asset/MeshData.hpp` | `1b427239c0afb886b1c6c60a5b870f78dd1fd2ac` | Geometry, UV0/UV1, vertex attributes, indices and submesh/material ranges |
| `source/avatar_asset/include/uvw/asset/SkinningData.hpp` | `b12b73238ccc1bda2ab0136dcd09ca2143f3c46d` | Per-mesh CSR influence data; each influence addresses a global deform-skeleton JointIndex |
| `source/avatar_asset/include/uvw/asset/MaterialData.hpp` | `e3e13d73ca92b9a7b4843a3bfd0bebde52c5eeed` | PBR factors, texture references, alpha modes and semantic roles |
| `source/avatar_asset/include/uvw/asset/AppearanceData.hpp` | `dd407d28119065492b3cf7d62eed1869f4348712` | Appearance entries, material overrides, hidden face groups and clothing-fit bindings |
| `source/avatar_core/include/uvw/avatar/SkeletonDefinition.hpp` | `3ddd6b0c2233eb5fb76976e80600f3020b2a9db4` | Ordered joint hierarchy and local bind transforms |
| `source/avatar_core/include/uvw/avatar/CanonicalBoneRegistry.hpp` | `71a0f56a587dc4793ce31facf9286cb8d69f1419` | UVW semantic/animation/deformation mapping roles and canonical binding |
| `source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp` | `33121d94283a453ec1045a50468009f5e1a2f49d` | 64-entry UVW canonical table, including 22 Core entries and Extended entries |
| `source/avatar_import/include/uvw/import/IAvatarImporter.hpp` | `1977ffd5a709f76b6b66ecb7f77c77516a924621` | Importer interface and source-format enum |
| `source/avatar_import/CMakeLists.txt` | `3fb2435a569cb6c13af1a36458cac16ce7453608` | Compiled importer source list |
| `source/avatar_import/include/uvw/import/MockAvatarImporters.hpp` | `3a6f44b8894b2b0a81ec57142fd31ae3e814bb78` | Mock VRM, glTF and SL Bento importer declarations |
| `source/avatar_import/src/MockAvatarImporters.cpp` | `baa5767efbb815dee2b9396ebc0369659e0b7dae` | Mock SL coordinate conversion and fixture construction |
| `source/avatar_import/include/uvw/import/GlbVrmImporter.hpp` | `a141c482b03ba0d0ab9bc10baeb96ad12bbfb63a` | Real GLB/VRM importer declaration |
| `source/avatar_import/src/GlbVrmImporter.cpp` | `5f89565e8d3ddc124d14a8c5150a7b098ea5997e` | GLB container/JSON/accessor parsing implementation |
| `source/avatar_inspector/main.cpp` | `5df5e57f157d975fe4956898d3fbfc013e471085` | Inspector defaults to mock VRM and offers mock VRM/glTF/SL modes |

### 18.2 Current implementation findings

**A. Unified asset foundation exists, but the SL composition model is incomplete.**

`AvatarAsset` already owns one `SkeletonDefinition`, one asset-level `BindPose`, multiple `MeshData` objects, multiple `SkinningData` objects, materials and an `AppearanceData` collection. This is a useful starting point for a multi-part avatar and does not require one monolithic body mesh.

However, the present `SkinningData` stores each vertex influence as a direct global deform-skeleton `JointIndex`. It does not preserve an SL mesh part's source-local joint palette, source joint ordering, per-controller inverse-bind matrices, or an explicit per-part mapping from that local palette to the shared skeleton. The asset-level BindPose is generated from the one SkeletonDefinition. Therefore the current model is not yet sufficient to faithfully preserve all COLLADA skin-controller binding data for independently rigged SL mesh parts.

**B. Mesh/material support is partial.**

`MeshData` supports independent geometry, two UV sets, submeshes and material indices. `MaterialData` supports PBR factors, texture references and `AlphaMode::Mask`. `AppearanceData` supports appearance slots, mesh visibility, material overrides, hidden face groups and clothing-fit references.

These primitives are useful, but the inspected structures do not define SL attachment-point bindings, rigid/rigged attachment ownership, joint-position override candidates, deterministic override conflict resolution, or an explicit ordered SL wearable/texture-layer composition model. A hidden-face group is not by itself proof of full SL alpha-mask texture semantics. The presence of `AlphaMode::Mask` is not proof that SL alpha-mask assets are imported or composed correctly.

**C. No real SL COLLADA importer is registered.**

The current `source/avatar_import/CMakeLists.txt` compiles `GlbVrmImporter.cpp`, `ObjImporter.cpp`, and `MockAvatarImporters.cpp`. There is no SL COLLADA importer source in that target. `IAvatarImporter.hpp` enumerates Mock SL Bento, OBJ, GLB and VRM formats; it does not define a real SL DAE source format. The real GLB/VRM importer is an existing implementation, but it should not be mistaken for SL compatibility.

**D. The SL importer fixture is only a small mock.**

`MockSlBentoImporter` applies a documented basis conversion and constructs a simplified skeleton plus one small triangle mesh, one material and a skinning record whose vertices are weighted to the hips joint. It is useful for exercising the common importer interface and basic coordinate conversion. It does not exercise the actual SL legacy skeleton joint set, Bento extension inventory, multiple independent mesh parts, per-part joint palettes, real bind matrices, attachment points, joint overrides, alpha-mask composition, or a real DAE file.

**E. The current Inspector is not yet an SL acceptance tool.**

The inspected `avatar-inspector` defaults to `vrm` and selects only mock VRM, mock glTF or mock SL importers. It reports skeleton topology, canonical mappings, BindPose identity error and runtime-instance readiness. It does not inspect real SL COLLADA input or report the SL-specific compatibility diagnostics required by revised section 19.5. The presence of a `--mock sl` option is not real SL importer acceptance.

### 18.3 Compatibility tier assessment

| Revised target tier | Current status from inspected source | Reason |
|---|---|---|
| Tier 1 — Renderable SL mesh part | **Not demonstrated** | No real DAE importer; no preservation of source-local skin palette and controller IBM data; mock fixture is not representative |
| Tier 2 — Assembled multi-part Mesh Avatar | **Partial data-model foundation only** | Multiple meshes/materials and appearance entries exist, but no explicit SL attachment composition or complete per-part skin binding |
| Tier 3 — Bento and appearance behavior | **Not implemented / not demonstrated** | No real Bento joint inventory importer, joint-position override model or deterministic conflict policy |
| Tier 4 — SL appearance fidelity | **Not demonstrated** | No real SL wearable/texture-layer import and composition acceptance evidence |

No tier should be marked passed on the basis of the current mock importer.

### 18.4 Recommended implementation sequence

Keep the revised technical document's Phase 1 boundary intact. Do not add a real DAE parser to Phase 1 merely to make the Inspector appear more complete.

1. **Specification freeze:** define the verified SL Legacy Skeleton joint inventory, Bento extension IDs, attachment-point identities, coordinate conversion and source provenance. Keep SL joint identity separate from UVW CanonicalBone IDs; semantic mapping may refer to both but must not conflate their identity domains.
2. **Asset-model extension proposal:** define a per-mesh-part SkinBinding containing the source joint palette/order, source inverse-bind matrices and resolved mapping to the shared SkeletonDefinition. Define attachment bindings and a JointOverrideSet with an explicit deterministic conflict policy. Preserve the existing common AvatarAsset / AvatarInstance / frame-state ownership model.
3. **Phase 1.5 importer:** add a real SL COLLADA (.dae) importer at the import boundary. It must fail with structured diagnostics for unsupported or ambiguous data rather than silently dropping skin controllers, weights, transforms, materials or overrides.
4. **Inspector and fixture expansion:** retain small mocks for unit tests, but add multi-part mock fixtures and then licensed/redistributable real SL DAE fixtures. Inspector output must identify the exact SL feature subset exercised and every unsupported feature.
5. **Tiered acceptance:** test Tier 1 before Tier 2; test Bento and override conflicts before claiming Tier 3; reserve Tier 4 for appearance fidelity and real-content visual acceptance.

### 18.5 Scope treatment of existing non-SL importers

The current main branch contains GLB/VRM and static OBJ importer code. The narrowed product scope means these are not new mandatory compatibility commitments and should receive no further feature expansion unless a concrete product decision reopens that scope. This audit does not delete existing code or change its build status. Retiring, quarantining, or retaining those importers as internal tooling is a separate repository-maintenance decision.

### 18.6 Validation boundary

- Current `main` source files were read back from GitHub and their blob SHAs are listed in §18.1.
- This section is a source-level inspection only.
- No local configure/build, CTest, Python tests, GitHub Actions run, real SL DAE import, renderer validation, or visual comparison was performed for this audit update.
- No Avatar compatibility tier is claimed as passed.
- No source code, schemas, stable IDs, or runtime behavior were changed by this audit section.


## 19. Animation graph runtime inputs and configuration compatibility audit

Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`. This section extends §§10–12 with a direct read-back of the graph-selection path, the three JSON resources, the loader implementation, and the Rig-side animation-variable/user-animation integration.

### 19.1 Exact graph selection and runtime ownership

The inspected `MyAvatar::initAnimGraph()` selects the graph in this order:

1. User preference override URL (`_prefOverrideAnimGraphUrl`), when non-empty.
2. Avatar FST-provided graph override URL (`_fstAnimGraphOverrideUrl`), when non-empty.
3. Bundled default `avatar/avatar-animation.json`.
4. The default is replaced by `avatar/avatar-animation-optimized-ik.json` when `Q_OS_ANDROID` or `HIFI_USE_OPTIMIZED_IK` is defined.

The selected graph is passed to `_skeletonModel->getRig().initAnimGraph(graphUrl)`. Separately, `Rig.cpp` creates a second loader for `avatar/network-animation.json`. This means there are at least two distinct graph responsibilities: local locomotion/gesture/IK behavior and network/user-animation transitions. They must not be flattened into one presumed graph.

Read-back source identities:

| File | Blob SHA |
|---|---|
| `interface/src/avatar/MyAvatar.cpp` | `1c775517808ecc00c08bf36103a4d3e399e36c45` |
| `libraries/animation/src/Rig.cpp` | `9e0d5ed1324a97d26ee45e9506262453b83f6d4f` |
| `libraries/animation/src/AnimNodeLoader.cpp` | `066ccec056b76abe5591a555d9268a0611d228ac` |
| `libraries/animation/src/AnimNodeLoader.h` | `ac27402cf71a80c2176f1df76d6de690c453b0e9` |
| `interface/resources/avatar/avatar-animation.json` | `3ee0f6f9c4c91fe2da15b37b6238cb7b1980ffcc` |
| `interface/resources/avatar/avatar-animation-optimized-ik.json` | `2aad89228af6cabea458929222cfbe7233fa1d77` |
| `interface/resources/avatar/network-animation.json` | `d1046d2c6b5458a437d625392d9f72ac3d83f577` |

### 19.2 The optimized graph is a different IK configuration, not simply a smaller graph

A fresh recursive traversal of the three pinned JSON files gives:

| Node type | Default graph | Optimized graph | Network graph |
|---|---:|---:|---:|
| State machine | 7 | 6 | 2 |
| Random-switch state machine | 27 | 27 | 0 |
| Clip | 201 | 197 | 6 |
| Linear blend | 15 | 15 | 0 |
| Linear movement blend | 6 | 6 | 0 |
| Directional blend | 4 | 4 | 0 |
| Overlay | 6 | 5 | 0 |
| Default pose | 1 | 1 | 0 |
| General inverse kinematics | 1 | 1 | 0 |
| Two-bone IK | 2 | 4 | 0 |
| Pole-vector constraint | 2 | 4 | 0 |
| Spline IK | 0 | 1 | 0 |
| **Total** | **272** | **270** | **8** |
| Unique clip URLs | 125 | 121 | 2 |

The optimized graph has two fewer total nodes and four fewer clips, but it has more explicit two-bone and pole-vector nodes (four each instead of two each) and includes one spline-IK node. Therefore “optimized” must not be interpreted as “same graph with all IK removed” or as a simple low-cost graph. It is a separately authored IK topology/configuration. Any UVW compatibility fixture must identify which graph was used.

### 19.3 The graph's real contract is larger than its JSON node tree

The loader recognizes node types for Clip, BlendLinear, BlendLinearMove, Overlay, StateMachine, RandomSwitchStateMachine, Manipulator, InverseKinematics, DefaultPose, TwoBoneIK, SplineIK, PoleVectorConstraint and BlendDirectional.

The loader does more than deserialize generic node objects:

- It resolves animation clip URLs relative to the containing graph URL.
- It parses type-specific parameters, including blend alpha/variables, movement characteristic speeds, overlay bone sets, IK targets/flex coefficients and state-machine transitions.
- It constructs child nodes and then processes state-machine/directional-blend relationships.
- Its public loader class is a QObject and its header exposes QNetworkReply, QSharedPointer, QString, QUrl and Qt signal/slot behavior. The implementation uses QJsonDocument/QJsonObject/QJsonArray and QFile.

Consequently, a future UVW graph importer should not just retain arbitrary JSON blobs. It needs a versioned, typed schema with validation for node types, node IDs, child references, transitions, clip resource references, variable types and per-node parameter constraints. Unknown node types and unsupported properties must produce diagnostics rather than silent fallback.

### 19.4 Animation variables are a runtime API, not incidental JSON strings

The default graph references movement/input state (forward/back/strafe/turn/fly/takeoff/air/seat), random idle and seated behavior, hand-pose state, overlay weights, foot IK enable/target/pole variables and whole-body IK targets. The optimized graph adds explicit hand IK and spine-related IK inputs.

The inspected `Rig.cpp` contains 357 `_animVars.set(...)` call sites and a large set of named variables. It also owns user animation override behavior:

- It alternates between graph clip nodes `userAnimA` and `userAnimB`, so a new clip can be loaded while the other slot is active.
- It sets loop, start/end frame and time scale on the selected clip.
- It converts supplied FPS to the graph's 30-FPS reference using `timeScale = fps / 30.0f`.
- It changes `userAnimNone`, `userAnimA` and `userAnimB` variables to drive graph transitions.
- Hand overrides use corresponding left/right A/B clip slots and state variables.

This is an important architectural finding: the graph configuration, Rig animation-variable producer, user animation override API and network animation graph form one behavioral contract. Porting only the JSON or only the node evaluator would not reproduce Overte behavior.

UVW should define its own typed input frame (for example movement intent/state, hand pose, look/gaze, foot/hand IK targets, overlay controls and user-clip selection) and a deterministic mapping layer. Do not copy the string-keyed `AnimVariantMap` contract into AvatarAsset or the pure solver layer. Keep mutable input values and transition state on AvatarInstance or a dedicated animation-runtime state object.

### 19.5 Migration recommendation

1. Preserve the current Overte host graph and resources as the behavior oracle; do not copy the 127 FBX files into UVW.
2. Keep UVW `AnimationClip` and `AnimationPlayer` as the canonical clip sampling foundation.
3. Before a graph runtime is authorized, document a typed animation-input schema and trace each supported graph variable to its actual producer, including input/movement, IK tracking and user-animation overrides.
4. If a first graph subset is later approved, start with Clip, BlendLinear, StateMachine and Overlay. Add BlendLinearMove and RandomSwitch only when locomotion/idle behavior is in scope. Treat BlendDirectional and IK node families as separate compatibility gates.
5. Define graph versioning and unsupported-node diagnostics. The two bundled local graphs are distinct fixtures; do not silently substitute the optimized graph for the default graph.
6. Validate graph outputs against the same Overte host and pinned source baseline, with sampled joint transforms and state-transition traces. Binary marker scans of FBX files do not replace a real parser/SDK evaluation.
7. Keep the existing asset licensing checkpoint (§12). No bundled FBX or graph asset is copied or approved for standalone redistribution by this audit.

### 19.6 Validation boundary

This is a source/configuration read-back and recursive JSON structure analysis. No graph loader, animation runtime, importer, asset, or test code was changed. No FBX clip was fully decoded, no graph was executed, and no build, CTest, runtime comparison or real-avatar acceptance was performed. No animation compatibility milestone is marked passed.


## 20. Animation graph input producer trace

Audit baseline: `overte-org/overte@c06508dfa2adb1db9e52350247e1a1177df3d0fe`. This section follows the §19 animation-variable contract upstream from `Rig` into the avatar host's controller-pose, locomotion and reaction producers. It is a source-level trace only.

### 20.1 Runtime update chain

The inspected host update path is:

1. `MyAvatar::update` refreshes the sensor-to-world transform before rig evaluation, then calls `_skeletonModel->simulate(deltaTime)` (MyAvatar.cpp lines 944–955).
2. `MySkeletonModel::updateRig` creates a `Rig::ControllerParameters` frame, converts controller action poses from avatar space into rig space, and fills primary/secondary controller pose arrays and enabled/estimated flags (MySkeletonModel.cpp lines 139–323).
3. The same method supplies drive input axes and reaction state, then calls `Rig::updateFromControllerParameters` (lines 324–334).
4. It separately supplies local position, local velocity, local orientation and the CharacterController state to `Rig::computeMotionAnimationState` (lines 335–343).
5. `Rig::updateFromControllerParameters` maps controller targets to head, hand and foot IK variables; `computeMotionAnimationState` maps actual movement and controller state to locomotion state variables. The animation graph is evaluated after these producers.

Read-back identities:
| File | Blob SHA | Relevant regions |
|---|---|---|
| `interface/src/avatar/MyAvatar.cpp` | `1c775517808ecc00c08bf36103a4d3e399e36c45` | 944–955; 1032–1053; 5934–5953; 2314–2406 |
| `interface/src/avatar/MySkeletonModel.cpp` | `4984c1d335634d21ac9de3ba2c22b9feb4cdf25b` | 139–323; 327–354; 358–470 |
| `libraries/animation/src/Rig.cpp` | `9e0d5ed1324a97d26ee45e9506262453b83f6d4f` | 1070–1590; 1813–2378 |
| `libraries/animation/src/Rig.h` | `6c0ab3870b0cffcf6aed80c75707a02cc08d26d1` | 45–100; 250–270 |

### 20.2 Typed producer categories and their actual upstream values

| Input category | Host-side producer | What is actually supplied to Rig | UVW interpretation |
|---|---|---|---|
| Locomotion intent | `MySkeletonModel::updateRig` reads `MyAvatar::getDriveKey(TRANSLATE_X/Z)` | `ControllerParameters::inputX/inputZ`; Rig later derives forward/back/left/right intent and momentum flags | Keep intent separate from measured velocity |
| Actual movement | `MySkeletonModel::updateRig` reads local velocity, position and orientation from `MyAvatar` | `computeMotionAnimationState` projects velocity into avatar-local forward/lateral speeds, filters them with moving averages and updates movement blend values | Feed physical/local velocity separately from input intent; don't synthesize one from the other |
| Flight/jump/air/seated | `MySkeletonModel::updateRig` converts `CharacterController::State` | Rig receives Ground, Takeoff, InAir, Hover or Seated; its state machine updates takeoff/air/fly/seated booleans and transition alpha | Use an explicit locomotion-state enum plus transition data, not a loose collection of booleans |
| Head target | Controller action `HEAD`, falling back to avatar Head orientation when no valid head action exists | Primary head pose and enabled flag; Rig chooses HMD-head vs spline IK based on whether hips are enabled | Preserve target validity and source/tracking mode; desktop head orientation is not equivalent to tracked head position |
| Hand targets | `LEFT_HAND` / `RIGHT_HAND` controller actions | Rig-space primary hand poses; IK enabled flags, target position/rotation, target type and pole-vector controls | Model each hand target with validity, transform, source and optional pole-vector metadata |
| Foot targets | `LEFT_FOOT` / `RIGHT_FOOT` controller actions | Rig-space primary foot poses; foot IK enable, position/rotation and knee pole vectors | Keep tracked feet distinct from animation-derived/default feet |
| Hips and torso | Direct HIPS/SPINE2 actions when available; otherwise `computeHipsInSensorFrame` estimates hips from pinned joint, HMD body transform or center-of-gravity model | Hips pose may be marked `Enabled \| Estimated`; when both hands are tracked, Spine2 can also be estimated | Preserve whether a target is directly tracked or inferred; don't flatten provenance |
| Secondary body tracking | Shoulder, arm, forearm, upper-leg, leg and toe-base controller actions | Secondary controller pose arrays and enabled flags | Support optional body-tracking targets without making every tracker mandatory |
| Finger tracking | `MySkeletonModel::updateFingers` walks thumb/index/middle/ring/pinky chains and samples each controller action in sensor space | Relative finger rotations are written through `Rig::setJointRotation` at controller priority; invalid samples clear the previous override | Finger tracking is a per-joint override stream, not the same data path as hand IK targets |
| Look/gaze and eyes | Head look-at target and saccade feed `EyeParameters`; eye action validity affects crossed-eye correction; script look-at can update directional graph blending | Eye joint update is separate from primary head IK; camera/script look-at uses directional blend controls | Separate gaze intent, eye tracking and head pose |
| Reactions | `MyAvatar::updateRigControllerParameters` copies trigger and enabled flags under a reaction lock | `reactionTriggers[]` and `reactionEnabledFlags[]` drive graph reactions | Use typed event/active-state channels; don't merge reactions with locomotion input |
| Script/recording overrides | `MyAvatar::setJointData/Rotation/Translation`, recording joint arrays and Rig user/hand/network animation override APIs | Priority-based joint overrides or independent animation clip slots/state machines | Keep external overrides as a distinct, priority-aware control layer |

### 20.3 Important behavioral distinctions

- **Intent is not velocity.** The host passes drive-key X/Z axes separately from local physical velocity. Rig uses the axes to choose input-direction flags, but actual velocity and moving averages determine speed blends and momentum. An avatar can therefore have no current input while still moving.
- **Tracking is not one undifferentiated pose.** Primary head/hand/hips/feet/Spine2 targets, secondary body trackers and per-finger rotations travel through different arrays and update paths. Some targets are estimated, and the estimated bit is explicit.
- **Hips estimation has product behavior.** It considers pinned hips, flying, walking, HMD crouch/lean preferences and center-of-gravity settings. It is not simply “put hips below head.” If UVW later supports comparable full-body tracking, this logic needs a separate behavior port and test fixtures.
- **Head/eye/look-at are separate channels.** A valid tracked head action can drive head IK; eye tracking influences look-at handling; script/camera look-at drives directional blending; eye joints are updated separately.
- **Finger rotations are direct joint overrides.** They are sampled along five finger chains per hand and cleared when tracker samples become invalid. They are not just a scalar hand-grasp animation variable.
- **The animation graph does not own all final pose inputs.** Script and recording joint overrides have priority-based paths outside the graph's ordinary locomotion/IK input variables.

### 20.4 UVW implementation guidance (no code authorized by this audit)

Before implementing a graph runtime, define an immutable typed input snapshot with at least:
- `LocomotionIntent` (2D input axes and source);
- `LocomotionMeasurement` (local linear/angular velocity or the exact measured quantities required by the graph);
- `CharacterMotionState` (ground/takeoff/air/hover/seated and transition state);
- `TrackedPoseTarget` (validity, transform, source, tracked/estimated provenance and optional confidence);
- separate head, hands, hips, feet, Spine2 and secondary body targets;
- per-hand/per-finger rotations and validity;
- gaze target, eye tracking and head-look intent as distinct inputs;
- reaction events/active states;
- priority-aware script, recording and user-animation overrides.

The snapshot should be built at the avatar update boundary and consumed deterministically by the animation runtime. Mutable smoothing, momentum, state-machine history, override arbitration and transition timers belong to per-instance runtime state, not the immutable AvatarAsset. UVW should not reproduce Overte's `AnimVariantMap` string-key contract as its internal API.

### 20.5 Validation boundary and remaining trace work

This trace follows the host from `MyAvatar` and `MySkeletonModel` into `Rig`. It does **not** yet trace every `controller::Action` to each hardware backend (OpenXR/SteamVR/desktop input), nor does it validate the host's pose output at runtime. It does not change source code, execute animation graphs, build Overte, or run CTest. No animation compatibility gate is passed.

The next source-level follow-up should inspect the controller action mapping/backend and the full-body tracking provider, then compare the typed source set against UVW's existing runtime state types before any implementation proposal.
