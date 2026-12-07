# Skin UV Profile Model and Compatibility Classifier

**Milestone:** 1E-C5-A through C5-D4  
**Status:** Versioned source/target profile model, body-variant and coordinate-frame identity, semantic-zone validation, and fail-closed compatibility classification.

## 1. Scope

This module describes a versioned target UV layout and classifies whether a source skin can be applied directly, needs reprojection, or is unsupported.

It does not perform UV rasterization, surface mapping, anatomical registration, texture decoding, baking, padding, or seam repair.

## 2. Public API

Header: `uvw/asset/SkinUvProfile.hpp`

- `SkinUvProfile`: target UV profile identity, version, body variant, model-space coordinate frame, UV set, coordinate origin, layout fingerprint, and semantic region bindings.
- `SkinUvRegionBinding`: semantic region, Head/Body skin zone, and required/optional status.
- `SkinSourceUvDescriptor`: source profile identity, source body variant and coordinate frame, UV metadata, semantic regions, and explicit validation flags.
- `SkinUvCompatibilityClassifier`: profile/source validation and compatibility classification.

The model currently supports UV0 and UV1 because those are the UV sets represented by `MeshData`.

## 3. Body variants and profile identity

Both source and target carry an explicit `SkinBodyVariant`. An unspecified or invalid variant is rejected.

- Direct UV reuse requires exact body-variant equality in addition to matching profile ID/version, UV set, origin, fingerprint, and semantic bindings.
- Different body variants may be considered for reprojection only when the caller supplies independently validated surface correspondence.
- This does not assert that male and female UV layouts are identical. Separate versioned profiles remain the expected default unless measured assets prove otherwise.


## 4. Coordinate-frame preflight

Both source and target must declare a valid `SkinCoordinateFrame`:

- A non-empty, stable `frameId` identifying the coordinate-frame convention.
- Signed cardinal `upAxis` and `forwardAxis` directions. They must be orthogonal (different underlying X/Y/Z dimensions).
- Explicit right-handed or left-handed convention.
- A finite, strictly positive `metersPerUnit` scale.

The complete descriptor participates in direct-compatibility identity. A frame mismatch includes differences in frame identity, axis orientation, handedness, or unit scale; it prevents direct UV reuse even when profile IDs and UV fingerprints happen to match.

Reprojection across differing frames requires **both** `surfaceCorrespondenceValidated=true` and `registrationValidated=true`. The latter means the source geometry has actually been registered into the target frame, including orientation and unit conversion. These flags are caller-supplied trust boundaries: the classifier validates their presence, not the underlying registration mathematics. The current `SurfaceMapper` and closest-point query do not establish either flag.

## 5. Semantic regions and zones

The initial vocabulary contains Head, Neck, TorsoFront, TorsoBack, Pelvis, left/right upper/lower arms and hands, and left/right upper/lower legs and feet.

Current zone invariant:

- Head must be assigned to the Head zone.
- Neck may be assigned to either Head or Body; the canonical neck seam is an explicit profile-level decision.
- All other listed body regions must be assigned to Body.

Region assignments are authored metadata. The classifier does not infer them from triangles, UV islands, material names, or anatomy.

A profile may intentionally describe a partial skin package. Completeness is therefore expressed through its explicit region bindings and each binding's `required` flag, rather than imposing all 17 regions on every profile. During classification, every required target region must exist in the source with the same zone. This permits legitimate Head-only or Body-only packages while rejecting incomplete source coverage for the requested target profile.

## 6. Classification rules

### DirectUvCompatible

Returned only when source and target profile identifiers, versions, body variants, UV set indices, coordinate origins, layout fingerprints, and semantic region bindings match exactly, and source texture metadata/material semantics are declared validated.

### ReprojectionRequired

Returned only when source and target metadata are valid, texture metadata and material semantics are supported, every required target region exists in the source with the same zone, direct identity differs, and the caller explicitly supplies `surfaceCorrespondenceValidated=true`.

That flag is a trust boundary. It must only be set by a separate stage that has actually validated registration/correspondence. The current `SurfaceMapper` does not perform that work and must not set the flag merely because nearest-surface mapping returned samples.

### Unsupported

Returned for invalid metadata, invalid region-zone assignments, unsupported texture metadata, unvalidated material semantics, missing required regions, region/zone mismatches, or differing UV/body variants without validated surface correspondence.

## 7. Fingerprint contract

`layoutFingerprint` is an opaque, non-empty identifier. This module does not calculate or cryptographically verify it. The asset pipeline must define deterministic canonical serialization and a hash algorithm before production manifests are generated. A fingerprint must cover the actual UV layout and semantic-region mapping; vertex or triangle counts alone are insufficient.

## 8. Current limitations

- Source texture/material validation flags are caller-supplied; no image decoder or material parser is integrated here.
- Surface correspondence is not computed or independently verified by this classifier.
- Coordinate-frame metadata is validated, but the classifier does not calculate transforms, perform axis conversion, normalize units, or execute geometric registration.
- No texture dimension limit is enforced here; the 2048-pixel output cap belongs to texture conversion/output validation.
- No real MakeHuman, Innerscene, Blender Studio, Ara 3D Gen, or Overte asset has been accepted.
- The classifier establishes eligibility only; it does not execute reprojection.

## 9. Tests

`SkinUvProfileTests.cpp` covers profile validation, invalid Head/Body zone assignments, configurable Neck zone, exact direct reuse, body-variant mismatch, reprojection gating, missing required regions, texture/material validation flags, and coordinate-origin mismatch, invalid coordinate frames, and the registration gate for differing coordinate frames.

The test target is `uvw_skin_uv_profile_tests` in `source/avatar_asset/CMakeLists.txt`.

**Acceptance:** Build/CTest status must be taken from the branch's GitHub Actions run. No local execution is claimed.
