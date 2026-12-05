"""
Generates C++ CanonicalBoneTable.generated.hpp from canonical_bones.json
(Single Source of Truth shared with Python validator).
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JSON_PATH = ROOT / "source" / "avatar_core" / "schema" / "canonical_bones.json"
OUT_PATH = ROOT / "source" / "avatar_core" / "include" / "uvw" / "avatar" / "CanonicalBoneTable.generated.hpp"


def generate_hpp_text(data: dict) -> str:
    bones = sorted(data["bones"], key=lambda b: b["id"])
    version = data["schemaVersion"]
    custom_min = data["customBoneIdMin"]
    gen_version = "1.0.0"

    lines = [
        "#pragma once",
        "// AUTO-GENERATED from source/avatar_core/schema/canonical_bones.json — DO NOT EDIT BY HAND.",
        "",
        "#include <array>",
        "#include <cstdint>",
        "#include <string_view>",
        "#include <glm/glm.hpp>",
        "",
        "namespace uvw::avatar {",
        "",
        "using BoneID = std::uint32_t;",
        "inline constexpr BoneID kInvalidBoneID = 0;",
        f"inline constexpr BoneID kCustomBoneIDMin = {custom_min};",
        f'inline constexpr std::string_view kCanonicalRigVersion = "{version}";',
        f'inline constexpr std::string_view kCanonicalGeneratorVersion = "{gen_version}";',
        "",
        "enum class BoneTier : std::uint8_t {",
        "    Core = 1,",
        "    Extended = 2,",
        "    Custom = 3,",
        "};",
        "",
        "struct BoneDefinition {",
        "    BoneID id = kInvalidBoneID;",
        "    std::string_view name;",
        "    BoneTier tier = BoneTier::Core;",
        "    bool required = false;",
        "    BoneID parentId = kInvalidBoneID;",
        "    BoneID symmetryPairId = kInvalidBoneID;",
        "    glm::vec3 referenceDirection{0.0f, 1.0f, 0.0f};",
        "    glm::vec3 defaultLocalTranslation{0.0f, 0.0f, 0.0f};",
        "};",
        "",
        "namespace CanonicalBones {",
    ]

    for b in bones:
        lines.append(f"    inline constexpr BoneID {b['name']} = {b['id']}u;")
    lines.append("} // namespace CanonicalBones")
    lines.append("")
    lines.append(f"inline constexpr std::array<BoneDefinition, {len(bones)}> kCanonicalBoneTable{{{{")
    for b in bones:
        rd = b["refDir"]
        rp = b["refLocalPos"]
        req = "true" if b["required"] else "false"
        lines.append(
            f'    BoneDefinition{{{b["id"]}u, "{b["name"]}", BoneTier::{b["tier"]}, {req}, '
            f'{b["parentId"]}u, {b["symmetryPairId"]}u, '
            f'glm::vec3{{{rd[0]}f, {rd[1]}f, {rd[2]}f}}, '
            f'glm::vec3{{{rp[0]}f, {rp[1]}f, {rp[2]}f}}}},'
        )
    lines.append("}};")
    lines.append("")
    lines.append("} // namespace uvw::avatar")
    return "\n".join(lines) + "\n"


def main() -> None:
    data = json.loads(JSON_PATH.read_text(encoding="utf-8"))
    text = generate_hpp_text(data)
    OUT_PATH.write_text(text, encoding="utf-8")
    print(f"Generated {OUT_PATH} ({len(data['bones'])} bones, version {data['schemaVersion']})")


if __name__ == "__main__":
    main()
