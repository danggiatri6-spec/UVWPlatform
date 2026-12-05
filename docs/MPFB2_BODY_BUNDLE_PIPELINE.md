# MPFB2 male/female body bundle production

The Blender exporter produces one validated GLB per authoritative body topology.
This bundle builder packages female and male variants in one release manifest,
while keeping their topology declarations independent. It never assumes both
bodies share vertex order, topology IDs, or source-vertex counts.

## Export each body

Open each authoritative MPFB2 .blend file and select the complete body mesh.
The exporter discovers its armature and writes topology metadata:

    blender --background female.blend --python tools/export_mpfb2_glb.py -- --output release/female/body.glb --topology-id hm08 --topology-version female-1.0 --source-vertex-count 19158
    blender --background male.blend --python tools/export_mpfb2_glb.py -- --output release/male/body.glb --topology-id hm08 --topology-version male-1.0 --source-vertex-count 19158

Counts above are illustrative. Use each actual MPFB2 basemesh's authoritative raw
source vertex count. `topology-id` must exactly match the MHCLO `basemesh` token
(e.g. `hm08`); use `topology-version` to distinguish revisions/variant exports.
If female and male use different MHCLO basemesh declarations, use their respective
IDs rather than forcing a shared ID.

## Separate head and body skins

Provide one head skin and one body skin per variant. Face detail can evolve
independently, and the body atlas does not need to carry the face's pixel density.
The validator accepts PNG/JPEG and rejects a texture whose largest dimension
exceeds 2048 pixels. It records dimensions and SHA-256. All paths must remain
inside the bundle input directory.

The initial contract is two base-color images per variant, not one oversized
head-to-toe atlas. Normal and packed maps remain governed by the existing skin
package contract and are not inferred by this tool.

## Build the release manifest

Create release/body_bundle_input.json:

    {
      "format": "uvw-mpfb2-body-bundle-input-v1",
      "variants": [
        {"id":"female","display_name":"Female","glb":"female/body.glb",
         "head_skin":"female/head.png","body_skin":"female/body.png"},
        {"id":"male","display_name":"Male","glb":"male/body.glb",
         "head_skin":"male/head.png","body_skin":"male/body.png"}
      ]
    }

Run:

    python tools/build_mpfb2_body_bundle.py --input release/body_bundle_input.json

This writes release/uvw_mpfb2_body_bundle.json atomically. It validates source
topology accessors and metadata, skin/joint attributes, inverse-bind matrices,
and skin weights in both GLBs, then validates all four images and records hashes.
Missing/duplicate variants, missing files, path traversal, invalid GLBs, or
oversized textures fail the entire build; no partial manifest is emitted.

## Runtime boundary

This is a production/release index, not a runtime interchange format. The Viewer
still imports UVW-validated GLB assets and applies the existing UVW skin package.
GLB remains an import-stage artifact; runtime assets use UVW's canonical rig and
native asset model.

Structural validation does not establish visual skin quality, anatomical
correctness, morph quality, clothing fit, animation deformation, or actual
Blender ARMATURE/MASK export behavior. Those still require end-of-batch local
acceptance.

## Morph production contract

Shape Keys remain source morphs but carry UVW semantic category, stable ID,
weight range, and expression tags. The bundle validator checks morph accessor
type/count/bounds/finiteness and metadata consistency, then records morph count
per gender. Shared cross-body slider presets are separately versioned UVW
authoring data; they are not inferred merely because two shape keys have similar
names.

## Generated standalone skin package

Each gender entry also contains a ready-to-serialize `uvw-skin-override-v1`
object under `skin_package`. It binds the separately hashed HeadSkin and
BodySkin images to the source topology ID. Both UV channels default to UV0,
which is the safe MPFB2 baseline when HeadMat and BodyMat are separate material
partitions over the same MakeHuman UV layout. Set `head_tex_coord_set` or
`body_tex_coord_set` to 1 or 2 only when the exported mesh actually contains
those UV channels and the target material is authored for them.

The package uses `targetSourceTopology`, not `targetTopology`: the former
identifies the imported MPFB2 source mesh family (for example `hm08`), while
the latter remains reserved for a UVW native topology standard. This prevents
confusing an import-stage source ID with the UVW runtime topology namespace.

## Viewer launch

The V0 Viewer accepts `--skin-package` together with `--glb`. SkinPackage
texture paths are resolved relative to the package JSON file, not the process
working directory, and every referenced local image must exist before the
package is applied. This keeps a released bundle usable when launched from a
different working directory. For example:

    uvw_v0_viewer.exe --glb "release/female/body.glb" --skin-package "release/uvw_skin_female_base.json"

The skin package's source-topology binding is checked against the imported GLB
mesh before the runtime appearance override is accepted.

The bundle command also writes two standalone package files beside the input
manifest: `uvw_skin_female_base.json` and `uvw_skin_male_base.json`. The
bundle manifest records each filename in `skin_package_file`. Keep skin
images, GLBs, sidecars, and the bundle manifest together in one release folder;
the Viewer resolves each package's relative texture paths from that folder.

Skin packages also record `targetSourceTopologyVersion`. The runtime checks
both source topology ID and version against every mesh used by the HeadSkin and
BodySkin material slots, so a package cannot silently cross an incompatible
revision that happens to reuse the same topology family ID.

The manifest distinguishes `morph_target_bindings` (primitive-level target
bindings, which may repeat across material-split primitives) from
`semantic_morph_sliders` (unique UVW morph IDs exposed as one slider each). It
also emits `shared_morph_sliders`: IDs present in both genders with identical
name, category, default/min/max range and expression tags. To expose one creator
slider for both bodies, author the same explicit `uvw_morph_id` and identical
semantic metadata on both Shape Keys. Gender-only morphs remain variant-local;
similar names are never guessed to be equivalent.

Before writing packages, the bundle validator requires exactly one HeadMat and
one BodyMat material role per GLB and verifies every primitive using each role
contains the requested TEXCOORD channel with POSITION-matched count.
