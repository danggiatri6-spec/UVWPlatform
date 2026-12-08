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

## Entity record validation

A record is valid only when:
- its entity ID is non-null;
- its revision is non-zero;
- its transform is finite, canonical, and has a normalized non-degenerate rotation and non-zero scale;
- an optional parent ID is non-null and is not the entity's own ID.

Whether the referenced parent exists, whether a hierarchy is acyclic, and whether the caller is authorized to mutate the record are world-store/authority responsibilities, not local value validation.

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

Passing the world-core unit tests proves only value-type behavior. It does not prove EntityTree host integration, world persistence, deterministic simulation, rendering, networking, or multiplayer convergence.
