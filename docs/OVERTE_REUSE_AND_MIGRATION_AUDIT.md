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