# InRealm Ecosystem Asset Ingestion & Runtime Bridge — v1

**Status:** Architecture contract supplement; future integration requirements, not an implemented connector.  
**Baseline:** feature/platform-world-runtime-core.

## 1. Purpose

UVW must be able to **natively receive and run eligible assets accumulated by the InRealm Creator and commerce ecosystem**. This is more than opening a GLB file: portability includes stable asset identity, immutable versions, provenance, dependencies, platform builds, compatibility metadata and verifiable usage rights.

InRealm and UVW remain independent repositories and independently operable platforms:

- **InRealm** owns its Creator catalog, source projects, product listings, creator ownership records, InRealm offers/orders and InRealm-issued license records.
- **UVW** owns its engine/runtime, world execution, Avatar/runtime behavior, UVW world state, UVW-native asset catalog and UVW-specific policy.
- The bridge is a versioned interoperability contract. It is not a shared database and does not make either platform a runtime dependency of the other.

## 2. What UVW should be able to receive

Eligible InRealm ecosystem assets may include:
- environment/world Scenes, terrain and environment components;
- buildings and houses;
- furniture, decor and placeable objects;
- interactive devices and declarative behavior packages;
- Avatar body/appearance assets, clothing, hair and accessories;
- animation, pose and interaction definitions;
- dependency bundles and metadata required to reconstruct a published product.

Not every asset is automatically portable. A build is eligible only when the rights holder's license covers UVW and technical dependencies can be validated. SL-only assets, unlicensed third-party content, platform-restricted scripts and unsupported behavior must be excluded or replaced by a rights-cleared compatible build.

## 3. Stable identity and version model

Every logical Creator product should have a stable **Universal Asset ID** independent of a particular runtime build. UVW stores this as an external ecosystem reference and maps it to UVW-native immutable asset/build IDs.

    Universal Asset ID
      └── Creator Source Version
            ├── InRealm Build / Scene Package
            ├── SL Compatible Build (if licensed and supported)
            └── UVW Native Build
                  └── UVW Asset / Package Version

Required exchange-manifest fields:
- universal_asset_id
- source_platform and source_product_id
- source_version (immutable)
- build_platform = uvw
- build_id and build_version
- manifest_schema_version
- content digest (SHA-256 or a later explicitly versioned algorithm)
- dependency identifiers and exact versions/digests
- creator/provenance reference
- declared runtime capabilities and compatibility range
- license/entitlement reference (not a client-trusted boolean)

A new Creator release does not mutate an existing UVW build. UVW may import a newer build as a new immutable version and apply an explicit upgrade/migration policy to deployments.

## 4. Format and runtime boundaries

- glTF 2.0 / GLB is an interchange format for supported geometry, materials, skeletons and animation; it is not the complete UVW world, game, rights or behavior format.
- UVW retains ownership of native package contracts: .uvww for world/scene packages, .uvwa for Avatar packages and .uvwg for game packages, subject to repository versioned specifications.
- InRealm Scene Package remains an InRealm-native delivery format. UVW must not depend on its private storage layout or InRealm database schema.
- A Creator source project may produce multiple platform builds. A common source does not guarantee identical rendering, physics, animation or interaction semantics.
- Build adapters must explicitly map coordinate systems, material semantics, collision, LOD, skeleton/retargeting, animation, interaction capabilities and asset dependencies.
- Unknown required capabilities cause import rejection or a clearly marked unsupported state; silently dropping security-relevant behavior is not allowed.

## 5. Rights and entitlement verification

Asset bytes and the right to use them are separate concerns.

InRealm is the issuer/source of truth for InRealm-originated Creator and commerce records. UVW must not infer UVW rights merely because a user can download an InRealm package or owns an InRealm account.

A future bridge should support either:
1. a short-lived, signed entitlement assertion/capability scoped to user, Universal Asset ID, exact immutable version/build, allowed platform/use scope and expiry; or
2. an authenticated online entitlement-introspection API with bounded caching and explicit revocation behavior.

Assertions must be issuer-validated, audience-bound to UVW, replay-resistant where applicable and fail closed on invalid signature, expiry, scope mismatch or unavailable mandatory revocation check. Download grants must bind exact package/build digests and declared paths. Never forward an InRealm bearer session token to UVW asset origins or treat client-provided creator IDs, purchase flags or license booleans as proof.

A license is portable only when its explicit terms permit UVW. An InRealm-only license remains InRealm-only. Existing SL assets and third-party dependencies require separate rights review; no bulk automatic migration is permitted.

## 6. Import, validation and UVW-native publication flow

1. A Creator or authorized InRealm operator selects an asset/version and requests a UVW build/export.
2. InRealm verifies creator authority, asset lifecycle and whether the license permits UVW publication/use.
3. The bridge returns a versioned manifest, exact build digest, dependency closure and scoped download/entitlement capability.
4. UVW validates schema, signatures/claims, digests, dependency graph, archive safety, file paths, size/resource budgets and declared runtime capabilities.
5. UVW imports supported content into its own asset/package storage and creates an immutable UVW-native build record linked to the Universal Asset ID.
6. UVW runtime loads the UVW-native build; it does not fetch arbitrary InRealm URLs during every frame.
7. UVW checks the required entitlement at world deployment/entry and at the policy-defined renewal/revocation boundary.
8. A new source/build version is imported separately; existing deployments are upgraded only through an explicit migration/upgrade action.

Importing bytes does not automatically grant permission to publish publicly, redistribute, modify or sublicense them. Each capability must be covered by the license and UVW policy.

## 7. Architecture placement in UVW

Keep the bridge outside core Avatar and per-frame World Runtime code. Proposed logical placement:

- source/asset_ecosystem/: Universal Asset ID, provenance, external version references, import records and capability metadata;
- integrations/inrealm/: HTTP/API adapter, signed claim verification, manifest translation and scoped download client;
- UVW-native package/import modules: validate and convert supported payloads into .uvww, .uvwa or .uvwg as appropriate;
- Global Platform Services: UVW-local asset catalog references and entitlement decision integration;
- World Runtime: consumes already validated UVW-native assets and receives only required permissions/capabilities.

These are proposed seams, not claims that these directories or modules already exist. Reuse existing avatar_asset, avatar_import, world_core and Overte adapters where appropriate; do not create a parallel asset system before auditing existing types and package formats.

The InRealm adapter must remain optional. UVW must still be able to register, import, author, store and run native assets when InRealm is offline or unavailable.

## 8. Data ownership and migration guarantees

| Data | Authority |
|---|---|
| Creator source project and original product identity | InRealm / rights holder |
| InRealm listings, orders, subscriptions and InRealm license records | InRealm |
| UVW import record and UVW-native build | UVW |
| UVW world deployment and runtime state | UVW |
| UVW user identity and UVW-specific access policy | UVW |
| Cross-platform identity/account link | Explicit verified mapping; never assumed from matching email |

A user may link accounts, but the link must be explicit, revocable and auditable. A product entitlement can be mapped to a UVW user only through a verified subject mapping and a license that covers UVW. Do not merge user tables or assume identical user IDs across platforms.

The migration contract preserves Creator attribution, source lineage, immutable version history, license scope and revocation/expiry semantics. If an asset cannot be migrated due to rights or technical incompatibility, retain the reference and explain the blocker rather than silently substituting another asset.

## 9. Incremental implementation plan

1. Audit current UVW asset/package schemas and importer before adding new types.
2. Define a versioned Universal Asset exchange manifest and test fixtures.
3. Add external asset/version references and provenance without changing current native package formats.
4. Implement offline manifest/digest/dependency validation and a local fixture importer.
5. Add the InRealm adapter and signed entitlement/download contract after both repositories agree on schemas and key rotation/revocation rules.
6. Complete one end-to-end import of a rights-cleared InRealm house/furniture asset and one Scene into a UVW-native package.
7. Verify UVW can load and persist those assets with InRealm unavailable after import, while enforcing the chosen license check at deployment/entry.

Do not claim ecosystem migration is complete until end-to-end import, runtime load, rights validation, version upgrade and revocation paths are tested.

## 10. Non-goals

- No shared InRealm/UVW database.
- No InRealm dependency in UVW core runtime or mandatory login dependency.
- No automatic migration of all purchases or SL assets.
- No assumption that glTF alone represents a complete Scene or interactive product.
- No immediate global marketplace or cross-platform payment settlement.
- No parallel asset registry before auditing existing UVW asset modules.
