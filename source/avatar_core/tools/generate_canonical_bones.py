#!/usr/bin/env python3
"""Generate or verify the canonical BoneID C++ table from its JSON source of truth."""

from __future__ import annotations

import argparse
import difflib
import json
import math
import re
import sys
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
SCHEMA_PATH = ROOT / "schema" / "canonical_bones.json"
OUTPUT_PATH = ROOT / "include" / "uvw" / "avatar" / "CanonicalBoneTable.generated.hpp"
SEMVER = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?$")
IDENTIFIER = re.compile(r"^[A-Za-z][A-Za-z0-9]*$")


def fail(message: str) -> None:
    raise ValueError(message)


def validate_schema(data: dict[str, Any]) -> None:
    for key in ("schemaVersion", "generatorVersion"):
        value = data.get(key)
        if not isinstance(value, str) or not SEMVER.fullmatch(value):
            fail(f"{key} must be a semantic version string")

    custom_min = data.get("customBoneIdMin")
    reserved_start = data.get("reservedFingerRangeStart")
    if not isinstance(custom_min, int) or custom_min < 1:
        fail("customBoneIdMin must be a positive integer")
    if not isinstance(reserved_start, int) or not 1 <= reserved_start < custom_min:
        fail("reservedFingerRangeStart must be below customBoneIdMin")

    bones = data.get("bones")
    if not isinstance(bones, list) or not bones:
        fail("bones must be a non-empty array")

    ids: set[int] = set()
    names: set[str] = set()
    for index, bone in enumerate(bones):
        prefix = f"bones[{index}]"
        if not isinstance(bone, dict):
            fail(f"{prefix} must be an object")
        bone_id = bone.get("id")
        name = bone.get("name")
        tier = bone.get("tier")
        if not isinstance(bone_id, int) or isinstance(bone_id, bool) or not 1 <= bone_id < custom_min:
            fail(f"{prefix}.id must be an integer in [1, customBoneIdMin)")
        if bone_id in ids:
            fail(f"duplicate BoneID: {bone_id}")
        if not isinstance(name, str) or not IDENTIFIER.fullmatch(name):
            fail(f"{prefix}.name must be a valid C++ identifier")
        if name in names:
            fail(f"duplicate bone name: {name}")
        if tier not in ("Core", "Extended"):
            fail(f"{prefix}.tier must be Core or Extended")
        if tier == "Core" and bone_id >= 256:
            fail(f"{prefix}: Core BoneID must be below 256")
        if tier == "Extended" and not 256 <= bone_id < custom_min:
            fail(f"{prefix}: Extended BoneID must be in [256, customBoneIdMin)")
        if not isinstance(bone.get("required"), bool):
            fail(f"{prefix}.required must be boolean")
        for key in ("parentId", "symmetryPairId"):
            value = bone.get(key)
            if not isinstance(value, int) or isinstance(value, bool) or value < 0:
                fail(f"{prefix}.{key} must be a non-negative integer")
        for key in ("refDir", "refLocalPos"):
            vector = bone.get(key)
            if not isinstance(vector, list) or len(vector) != 3:
                fail(f"{prefix}.{key} must contain exactly three numbers")
            for component in vector:
                if isinstance(component, bool) or not isinstance(component, (int, float)) or not math.isfinite(component):
                    fail(f"{prefix}.{key} must contain only finite numbers")
        ids.add(bone_id)
        names.add(name)

    by_id = {bone["id"]: bone for bone in bones}
    for bone in bones:
        for key in ("parentId", "symmetryPairId"):
            related = bone[key]
            if related != 0 and related not in ids:
                fail(f"{bone['name']}.{key} references unknown BoneID {related}")
        pair_id = bone["symmetryPairId"]
        if pair_id and by_id[pair_id]["symmetryPairId"] != bone["id"]:
            fail(f"symmetry pair is not reciprocal: {bone['name']} <-> {by_id[pair_id]['name']}")

    required_core = sum(1 for bone in bones if bone["tier"] == "Core" and bone["required"])
    if required_core != 15:
        fail(f"expected exactly 15 required Core bones, found {required_core}")


def cpp_float(value: int | float) -> str:
    rendered = format(float(value), ".9g")
    if "." not in rendered and "e" not in rendered.lower():
        rendered += ".0"
    return rendered + "f"


def cpp_vec3(values: list[int | float]) -> str:
    return "glm::vec3{" + ", ".join(cpp_float(value) for value in values) + "}"


def render_header(data: dict[str, Any]) -> str:
    bones = data["bones"]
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
        f"inline constexpr BoneID kCustomBoneIDMin = {data['customBoneIdMin']};",
        f'inline constexpr std::string_view kCanonicalRigVersion = "{data["schemaVersion"]}";',
        f'inline constexpr std::string_view kCanonicalGeneratorVersion = "{data["generatorVersion"]}";',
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
    lines.extend(f"    inline constexpr BoneID {bone['name']} = {bone['id']}u;" for bone in bones)
    lines.extend([
        "} // namespace CanonicalBones",
        "",
        f"inline constexpr std::array<BoneDefinition, {len(bones)}> kCanonicalBoneTable{{{{",
    ])
    for bone in bones:
        lines.append(
            "    BoneDefinition{"
            f"{bone['id']}u, \"{bone['name']}\", BoneTier::{bone['tier']}, "
            f"{'true' if bone['required'] else 'false'}, {bone['parentId']}u, "
            f"{bone['symmetryPairId']}u, {cpp_vec3(bone['refDir'])}, "
            f"{cpp_vec3(bone['refLocalPos'])}" + "},"
        )
    lines.extend(["}};", "", "} // namespace uvw::avatar", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the generated header is stale")
    args = parser.parse_args()

    try:
        data = json.loads(SCHEMA_PATH.read_text(encoding="utf-8"))
        validate_schema(data)
        generated = render_header(data)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"canonical bone generation failed: {error}", file=sys.stderr)
        return 2

    if args.check:
        current = OUTPUT_PATH.read_text(encoding="utf-8")
        if current != generated:
            diff = difflib.unified_diff(
                current.splitlines(keepends=True),
                generated.splitlines(keepends=True),
                fromfile=str(OUTPUT_PATH),
                tofile="generated output",
            )
            sys.stderr.writelines(diff)
            print("CanonicalBoneTable.generated.hpp is stale; run the generator.", file=sys.stderr)
            return 1
        print(f"Canonical bone table is current ({len(data['bones'])} bones).")
        return 0

    OUTPUT_PATH.write_text(generated, encoding="utf-8", newline="\n")
    print(f"Generated {OUTPUT_PATH} ({len(data['bones'])} bones).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
