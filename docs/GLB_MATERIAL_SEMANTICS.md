# GLB Material Semantic Role Contract

UVW uses material semantics to decide which material slots may receive skin-package overrides. A material's display name is not a semantic declaration.

## glTF extension field

Author the role as a string in the standard glTF `material.extras` object:

```json
{
  "name": "BodyMat",
  "extras": {
    "uvwSemanticRole": "BodySkin"
  }
}
```

The importer accepts exactly these case-sensitive values:

- `Generic`
- `HeadSkin`
- `BodySkin`
- `Eyes`
- `Eyelashes`
- `Eyebrows`
- `Teeth`
- `Tongue`
- `Hair`
- `Clothing`
- `Accessory`

An absent `uvwSemanticRole` leaves the material as `Generic`. A present value that is not a string or is not in the list causes the import to fail with `GLB-MATERIAL-SEMANTIC-01`.

## Runtime skin-zone rules

| Skin zone | Accepted material roles |
|---|---|
| `Head` | `HeadSkin` only |
| `Body` | `BodySkin` only |
| `FullBody` | `HeadSkin` or `BodySkin` |
| `Custom` | `HeadSkin` or `BodySkin` |

`Generic` is never a skin override target. This is intentionally fail-closed: missing metadata must not allow a skin package to overwrite eyes, teeth, hair, clothing, or another non-skin surface.

## Migration guidance

Legacy GLBs that only use names such as `HeadMat`, `BodyMat`, `Hair`, or `Shirt` remain importable, but their roles remain `Generic` unless explicit extras are authored. Do not infer the role from the material name in the importer or runtime.

For Ara 3D Gen and MPFB2 export pipelines, write the role from an audited, versioned source-material mapping. Record that mapping with the source asset manifest and review the actual material slots before marking any slot `HeadSkin` or `BodySkin`.

This metadata does not prove that a mesh region is anatomically correct, that its UVs are suitable for a Head/Body skin atlas, or that the texture is valid for production. Those checks remain separate asset-acceptance requirements.
