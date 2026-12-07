# Skin UV Profile Model and Compatibility Classifier

**Milestone:** 1E-C5-A through C5-C  
**Status:** Initial data model and fail-closed classifier implementation.

## 1. Scope

This module introduces the metadata model used to describe a versioned target UV layout and classify whether a source skin can be applied directly, needs reprojection, or is unsupported.

It does not perform UV rasterization, surface mapping, anatomical registration, texture decoding, baking, padding, or seam repair.

## 2. Public API

Header: `uvw/asset/SkinUvProfile.hpp`

- `SkinUvProfile`: target UV profile identity, version, body variant, UV set, coordinate origin, layout fingerprint, and semantic region bindings.
- `SkinUvRegionBinding`: semantic region, Head/Body skin zone, and required/optional status.
- `SkinSourceUvDescriptor`: source profile metadata plus explicit validation flags for texture metadata, material semantics, and independently validated surface correspondence.
- `SkinUvCompatibilityClassifier`: profile/source validation and compatibility classification.

The model currently supports UV0 and UV1 because those are the UV sets represented by `MeshData`.

## 3. Classification rules

### DirectUvCompatible

Returned only when:

- source and target profile identifiers and versions match;
- UV set index and coordinate origin match;
- layout fingerprints match;
- semantic region bindings match exactly;
- source texture metadata is declared supported;
- source material semantics are declared validated.

### ReprojectionRequired

Returned only when:

- source and target metadata are valid;
- source texture metadata and material semantics are supported;
- every required target semantic region exists in the source with the same skin zone;
- direct UV identity does not match;
- the caller explicitly supplies `surfaceCorrespondenceValidated=true`.

That flag is a trust boundary. It must only be set by a separate stage that has actually validated registration/correspondence. The current `SurfaceMapper` does not perform that work and must not set the flag merely because nearest-surface mapping returned samples.

### Unsupported

Returned for invalid metadata, unsupported texture metadata, unvalidated material semantics, missing required regions, region/zone mismatches, or differing UV layouts without validated surface correspondence.

## 4. Semantic regions

The initial enum covers:

- Head and Neck;
- TorsoFront, TorsoBack, Pelvis;
- left/right upper arm, lower arm, and hand;
- left/right upper leg, lower leg, and foot.

Each binding assigns the region to either the Head or Body skin zone. The classifier validates uniqueness and enum values, but it does not infer region membership from mesh triangles, UV islands, material names, or anatomical geometry. Region assignment remains authored metadata.

## 5. Fingerprint contract

`layoutFingerprint` is an opaque, non-empty identifier for the UV layout. The current module does not calculate or cryptographically verify it. The asset pipeline must define a deterministic canonical serialization and hash algorithm before production manifests are generated. A fingerprint must cover the actual UV layout and the semantic-region mapping that direct reuse relies on; vertex count or triangle count alone is insufficient.

## 6. Current limitations

- The source descriptor's validation flags are supplied by the caller; no image decoder or material parser is integrated here.
- No automatic surface correspondence is computed.
- No coordinate-frame or unit-scale validation is implemented in this classifier.
- No texture dimension limit is enforced here; the 2048-pixel output cap belongs to the texture conversion/output validation stage.
- No real MakeHuman, Innerscene, Blender Studio, Ara 3D Gen, or Overte asset has been accepted by this module.
- The classifier establishes eligibility only; it does not execute reprojection.

## 7. Tests

`SkinUvProfileTests.cpp` covers:

- valid and invalid profile metadata;
- duplicate semantic regions;
- direct reuse for exact versioned UV identity;
- rejection of different UV layouts without validated correspondence;
- reprojection eligibility with validated correspondence;
- missing required regions;
- region/zone mismatch;
- unsupported texture metadata and unvalidated material semantics;
- coordinate-origin mismatch.

The test target is registered as `uvw_skin_uv_profile_tests` in `source/avatar_asset/CMakeLists.txt`.

**Acceptance:** Code and test sources are added. Build/CTest status must be taken from the branch's GitHub Actions run; this document does not claim local execution.
