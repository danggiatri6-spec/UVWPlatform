# World Runtime Core Contract — Initial Slice

Status: implementation baseline / intentionally incomplete  
Branch: `feature/world-core-entity-tick-contract`

## Purpose

This document records the first engine-independent data contracts for the playable-world runtime. The same value types are intended to be usable by a local Viewer host and a headless Region host.

## Implemented value types

- `WorldEntityId`: stable 128-bit value identity. Allocation, authority, and replication policy are outside this type.
- `WorldPosition`: signed 64-bit cell coordinates plus double-precision local offsets. Cell size is currently 256 metres; canonical offsets are in [-128, 128).
- `WorldTransform`: world position, double-precision quaternion rotation, and scale.
- `WorldTick`: monotonically ordered simulation-step identifier. It does not read a wall clock or decide scheduling/catch-up policy.
- `WorldEntityRecord`: minimal entity identity, optional parent identity, transform, and non-zero revision.
- `WorldEntityStore`: thread-safe in-memory CRUD store with optimistic revision checks, parent-reference validation, cycle prevention, and deterministic ID-ordered snapshots.
- `WorldRuntime`: synchronized owner of the logical tick and entity store, exposing entity lifecycle operations, typed command application, and single-step tick advancement.
- `WorldCommand`: typed in-process create/update/delete intent; command application returns the operation status and tick observed at its linearization point.
- `WorldSystem`: a minimal snapshot-in/command-out interface. A system reads a const `WorldSnapshot` and returns commands for its host to apply; it has no mutable `WorldRuntime` reference.
- `WorldSnapshot`: value snapshot containing one tick and the corresponding ID-ordered entity records.
- `uvw_world_core_headless`: standalone executable smoke path that creates an entity, updates its transform, advances one logical tick, and verifies the resulting snapshot without starting a Viewer.

## Entity record validation

A record is valid only when:
- its entity ID is non-null;
- its revision is non-zero;
- its transform is finite, canonical, and has a normalized non-degenerate rotation and non-zero scale;
- an optional parent ID is non-null and is not the entity's own ID.

## WorldEntityStore behavior

- New records must start at revision 1.
- The store owns revision increments. Updates must supply the current revision both in the record and as the expected revision.
- Updates fail on stale revisions; they never silently overwrite a newer record.
- A parent must already exist before a child can be created or reparented.
- Reparenting cannot introduce a cycle.
- A record with children cannot be erased. Children must be explicitly removed or reparented first.
- `snapshot()` returns records in stable `WorldEntityId` order.
- Reads use shared locking; writes use exclusive locking.

The store is process-local and in-memory. It does not define durable identity allocation, database transactions, cross-process concurrency, authorization, or distributed conflict resolution.

## WorldRuntime and WorldSnapshot behavior

- `WorldRuntime` serializes entity mutations, tick advancement, and snapshot capture behind one runtime mutex.
- `advanceTick()` advances exactly one logical tick and returns no value rather than wrapping at `uint64_t` exhaustion.
- `snapshot()` captures the tick and entity records while holding the same runtime lock, so callers receive a coherent process-local view.
- `apply(command)` serializes one typed entity command with tick advancement and snapshot capture; its result reports the logical tick observed while applying the command.
- A `WorldSystem` invocation is not performed by `WorldRuntime`. The host obtains a snapshot, invokes whichever systems it chooses, and decides when/how to apply their returned commands. This establishes a dependency boundary only; it does not define system order, scheduling, parallel execution, conflict retry, or command batching.
- Commands are in-process API values only. Authentication, authorization, durable command IDs, retry idempotency, transport framing, and cross-node ordering are not defined here.
- Snapshot entity records retain the store's stable `WorldEntityId` ordering.
- `WorldSnapshot` is a value object, immutable by convention after publication; it is not a network or persistence wire format.
- This runtime does not schedule wall-clock frames, execute systems, own physics, or provide cross-process consistency.

## Deliberately not frozen in this slice

- ECS/component storage and ownership;
- chunk dimensions, chunk addressing, and streaming policy;
- tick rate, wall-clock accumulator, pause and catch-up behavior;
- tick phase ordering, system registration, deterministic scheduling, and parallel execution;
- snapshot/binary serialization layout, compression, and migration policy;
- spatial index implementation and AOI policy;
- physics backend and origin-rebasing policy.

These decisions require the playable vertical slice and Overte host integration evidence. This slice does not create a replacement ECS or spatial tree.

## Overte EntityTree projection boundary

The Qt-free projection planner lives in `integrations/overte/OverteEntityTreeProjectionPlanner`. It converts one `WorldSnapshot` plus host-supplied Overte entity metadata and the last successfully applied descriptors into a deterministic incremental plan tagged with the source tick.

- The plan upserts only new or changed descriptors in stable ID order and removes only previously applied IDs no longer present.
- The planner does not mutate `WorldRuntime`, access `EntityTree`, or include Qt types.
- Invalid records, duplicate snapshot IDs, missing/invalid metadata, invalid previous projection state, and unsupported entity-type changes fail the whole plan and produce diagnostics; no partial operation list is returned.
- Entity type is immutable for an existing managed EntityTree item in this adapter version. A type change requires a separately designed remove/recreate transition and is rejected here.
- Parent-child projection is explicitly unsupported by this first descriptor. A parented record fails closed rather than being flattened into a root entity.
- The planner compares entity ID, type, world transform, and base dimensions against the last successfully applied descriptors. It is an in-memory incremental planner, not a durable ownership registry, EntityTree transaction, or retry mechanism.
- `OverteEntityTreeAdapter` captures its owner thread at construction and rejects lifecycle operations and managed-count reads from other threads.
- The `OverteEntityTreeWriter` interface keeps the executor independent of Qt. The executor rejects wrong-thread/stale-tick plans, validates the complete operation list before mutation, and updates applied-descriptor state after each successful operation. On a partial failure, it preserves the successful prefix without advancing the last fully applied tick; the host must take a fresh snapshot and re-plan before retrying.

Standalone planner and executor tests validate ordering, unchanged-descriptor suppression, changed-descriptor upserts, safe stale-owned deletion selection, unsupported hierarchy rejection, metadata validation, duplicate detection, wrong-thread/stale-tick rejection, and partial-failure retry state. The mock-writer tests do not compile the Qt-backed EntityTree adapter or prove a live Overte host integration.

## Acceptance boundary

The standalone `uvw_world_core_headless` executable is built independently of the Viewer and is also registered as a CTest smoke test when tests are enabled. Its successful run proves only that this small in-process lifecycle path executes headlessly; it does not establish a deployable Region Server or server-authoritative simulation.

The world-system contract test proves that a system can derive a deferred update command from a const snapshot and that the runtime remains unchanged until the host explicitly applies that command. It does not prove a scheduler or deterministic multi-system execution.

Passing the world-core unit tests proves only value-type, in-memory store, tick advancement, and process-local snapshot behavior. The standalone projection-planner tests prove only deterministic Qt-free planning. Neither proves EntityTree host integration, world persistence, deterministic simulation, rendering, networking, or multiplayer convergence.
