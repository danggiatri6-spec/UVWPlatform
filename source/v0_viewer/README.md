# UVW V0 Viewer — MPFB2 GLB Preview

The V0 Viewer keeps its original proxy-humanoid mode and adds a focused preview path for UVW's current MPFB2/MakeHuman-derived GLB assets.

## Run the proxy avatar

```powershell
.\uvw_v0_viewer.exe
```

## Run an MPFB2 GLB preview

```powershell
.\uvw_v0_viewer.exe --glb "K:\UVW\experiments\makehuman_uv_poc\glb\uvw_female_head_body_mat.glb"
```

The preview imports the GLB through `uvw::avatar_import`, creates an `AvatarInstance`, evaluates the current Morph + Skinning result through `AvatarInstance::evaluateDeformedMesh()`, and draws every imported mesh/submesh.

## Apply a Head/Body SkinPackage

A `uvw-skin-override-v1` package can be applied at launch. For this MPFB2 preview path, leave `targetTopology` empty until the imported asset has a formally assigned UVW topology identifier.

```powershell
.\uvw_v0_viewer.exe --glb "K:\UVW\experiments\makehuman_uv_poc\glb\uvw_female_head_body_mat.glb" --skin-package "K:\UVW\skins\photo_skin\skin.json"
```

The preview resolves local image paths from the package and replaces the corresponding HeadSkin / BodySkin base-color texture for this AvatarInstance only. The shared AvatarAsset remains unchanged.

## Apply MHCLO to clothing already present in the GLB

When the GLB already contains the clothing mesh, bind its companion `.mhclo` file
to that existing mesh instead of importing the companion OBJ a second time:

```powershell
.\uvw_v0_viewer.exe --glb "K:\UVW\experiments\makehuman_uv_poc\glb\uvw_female_head_body_mat.glb" --mhclo "K:\path\to\female_casualsuit01.mhclo" --rig-type "default_no_toes" --body-mesh-index 2 --clothing-mesh-index 0
```

- `--clothing-mesh-index` is optional; provide one value for each `--mhclo` when
  binding existing GLB meshes. The index refers to the imported GLB mesh order.
- `--body-mesh-index` identifies the MPFB2 basemesh used by the MHCLO references.
- When `--clothing-mesh-index` is omitted, the Viewer retains the companion-OBJ
  workflow: it imports the OBJ named by `obj_file` in the MHCLO and appends it as
  a new garment mesh.
- Both paths load adjacent MHW sidecars in MPFB2 precedence order and attach the
  MHCLO fit plus topology-validated body hidden-face mask to the appearance item.
- The body GLB mesh must carry `uvwSourceTopology`,
  `uvwSourceTopologyVersion`, `uvwSourceVertexCount`, and the
  `_UVW_SOURCE_VERTEX_ID` vertex attribute. The importer validates this
  source correspondence and uses it to resolve MHCLO body references across UV
  seam splits.
- A matching vertex count, mesh name, or native topology label alone is not
  proof of vertex identity. Existing-GLB binding now fails closed when the
  source correspondence metadata is missing; it will not guess identity by
  render-vertex index.
- The clothing GLB mesh must also preserve the MHCLO companion OBJ's vertex
  ordering, because MHCLO fit records are consumed in clothing vertex order.
  Exporters must preserve that ordering or provide a future explicit clothing
  correspondence map.
- A topology or source-vertex mismatch must fail import rather than applying a
  mask or fit to unrelated geometry.

For the included female preview asset, the validation report identifies
`Mesh[0]` as `female_casualsuit01` and `Mesh[2]` as the body mesh. This is
the intended test path for checking whether MHCLO refit prevents the body Morphs
from protruding through the dress and whether `delete_verts` hides covered body
triangles.

## Controls

- Left mouse drag: orbit the avatar.
- Mouse wheel: zoom.
- R: show/hide the imported skeleton overlay.
- Comma / period: select the previous/next imported custom Morph target.
- Minus / plus: decrease/increase the selected Morph weight by 0.05.
- Arrow keys: orbit the camera.
- Escape: exit.

The proxy mode retains SPACE / T / M animation controls. Imported GLB preview deliberately remains in bind-pose mode until the imported rig's animation retargeting is separately verified.

## Screenshot verification

```powershell
.\uvw_v0_viewer.exe --glb "K:\UVW\experiments\makehuman_uv_poc\glb\uvw_female_head_body_mat.glb" --verify-screenshots "J:\uvw_build\mpfb2-preview"
```

The verification run writes `v0_tpose.bmp`, `v0_animated.bmp`, and `v0_viewer_run.log`. In imported-asset mode both images are static preview captures; the second filename is retained for compatibility with the existing screenshot harness.

## Current preview scope and limitations

- Embedded PNG/JPEG image resources and local SkinPackage images are decoded through Windows Imaging Component (WIC) and uploaded as OpenGL textures. The preview downsizes images so neither dimension exceeds 2048px.
- Base-color textures use the material's selected TEXCOORD_0, TEXCOORD_1, or TEXCOORD_2 channel.
- Materials without a successfully decoded base-color image use semantic fallback colors.
- Imported custom Morph targets can be selected and adjusted with the keyboard for preview; these are generic controls, not final body/face slider semantics.
- Metallic/roughness, normal, occlusion, emissive maps, alpha blending/masking, and remote HTTP image URI downloading are not rendered yet. Local SkinPackage image paths are supported.
- The current GLB importer does not yet preserve arbitrary glTF mesh-node transforms or multiple independent glTF skin instances. Validate the MPFB2 source scene's node transforms before treating a preview as production-correct.
- This is a focused import/runtime/render integration prototype, not the final Vulkan renderer or the final UVW Native Avatar packaging pipeline.
- No Windows build or live Viewer result is implied by adding this source code; use the project validation worktree to compile and run it.
