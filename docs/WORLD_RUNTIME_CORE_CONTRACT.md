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

## Deliberately not frozen in this slice

- ECS/component storage and ownership;
- chunk dimensions, chunk addressing, and streaming policy;
- tick rate, wall-clock accumulator, pause and catch-up behavior;
- tick phase ordering and deterministic system scheduling;
- snapshot/binary serialization layout, compression, and migration policy;
- spatial index implementation and AOI policy;
- physics backend and origin-rebasing policy.

These decisions require the playable vertical slice and Overte host integration evidence. This slice does not create a replacement ECS or spatial tree.

## Acceptance boundary

Passing the world-core unit tests proves only value-type and in-memory store behavior. It does not prove EntityTree host integration, world persistence, deterministic simulation, rendering, networking, or multiplayer convergence.
