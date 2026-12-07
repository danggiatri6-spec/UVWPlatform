# Milestone 1E-C1 — Fail-Closed Skin Material Semantics

**Status:** Implemented; Ubuntu Debug and Release CI passed. Native Windows/MSVC and real-asset validation remain outstanding.

## Context

The standard-avatar audit identifies material semantic roles as the mechanism that separates skin from eyes, teeth, hair, clothing, and other materials. The current runtime already has `MaterialSemanticRole` and `SkinZone`, but the previous implementation accepted `Generic` materials as skin targets. That permissive fallback made a missing importer classification indistinguishable from a valid skin material.

## Runtime contract

Skin overrides are now fail-closed:

| SkinZone | Allowed MaterialSemanticRole |
|---|---|
| `Head` | `HeadSkin` only |
| `Body` | `BodySkin` only |
| `FullBody` | `HeadSkin` or `BodySkin` |
| `Custom` | `HeadSkin` or `BodySkin` |

All other roles, including `Generic`, `Eyes`, `Teeth`, `Hair`, `Clothing`, and `Accessory`, are rejected as skin override targets. A missing semantic tag therefore cannot silently permit a skin texture to overwrite a non-skin material.

The check is performed before the override is inserted into per-instance state. Rejected requests leave existing overrides unchanged.

## Tests added or adjusted

- Runtime fixture materials are explicitly tagged `HeadSkin` and `BodySkin`.
- A `Generic` material is rejected as a Head skin target.
- A `BodySkin` material is rejected for the Head zone.
- A `HeadSkin` material is rejected for the Body zone.
- Existing positive Head/Body override tests and the Teeth rejection test remain in place.

## Integration implications

- Importers must classify skin material slots before a runtime skin package can be applied.
- Unknown or unclassified materials remain safe by default; they must not be guessed to be skin from their names.
- This change does not perform anatomical registration, UV conversion, image decoding, texture loading, or rendering.
- Existing AvatarAsset data with Generic skin materials must be migrated or explicitly classified by its importer/asset author.

## Validation

- GitHub Actions run [47742401431](https://github.com/danggiatri6-spec/uvw/actions/runs/47742401431) completed successfully.
- Both `Debug / Ubuntu` and `Release / Ubuntu` completed Configure, Build, and Test successfully.
- Native Windows/MSVC validation remains outstanding.
- Real male/female production asset tests remain outstanding; see [Milestone 1E-C2](MILESTONE_1E_C2_ARA3DGEN_IMPORT_ACCEPTANCE.md).
