# UVW Platform Engineering Direction

Date: 2026-12-06
Baseline branch: `feature/platform-world-runtime-core`

## 1. Product objective

UVW is a persistent, globally connected virtual-world and UGC game platform. It is not an avatar authoring product, a clothing tool, or a renderer demo.

The product has three mutually dependent pillars:

1. **Virtual World Viewer** — enter persistent worlds, move, explore, interact, socialize, communicate, and launch user-created games.
2. **Universal Game Studio** — create worlds and games against the exact same runtime, data model, physics, and gameplay APIs used by the Viewer.
3. **Platform Services** — identity, world/game discovery, asset delivery, regional authority, social presence, voice signaling, instance scheduling, permissions, and audit.

Avatar is a first-class platform capability, but it is one entity type and one social identity representation inside the larger world runtime.

## 2. Current implementation reality

The current source tree is still strongly concentrated in Avatar foundations:

- Implemented source modules include `avatar_core`, `avatar_asset`, `avatar_runtime`, `avatar_import`, `avatar_inspector`, `avatar_render_bridge`, the Overte pose integration, and a Windows-only `v0_viewer` prototype.
- `AvatarRenderBridge` is an engine-independent bridge from AvatarInstance to an abstract backend. It is not a complete platform renderer and does not constitute an Overte renderer integration by itself.
- `v0_viewer` is a Windows/OpenGL Avatar diagnostic tool, not the product Viewer. The Overte host-side integration adapters exist in source, but the pinned Overte patches, adapter build, Scene lifecycle, and actual rendered output still require host-side verification.
- The source workspace does not yet contain the platform's world ECS, large-world spatial index, Jolt world physics, client/server replication, authoritative region runtime, spatial voice service, game sandbox, world/game directory, global identity, or instance scheduler. Before implementing a replacement ECS/spatial index, audit Overte EntityTree/Octree and define a narrow UVW adapter so we do not duplicate mature kernel systems.
- The Avatar foundation is useful infrastructure; it must now be integrated into a platform vertical slice instead of expanding indefinitely in isolation.

The older implementation gap matrix was written against an earlier `main` commit. Audit claims must be refreshed against the current branch before being used as current status.

## 3. What mature projects teach us

### 3.1 Overte: separate domain coordination from specialized real-time workers

Overte separates the user-facing Interface, Domain Server, Global Services, and Assignment Clients. Assignment workers have focused responsibilities such as entity state, avatar presence, audio mixing, assets, and script execution. The entity server maintains world entities and distributes changes; the avatar mixer handles avatar presence and high-frequency avatar data; audio mixers handle spatial audio.

UVW should borrow the separation of responsibilities and independently scalable workers, not reproduce Overte's Qt/V8 and legacy packet architecture.

Primary source references:
- https://docs.overte.org/en/latest/explore/get-started/architecture.html
- https://github.com/overte-org/overte/tree/master/assignment-client/src/entities
- https://github.com/overte-org/overte/tree/master/assignment-client/src/avatars
- https://github.com/overte-org/overte/tree/master/assignment-client/src/audio
- https://github.com/overte-org/overte/tree/master/domain-server

### 3.2 OpenSimulator: region simulation and service connectors

OpenSimulator treats a region Scene as the central simulation context. Region modules subscribe to region events; connectors hide whether a grid service is local in standalone mode or remote in grid mode. Entity transfer is an explicit state machine rather than a blind client teleport.

UVW should borrow:
- a well-defined region simulation boundary;
- replaceable service interfaces/connectors;
- explicit region-crossing/teleport handoff and rollback;
- persistent scene state separated from client transport.

Do not reproduce the tightly coupled legacy LLUDP/LLSD protocol or the historical Scene object model.

Primary source references:
- https://opensimulator.dev/wiki/Codebase_overview
- https://opensimulator.dev/wiki/RegionModules
- https://opensimulator.dev/wiki/Overview_of_How_Regions_Work
- https://github.com/opensim/opensim/tree/master/OpenSim/Region/Framework/Scenes
- https://github.com/opensim/opensim/tree/master/OpenSim/Region/CoreModules/Framework/EntityTransfer
- https://github.com/opensim/opensim/tree/master/OpenSim/Region/CoreModules/ServiceConnectorsOut

### 3.3 Godot: transport abstraction and server-authoritative gameplay

Godot separates the multiplayer peer/transport from the higher-level replication API and explicitly warns that multiplayer-critical state must remain server authoritative. Client-reported positions, cooldowns, inventory, and outcomes must be validated.

UVW should preserve a transport-neutral session/replication contract and keep authoritative simulation decisions on the server. Godot's multiplayer documentation is a design reference, not a reason to embed Godot into UVW.

Reference:
- https://docs.godotengine.org/en/stable/tutorials/networking/high_level_multiplayer.html

## 4. UVW platform architecture boundaries

Keep the following boundaries explicit:

| Boundary | Owns | Must not own |
|---|---|---|
| Client / Viewer | input, camera, local prediction, interpolation, rendering, UI | authoritative persistent world state |
| World Runtime | entities, transforms, components, spatial queries, deterministic tick interfaces | network sockets, account database, GPU resources |
| Region Authority | authoritative simulation, permissions, interest management, persistence, region handoff | rendering and client-only presentation |
| Realtime Gateways / Workers | session transport, avatar replication, spatial voice, optional specialized workloads | canonical persistent world ownership |
| Global Platform Services | identity, world/game catalog, asset metadata, entitlements, scheduling, audit | per-frame simulation |
| Game Instance | isolated game logic, game-specific state, restricted Game API | direct access to platform internals or arbitrary host filesystem/network |

A single process may host multiple logical services in the early prototype. Logical boundaries should exist before physical microservice decomposition.

### Initial deployment and future jurisdiction boundaries

- The first release does **not** implement decentralized land ownership, user-hosted region servers, or a peer-to-peer world authority model. UVW operates the initial world and simulation authority centrally.
- Keep service-provider and region-authority interfaces replaceable so future deployments can attach approved external/regional operators where policy requires it.
- Jurisdiction policy, moderation authority, data residency, and audit permissions must be enforceable at the platform/region boundary; they must not be hard-coded into the rendering client.
- This is a future extensibility requirement, not a reason to build a global federation or microservice fleet before the first playable world exists.


## 5. The next product milestone: one playable networked world

Do not start by building a global microservice fleet. Build one complete vertical slice that proves the platform's essential loop.

### Milestone P0 — local playable world

- Use the existing Overte Interface/renderer as the first product Viewer host while UVW world/platform layers are integrated; retain the current V0 viewer only as a diagnostic tool. Do not create a second full SDL3 viewer in parallel.
- Keep SDL3 + Vulkan/RHI as a separately scoped migration/benchmark spike. ADR-003 remains unresolved until the minimum rendering prototype and the Overte-hosted path are compared on the same Avatar/world workload.
- Camera, character controller, collision, and a small test world.
- World entity/component model with stable IDs and large-world coordinate contract.
- AvatarInstance integrated as the player entity's presentation/animation component.
- Save/load of a small world package.
- Acceptance: a user launches the Viewer, enters a world, walks, collides with geometry, interacts with an object, exits and reloads with world state preserved.

### Milestone P1 — two clients, one authoritative region

- Headless region server using the same World Runtime data model.
- Session handshake and authenticated player identity (development identity provider is acceptable initially).
- Server-authoritative player movement intent, validation, and state snapshots.
- Client-side prediction for the local player and interpolation for remote players.
- Interest management based on spatial proximity/visibility; delta replication, entity create/update/delete, sequence numbers, timestamps, and reconnect snapshot.
- Acceptance: two independent clients join one region, see each other move, interact with a shared object, and converge to server state after latency/loss simulation.

### Milestone P2 — persistent world and social presence

- Durable world snapshots and incremental persistence.
- World directory / region discovery.
- Presence, friends, text chat, and spatial voice signaling.
- Region handoff/teleport state machine with destination reservation, transfer token, acknowledgement, timeout, and rollback.
- Acceptance: users discover and enter a world, communicate, cross a region boundary without losing identity/avatar/inventory, and return after reconnect.

### Milestone P3 — UGC game instances

- Luau sandbox behind a stable Game API and capability permissions.
- Per-instance CPU/memory/time budgets and watchdog.
- Separate game-instance state from persistent main-world state.
- Studio project/package format and local multiplayer test harness.
- Acceptance: creator publishes a small interactive game; scheduler launches an isolated instance; clients join; a deliberately faulty script is terminated without affecting the region.

### Milestone P4 — global scale and XR

- Region placement, regional operators, global directory, asset CAS/CDN, capacity/health scheduling, audit/abuse handling.
- Multiple region workers and cross-region handoff.
- OpenXR remains an optional client adapter sharing the same world/runtime simulation.

## 6. Core implementation order

1. Refresh the implementation gap matrix against this branch and make it the current status source.
2. Freeze a minimal World Runtime contract: EntityId, WorldPosition (64-bit cell + local offset), Transform, component ownership, tick phases, spatial query contract, and serialization versioning.
3. Implement the headless world runtime and tests before adding a complex renderer.
4. Integrate Jolt through a physics adapter; keep world coordinates and physics-origin rebasing explicit.
5. Integrate the playable desktop Viewer through the Overte host and build a headless region host around the same world runtime; evaluate SDL3/RHI as a migration only after comparative measurements.
6. Add replication and two-client acceptance before expanding social/UGC features.
7. Resume Avatar-specific work only where required by the playable vertical slice (real rendering, locomotion/animation, appearance, voice-driven face).

## 6.1 Overte kernel reuse decisions (2026-12-06)

The fixed-revision source audit is recorded in [OVERTE_KERNEL_REUSE_AUDIT_2026-12-06.md](OVERTE_KERNEL_REUSE_AUDIT_2026-12-06.md). The decisions below supersede any older suggestion to immediately build a parallel ECS, spatial index, Jolt physics layer, or full SDL3 Viewer:

- Reuse Overte Interface/Renderer/Scene as the first product Viewer host.
- Reuse EntityTree/Octree for existing Overte scene content and local spatial queries behind a UVW adapter. Keep UVW WorldPosition as the large-world contract; convert to region-local float coordinates at the host boundary.
- The first boundary primitives now exist in `integrations/overte`: bounded `WorldPosition ↔ glm::vec3` conversion and deterministic `WorldEntityId ↔ RFC 4122 UUID bytes` mapping. These are unit-testable adapters, not yet live EntityTree integration.
- Reuse AvatarManager/AvatarMixer for Avatar presence and pose distribution in the first integration. Do not use AvatarData as authoritative gameplay state.
- Treat EntityServer's simulation-owner lease/priority mechanism as legacy entity simulation arbitration, not server-exclusive gameplay authority. UVW Region Authority must own authoritative player movement and game state.
- Evaluate the existing Bullet character controller before choosing Jolt. The Interface controller is client-side; its server/headless authority and fixed-step behavior are not yet proven.
- Borrow Domain/Assignment worker separation, but keep UVW identity, world/game catalog, region authority, UGC sandbox, permissions, and governance behind UVW-owned interfaces.
- Do not build a replacement ECS or duplicate spatial index until the playable slice proves the exact capability missing from the Overte host.

## 7. Non-goals for the immediate milestone

- No more standalone clothing-fitting algorithm research as the primary workstream.
- No global microservice decomposition before a working single-region server.
- No full Studio UI before the Viewer/world runtime can run.
- No OpenXR-first development; desktop PC must remain fully usable without a headset.
- No claims of network, renderer, persistence, or visual acceptance based solely on unit tests for isolated data structures.

## 8. Acceptance discipline

Every milestone must distinguish:
- compiled;
- unit-tested;
- integration-tested;
- launched as a process;
- visually verified;
- multi-client/network verified;
- persisted/restarted verified.

A successful C++ unit test suite is necessary but does not prove a playable virtual world.
