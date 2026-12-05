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

Provide one or more skin variants per gender. Every skin has a separate head
image and body image, so face detail can evolve independently and the body atlas
does not need to carry the face's pixel density.
The validator accepts PNG/JPEG and rejects a texture whose largest dimension
exceeds 2048 pixels. It records dimensions and SHA-256. All paths must remain
inside the bundle input directory.

The contract is two base-color images per skin variant, not one oversized
head-to-toe atlas. A gender may publish many independent skin variants. Normal and packed maps remain governed by the existing skin
package contract and are not inferred by this tool.

## Build the release manifest

Create release/body_bundle_input.json:

    {
      "format": "uvw-mpfb2-body-bundle-input-v1",
      "variants": [
        {"id":"female","display_name":"Female","glb":"female/body.glb",
         "skins":[
           {"id":"base","display_name":"Base","head_skin":"female/skins/base/head.png",
            "body_skin":"female/skins/base/body.png"},
           {"id":"warm","display_name":"Warm","head_skin":"female/skins/warm/head.png",
            "body_skin":"female/skins/warm/body.png"}]},
        {"id":"male","display_name":"Male","glb":"male/body.glb",
         "skins":[
           {"id":"base","display_name":"Base","head_skin":"male/skins/base/head.png",
            "body_skin":"male/skins/base/body.png"}]}
      ]
    }

Run:

    python tools/build_mpfb2_body_bundle.py --input release/body_bundle_input.json

This writes release/uvw_mpfb2_body_bundle.json atomically and creates one
standalone SkinPackage JSON for every skin entry. It validates source-topology
accessors and metadata, skin/joint attributes, inverse-bind matrices, and skin
weights in both GLBs, then checks each head/body image's PNG/JPEG signature and dimensions and records hashes. Actual pixel decoding and GPU upload are verified by the Viewer before a skin is accepted.
For backward compatibility, variants may still use the legacy top-level
`head_skin` and `body_skin` fields; these create one `base` skin entry. Do not
mix those fields with the `skins` array. Skin IDs must be unique lowercase
slugs; each package is named `uvw_skin_<gender>_<skin-id>.json.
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

The V0 Viewer accepts `--skin-package` together with `--glb`. Select the desired
`skin_package_file` from the gender's `skins` array in the bundle manifest.
SkinPackage texture paths are resolved relative to the package JSON file, not the process
working directory, and every referenced local image must exist before the
package is applied. This keeps a released bundle usable when launched from a
different working directory. For example:

    uvw_v0_viewer.exe --glb "release/female/body.glb" --skin-package "release/uvw_skin_female_base_<content-hash>.json"

The skin package's source-topology binding is checked against the imported GLB
mesh before the runtime appearance override is accepted.

The bundle command writes one content-addressed standalone package file per skin beside the input
manifest. Each gender record contains a `skins` array with the skin ID, display
name, source images, package object and `skin_package_file`. The first skin is
also exposed through the legacy `skin_package_file` field. Keep skin images,
GLBs, sidecars, and the bundle manifest together in one release folder; the
Viewer resolves each package's relative texture paths from that folder.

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
contains the requested TEXCOORD channel with POSITION-matched count. It records
per-zone UV min/max/span in the manifest so a producer can spot a texture region
that occupies only a small part of its selected image. It does not repack UVs or
automatically remap atlas subregions; HeadMat and BodyMat UVs must already be
authored for their separate skin images.
