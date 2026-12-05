"""
UVW Milestone 1C-0.1 Canonical Avatar & .uvwa Automated Validator (Python 3.12).
Combines JSON Schema Draft 2020-12 validation with semantic, topological,
BoneID uniqueness, mapping policy (1:1 vs N:1 approximate), SemVer, and Round-Trip checks.
"""
from __future__ import annotations

import copy
import json
import math
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

from jsonschema import Draft202012Validator
from referencing import Registry, Resource

SCHEMA_DIR = Path(__file__).resolve().parents[2] / "source" / "avatar_core" / "schema"
CANONICAL_BONES_PATH = SCHEMA_DIR / "canonical_bones.json"


def _load_canonical_bones() -> tuple[int, dict[str, int], tuple[str, ...], dict[str, int], tuple[str, ...]]:
    data = json.loads(CANONICAL_BONES_PATH.read_text(encoding="utf-8"))
    major = int(data["schemaVersion"].split(".", 1)[0])
    core: dict[str, int] = {}
    req: list[str] = []
    ext: dict[str, int] = {}
    fingers: list[str] = []
    for b in data["bones"]:
        if b["tier"] == "Core":
            core[b["name"]] = b["id"]
            if b["required"]:
                req.append(b["name"])
        elif b["tier"] == "Extended":
            ext[b["name"]] = b["id"]
            if 0x0100 <= b["id"] <= 0x011D:
                fingers.append(b["name"])
    return major, core, tuple(req), ext, tuple(fingers)


(
    SUPPORTED_SCHEMA_MAJOR,
    CORE_BONE_IDS,
    REQUIRED_CORE_BONES,
    EXTENDED_BONE_IDS,
    FINGER_NAMES,
) = _load_canonical_bones()


@dataclass
class ValidationReport:
    valid: bool = True
    errors: list[str] = field(default_factory=list)
    warnings: list[str] = field(default_factory=list)

    def fail(self, code: str, msg: str) -> None:
        self.valid = False
        self.errors.append(f"[{code}] {msg}")

    def warn(self, code: str, msg: str) -> None:
        self.warnings.append(f"[{code}] {msg}")


def _build_registry(schema_dir: Path = SCHEMA_DIR) -> Registry:
    resources = []
    for p in schema_dir.glob("*.schema.json"):
        data = json.loads(p.read_text(encoding="utf-8"))
        res = Resource.from_contents(data)
        resources.append((data.get("$id", p.name), res))
        resources.append((p.name, res))
    return Registry().with_resources(resources)


def check_all_schemas(schema_dir: Path = SCHEMA_DIR) -> list[str]:
    """Validates that all schema files conform to JSON Schema Draft 2020-12."""
    checked: list[str] = []
    for p in sorted(schema_dir.glob("*.schema.json")):
        data = json.loads(p.read_text(encoding="utf-8"))
        Draft202012Validator.check_schema(data)
        checked.append(p.name)
    return checked


def _check_semver(version_str: str, report: ValidationReport) -> None:
    try:
        major = int(version_str.split(".", 1)[0])
    except (ValueError, IndexError):
        report.fail("VAL-PKG-01", f"Invalid SemVer string: {version_str!r}")
        return
    if major != SUPPORTED_SCHEMA_MAJOR:
        report.fail(
            "VAL-PKG-01",
            f"Incompatible schema major version {major} (supported: {SUPPORTED_SCHEMA_MAJOR})",
        )


def _check_topology(
    joints: list[dict[str, Any]],
    report: ValidationReport,
    require_topological_order: bool,
) -> None:
    n = len(joints)
    seen_names: set[str] = set()
    root_count = 0

    for i, j in enumerate(joints):
        name = j.get("name", "")
        if name in seen_names:
            report.fail("VAL-RIG-03", f"Duplicate joint name: {name!r}")
        seen_names.add(name)

        parent = j.get("parentIndex", -1)
        if parent == -1:
            root_count += 1
        elif parent < -1 or parent >= n:
            report.fail("VAL-RIG-03", f"Joint {i} ({name!r}) has out-of-range parentIndex={parent}")
        elif parent == i:
            report.fail("VAL-RIG-03", f"Joint {i} ({name!r}) has self-referential parentIndex={parent}")
        elif require_topological_order and parent >= i:
            report.fail(
                "VAL-RIG-03",
                f"Joint {i} ({name!r}) violates runtime parent-before-child order: parentIndex={parent}",
            )

        xform = j.get("localBindTransform", {})
        scale = xform.get("scale", [1.0, 1.0, 1.0])
        quat = xform.get("rotationXYZW", [0.0, 0.0, 0.0, 1.0])
        if any(abs(s) <= 1e-6 or not math.isfinite(s) for s in scale):
            report.fail("VAL-RIG-03", f"Joint {i} ({name!r}) has invalid/zero scale: {scale}")
        q_len = math.sqrt(sum(c * c for c in quat))
        if not math.isfinite(q_len) or q_len <= 1e-6:
            report.fail("VAL-RIG-03", f"Joint {i} ({name!r}) has zero-length quaternion")

    if root_count == 0 and n > 0:
        report.fail("VAL-RIG-03", "Skeleton has no root joint (parentIndex == -1)")
    elif root_count > 1:
        report.warn("VAL-RIG-06", f"Skeleton has multiple roots ({root_count}); valid forest but verify root attachment")

    # Cycle detection for arbitrary input order (0=unvisited, 1=visiting, 2=done)
    state = [0] * n
    for start in range(n):
        if state[start] != 0:
            continue
        cur = start
        path: list[int] = []
        while cur != -1 and 0 <= cur < n:
            if state[cur] == 2:
                break
            if state[cur] == 1:
                report.fail("VAL-RIG-03", f"Cycle detected in skeleton hierarchy involving joint {cur}")
                break
            state[cur] = 1
            path.append(cur)
            cur = joints[cur].get("parentIndex", -1)
        for node in path:
            state[node] = 2


def _validate_canonical_rig(
    rig: dict[str, Any],
    report: ValidationReport,
    require_topological_order: bool = True,
) -> None:
    _check_semver(rig.get("schemaVersion", ""), report)
    joints = rig.get("joints", [])
    _check_topology(joints, report, require_topological_order=require_topological_order)

    used_bone_ids: set[int] = set()
    used_joints: set[int] = set()
    n_joints = len(joints)

    core_map: dict[str, Any] = rig.get("coreMapping", {})
    for req in REQUIRED_CORE_BONES:
        if req not in core_map:
            report.fail("VAL-RIG-01", f"Missing required Core bone: {req}")

    for bone_name, entry in core_map.items():
        bid = entry["boneId"]
        jidx = entry["jointIndex"]
        expected_bid = CORE_BONE_IDS.get(bone_name)
        if expected_bid is not None and bid != expected_bid:
            report.fail("VAL-RIG-02", f"Core bone {bone_name} has unstable boneId {bid} (expected {expected_bid})")
        if bid in used_bone_ids:
            report.fail("VAL-RIG-02", f"Duplicate boneId: {bid}")
        used_bone_ids.add(bid)
        if jidx < 0 or jidx >= n_joints:
            report.fail("VAL-MAP-01", f"Core bone {bone_name} jointIndex {jidx} out of range [0, {n_joints})")
        elif jidx in used_joints:
            report.fail("VAL-MAP-01", f"Duplicate jointIndex assignment {jidx} on {bone_name}")
        used_joints.add(jidx)

    ext_map: dict[str, Any] = rig.get("extendedMapping", {})
    for bone_name, entry in ext_map.items():
        bid = entry["boneId"]
        jidx = entry["jointIndex"]
        if bone_name in EXTENDED_BONE_IDS and bid != EXTENDED_BONE_IDS[bone_name]:
            report.fail("VAL-RIG-02", f"Extended bone {bone_name} has unstable boneId {bid} (expected {EXTENDED_BONE_IDS[bone_name]})")
        if 0x011E <= bid <= 0x01FF:
            report.fail("VAL-RIG-02", f"BoneID {hex(bid)} is in reserved finger extension range [0x011E..0x01FF]")
        if bid in used_bone_ids:
            report.fail("VAL-RIG-02", f"Duplicate boneId: {bid}")
        used_bone_ids.add(bid)
        if jidx < 0 or jidx >= n_joints:
            report.fail("VAL-MAP-01", f"Extended bone {bone_name} jointIndex {jidx} out of range")
        elif jidx in used_joints:
            report.fail("VAL-MAP-01", f"Duplicate jointIndex assignment {jidx} on {bone_name}")
        used_joints.add(jidx)

    for cb in rig.get("customBones", []):
        bid = cb["boneId"]
        jidx = cb["jointIndex"]
        parent_bid = cb["parentBoneId"]
        if bid in used_bone_ids:
            report.fail("VAL-RIG-02", f"Duplicate Custom boneId: {bid}")
        used_bone_ids.add(bid)
        if jidx < 0 or jidx >= n_joints:
            report.fail("VAL-RIG-05", f"Custom bone {cb['name']!r} jointIndex {jidx} out of range")
        elif jidx in used_joints:
            report.fail("VAL-RIG-05", f"Custom bone {cb['name']!r} collides with jointIndex {jidx}")
        used_joints.add(jidx)
        if parent_bid not in used_bone_ids:
            report.fail("VAL-RIG-05", f"Custom bone {cb['name']!r} references missing parentBoneId {parent_bid}")


def validate_manifest(
    data: dict[str, Any],
    schema_dir: Path = SCHEMA_DIR,
    require_topological_order: bool = True,
) -> ValidationReport:
    report = ValidationReport()
    registry = _build_registry(schema_dir)
    schema = json.loads((schema_dir / "uvwa_manifest.schema.json").read_text(encoding="utf-8"))
    validator = Draft202012Validator(schema, registry=registry)
    for err in sorted(validator.iter_errors(data), key=lambda e: list(e.path)):
        report.fail("SCHEMA", f"{'/'.join(map(str, err.path)) or '<root>'}: {err.message}")

    _check_semver(data.get("schemaVersion", ""), report)
    if "canonicalRig" in data and isinstance(data["canonicalRig"], dict):
        _validate_canonical_rig(
            data["canonicalRig"],
            report,
            require_topological_order=require_topological_order,
        )

    for res in data.get("resources", []):
        uri = res.get("uri", "")
        if uri.startswith("/") or "\\" in uri or ".." in uri.split("/") or ":" in uri:
            report.fail("VAL-PKG-02", f"Unsafe resource relative URI: {uri!r}")

    return report


def validate_rig_mapping(data: dict[str, Any], schema_dir: Path = SCHEMA_DIR) -> ValidationReport:
    """
    Validates external format -> Canonical Rig mapping:
    - 1-to-1: allowed.
    - 1-to-Many (same sourceJointIndex -> multiple canonicalBoneId): FORBIDDEN [VAL-MAP-01].
    - Many-to-1 (multiple sourceJointIndex -> same canonicalBoneId): ALLOWED only when
      all colliding entries declare mappingQuality=='approximate' and an explicit mergePolicy;
      otherwise FORBIDDEN [VAL-MAP-02].
    """
    report = ValidationReport()
    registry = _build_registry(schema_dir)
    schema = json.loads((schema_dir / "rig_mapping.schema.json").read_text(encoding="utf-8"))
    validator = Draft202012Validator(schema, registry=registry)
    for err in sorted(validator.iter_errors(data), key=lambda e: list(e.path)):
        report.fail("SCHEMA", f"{'/'.join(map(str, err.path)) or '<root>'}: {err.message}")

    seen_src: set[int] = set()
    by_dst: dict[int, list[dict[str, Any]]] = {}
    for m in data.get("mappings", []):
        sidx = m["sourceJointIndex"]
        bid = m["canonicalBoneId"]
        if sidx in seen_src:
            report.fail("VAL-MAP-01", f"1-to-Many mapping forbidden for sourceJointIndex {sidx}")
        seen_src.add(sidx)
        by_dst.setdefault(bid, []).append(m)

    for bid, entries in by_dst.items():
        if len(entries) > 1:
            for e in entries:
                if e.get("mappingQuality") != "approximate" or "mergePolicy" not in e:
                    report.fail(
                        "VAL-MAP-02",
                        f"Many-to-1 mapping onto canonicalBoneId {bid} requires mappingQuality='approximate' and explicit mergePolicy",
                    )
                    break
            else:
                report.warn("VAL-MAP-03", f"Many-to-1 approximate animation merge declared for canonicalBoneId {bid}")

    return report


def roundtrip_manifest(data: dict[str, Any]) -> dict[str, Any]:
    """Simulates Read -> Serialize -> Read round-trip to verify unknown extension preservation."""
    text = json.dumps(copy.deepcopy(data), ensure_ascii=False, indent=2)
    return json.loads(text)
