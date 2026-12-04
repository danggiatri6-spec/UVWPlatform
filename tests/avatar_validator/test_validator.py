"""
Automated unittest suite for UVW Milestone 1C-0 & 1C-0.1 Avatar Validator.
Covers: 9+ base fixtures, Draft 2020-12 schema checks, unsafe resource URIs,
1:1 / N:1 / 1:N mapping policies, deep JSON Round-Trip (Unicode/float/nested),
and full skeleton topology (cycle, multi-root, missing/self/negative parent, shuffled order).
"""
from __future__ import annotations

import copy
import json
import unittest
from pathlib import Path

from validator import (
    CORE_BONE_IDS,
    EXTENDED_BONE_IDS,
    FINGER_NAMES,
    REQUIRED_CORE_BONES,
    check_all_schemas,
    roundtrip_manifest,
    validate_manifest,
    validate_rig_mapping,
)

FIXTURES_DIR = Path(__file__).resolve().parent / "fixtures"


def make_joint(name: str, parent: int, y: float = 0.1) -> dict:
    return {
        "name": name,
        "parentIndex": parent,
        "localBindTransform": {
            "translation": [0.0, y, 0.0],
            "rotationXYZW": [0.0, 0.0, 0.0, 1.0],
            "scale": [1.0, 1.0, 1.0],
        },
    }


def make_minimal_manifest(include_neck: bool = False) -> dict:
    joints = [
        make_joint("Hips", -1, 1.0),          # 0
        make_joint("Spine", 0, 0.2),          # 1
    ]
    core_map = {
        "Hips": {"boneId": CORE_BONE_IDS["Hips"], "jointIndex": 0},
        "Spine": {"boneId": CORE_BONE_IDS["Spine"], "jointIndex": 1},
    }

    parent_for_head = 1
    if include_neck:
        joints.append(make_joint("Neck", 1, 0.2))
        core_map["Neck"] = {"boneId": CORE_BONE_IDS["Neck"], "jointIndex": len(joints) - 1}
        parent_for_head = len(joints) - 1

    def add(name: str, parent: int, bone_key: str | None = None) -> int:
        idx = len(joints)
        joints.append(make_joint(name, parent, 0.15))
        if bone_key:
            core_map[bone_key] = {"boneId": CORE_BONE_IDS[bone_key], "jointIndex": idx}
        return idx

    add("Head", parent_for_head, "Head")
    lua = add("LeftUpperArm", 1, "LeftUpperArm")
    lla = add("LeftLowerArm", lua, "LeftLowerArm")
    add("LeftHand", lla, "LeftHand")
    rua = add("RightUpperArm", 1, "RightUpperArm")
    rla = add("RightLowerArm", rua, "RightLowerArm")
    add("RightHand", rla, "RightHand")
    lul = add("LeftUpperLeg", 0, "LeftUpperLeg")
    lll = add("LeftLowerLeg", lul, "LeftLowerLeg")
    add("LeftFoot", lll, "LeftFoot")
    rul = add("RightUpperLeg", 0, "RightUpperLeg")
    rll = add("RightLowerLeg", rul, "RightLowerLeg")
    add("RightFoot", rll, "RightFoot")

    return {
        "schemaVersion": "1.0.0",
        "identity": {"avatarUuid": "00000000-0000-4000-8000-000000000001", "displayName": "TestAvatar"},
        "canonicalRig": {
            "schemaVersion": "1.0.0",
            "joints": joints,
            "coreMapping": core_map,
            "capabilities": {"hasCoreComplete": True, "hasNeck": include_neck},
        },
        "geometry": {"lods": [{"level": 0, "uri": "buffers/mesh_lod0.glb"}]},
        "skinWeights": {"maxInfluences": 4},
        "materials": [{"name": "SkinMat"}],
        "sourceProvenance": {"sourceFormat": "native"},
    }


def write_fixture(filename: str, data: dict) -> dict:
    FIXTURES_DIR.mkdir(parents=True, exist_ok=True)
    (FIXTURES_DIR / filename).write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
    return data


class AvatarValidatorTests(unittest.TestCase):
    def test_00_schemas_valid_draft_2020_12(self) -> None:
        checked = check_all_schemas()
        self.assertEqual(
            checked,
            ["avatar_asset.schema.json", "canonical_rig.schema.json", "rig_mapping.schema.json", "uvwa_manifest.schema.json"],
        )

    def test_01_minimal_valid_core_rig(self) -> None:
        data = write_fixture("01_minimal_core_rig.uvwa.json", make_minimal_manifest(include_neck=False))
        res = validate_manifest(data)
        self.assertTrue(res.valid, res.errors)

    def test_02_complete_core_and_extended_rig(self) -> None:
        data = make_minimal_manifest(include_neck=True)
        rig = data["canonicalRig"]
        joints = rig["joints"]
        core_map = rig["coreMapping"]

        spine_idx = core_map["Spine"]["jointIndex"]
        for opt in ("Chest", "UpperChest", "LeftShoulder", "RightShoulder"):
            idx = len(joints)
            joints.append(make_joint(opt, spine_idx))
            core_map[opt] = {"boneId": CORE_BONE_IDS[opt], "jointIndex": idx}
        for toe, foot in (("LeftToes", "LeftFoot"), ("RightToes", "RightFoot")):
            idx = len(joints)
            joints.append(make_joint(toe, core_map[foot]["jointIndex"]))
            core_map[toe] = {"boneId": CORE_BONE_IDS[toe], "jointIndex": idx}

        ext_map = {}
        l_hand = core_map["LeftHand"]["jointIndex"]
        r_hand = core_map["RightHand"]["jointIndex"]
        for i, fname in enumerate(FINGER_NAMES):
            parent = l_hand if i < 15 else r_hand
            idx = len(joints)
            joints.append(make_joint(fname, parent, 0.03))
            ext_map[fname] = {"boneId": EXTENDED_BONE_IDS[fname], "jointIndex": idx}

        head_idx = core_map["Head"]["jointIndex"]
        for fbone in ("LeftEye", "RightEye", "Jaw", "Tongue"):
            idx = len(joints)
            joints.append(make_joint(fbone, head_idx, 0.02))
            ext_map[fbone] = {"boneId": EXTENDED_BONE_IDS[fbone], "jointIndex": idx}

        rig["extendedMapping"] = ext_map
        write_fixture("02_complete_core_extended.uvwa.json", data)
        res = validate_manifest(data)
        self.assertTrue(res.valid, res.errors)
        self.assertEqual(len(core_map), 22)

    def test_03_custom_rig_avatar(self) -> None:
        data = make_minimal_manifest(include_neck=True)
        rig = data["canonicalRig"]
        head_idx = rig["coreMapping"]["Head"]["jointIndex"]
        hair_idx = len(rig["joints"])
        rig["joints"].append(make_joint("Hair_Ponytail_01", head_idx, 0.1))
        rig["customBones"] = [{
            "boneId": 4096,
            "name": "Hair_Ponytail_01",
            "jointIndex": hair_idx,
            "parentBoneId": CORE_BONE_IDS["Head"],
            "role": "Spring",
        }]
        write_fixture("03_custom_rig.uvwa.json", data)
        res = validate_manifest(data)
        self.assertTrue(res.valid, res.errors)

    def test_04_missing_neck_avatar(self) -> None:
        data = write_fixture("04_missing_neck.uvwa.json", make_minimal_manifest(include_neck=False))
        self.assertNotIn("Neck", data["canonicalRig"]["coreMapping"])
        self.assertFalse(data["canonicalRig"]["capabilities"]["hasNeck"])
        res = validate_manifest(data)
        self.assertTrue(res.valid, res.errors)

    def test_05_missing_required_bone_fails(self) -> None:
        data = make_minimal_manifest(include_neck=False)
        del data["canonicalRig"]["coreMapping"][REQUIRED_CORE_BONES[-1]]
        write_fixture("05_missing_required_bone.uvwa.json", data)
        res = validate_manifest(data)
        self.assertFalse(res.valid)
        self.assertTrue(any("RightFoot" in e for e in res.errors), res.errors)

    def test_06_duplicate_bone_id_fails(self) -> None:
        data = make_minimal_manifest(include_neck=False)
        data["canonicalRig"]["coreMapping"]["Head"]["boneId"] = CORE_BONE_IDS["Spine"]
        write_fixture("06_duplicate_bone_id.uvwa.json", data)
        res = validate_manifest(data)
        self.assertFalse(res.valid)
        self.assertTrue(any("VAL-RIG-02" in e for e in res.errors), res.errors)

    def test_07_invalid_parent_child_fails(self) -> None:
        data = make_minimal_manifest(include_neck=False)
        data["canonicalRig"]["joints"][0]["parentIndex"] = 1
        write_fixture("07_invalid_parent_child.uvwa.json", data)
        res = validate_manifest(data)
        self.assertFalse(res.valid)
        self.assertTrue(any("VAL-RIG-03" in e for e in res.errors), res.errors)

    def test_08_deep_json_roundtrip_preserves_extensions_unicode_precision(self) -> None:
        raw = {
            **make_minimal_manifest(include_neck=True),
            "customExtensions": {
                "vendor.shader.v1": {
                    "rimStrength": 0.1234567890123456,
                    "bias": -1e-7,
                    "tags": ["stylized", "测试标签", "アバター", "🎭"],
                    "nested": {"layers": [{"id": 1, "active": True}, {"id": 2, "active": False}]},
                }
            },
            "topLevelVendorExt": {"unicodeName": "通用虚拟角色_01", "weights": [0.25, 0.75]},
        }
        raw_text = json.dumps(raw, ensure_ascii=False)
        parsed = json.loads(raw_text)
        snapshot = copy.deepcopy(parsed)

        res = validate_manifest(parsed)
        self.assertTrue(res.valid, res.errors)
        self.assertEqual(parsed, snapshot, "Validator must not mutate input data")

        rt = roundtrip_manifest(parsed)
        self.assertEqual(rt, snapshot)
        write_fixture("08_unknown_extensions.uvwa.json", rt)

    def test_09_incompatible_version_fails(self) -> None:
        data = make_minimal_manifest(include_neck=False)
        data["schemaVersion"] = "2.0.0"
        write_fixture("09_incompatible_version.uvwa.json", data)
        res = validate_manifest(data)
        self.assertFalse(res.valid)
        self.assertTrue(any("VAL-PKG-01" in e for e in res.errors), res.errors)

    def test_10_mapping_policies_1to1_Nto1_1toN(self) -> None:
        # 1) Many-to-1 WITHOUT approximate+mergePolicy -> FORBIDDEN
        bad_n1 = {
            "schemaVersion": "1.0.0",
            "sourceFormat": "bento",
            "mappings": [
                {"sourceJointName": "mPelvis", "sourceJointIndex": 0, "canonicalBoneId": 1, "tier": "Core", "mappingQuality": "direct"},
                {"sourceJointName": "mTorso", "sourceJointIndex": 1, "canonicalBoneId": 1, "tier": "Core", "mappingQuality": "direct"},
            ],
        }
        res_bad = validate_rig_mapping(bad_n1)
        self.assertFalse(res_bad.valid)
        self.assertTrue(any("VAL-MAP-02" in e for e in res_bad.errors), res_bad.errors)

        # 2) Many-to-1 WITH approximate + mergePolicy -> ALLOWED (with warning)
        good_n1 = {
            "schemaVersion": "1.0.0",
            "sourceFormat": "vrm0",
            "mappings": [
                {"sourceJointName": "neck", "sourceJointIndex": 4, "canonicalBoneId": 6, "tier": "Core", "mappingQuality": "approximate", "mergePolicy": "additive_rotation"},
                {"sourceJointName": "head", "sourceJointIndex": 5, "canonicalBoneId": 6, "tier": "Core", "mappingQuality": "approximate", "mergePolicy": "additive_rotation"},
            ],
        }
        res_good = validate_rig_mapping(good_n1)
        self.assertTrue(res_good.valid, res_good.errors)
        self.assertTrue(any("VAL-MAP-03" in w for w in res_good.warnings), res_good.warnings)

        # 3) 1-to-Many (same sourceJointIndex -> 2 canonical bones) -> FORBIDDEN
        bad_1n = {
            "schemaVersion": "1.0.0",
            "sourceFormat": "gltf",
            "mappings": [
                {"sourceJointName": "spine", "sourceJointIndex": 1, "canonicalBoneId": 2, "tier": "Core", "mappingQuality": "direct"},
                {"sourceJointName": "spine", "sourceJointIndex": 1, "canonicalBoneId": 3, "tier": "Core", "mappingQuality": "direct"},
            ],
        }
        res_1n = validate_rig_mapping(bad_1n)
        self.assertFalse(res_1n.valid)
        self.assertTrue(any("VAL-MAP-01" in e for e in res_1n.errors), res_1n.errors)

    def test_11_topology_edge_cases_and_input_vs_runtime_order(self) -> None:
        # A) Self-reference -> FAIL
        self_ref = make_minimal_manifest(False)
        self_ref["canonicalRig"]["joints"][1]["parentIndex"] = 1
        self.assertFalse(validate_manifest(self_ref, require_topological_order=False).valid)

        # B) Out-of-range missing parent -> FAIL
        missing_parent = make_minimal_manifest(False)
        missing_parent["canonicalRig"]["joints"][1]["parentIndex"] = 99
        self.assertFalse(validate_manifest(missing_parent, require_topological_order=False).valid)

        # C) Invalid negative parent (-2) -> FAIL
        neg_parent = make_minimal_manifest(False)
        neg_parent["canonicalRig"]["joints"][1]["parentIndex"] = -2
        self.assertFalse(validate_manifest(neg_parent, require_topological_order=False).valid)

        # D) Multiple roots -> PASS as valid forest with VAL-RIG-06 warning
        multi_root = make_minimal_manifest(False)
        multi_root["canonicalRig"]["joints"].append(make_joint("ExtraPropRoot", -1, 0.0))
        res_mr = validate_manifest(multi_root)
        self.assertTrue(res_mr.valid, res_mr.errors)
        self.assertTrue(any("VAL-RIG-06" in w for w in res_mr.warnings), res_mr.warnings)

        # E) Valid acyclic tree where child (index 0) precedes parent (index 1):
        #    - Passes input graph validation (require_topological_order=False)
        #    - Fails runtime topological order check (require_topological_order=True)
        shuffled = make_minimal_manifest(False)
        joints = shuffled["canonicalRig"]["joints"]
        # Swap Spine(1) and Hips(0), updating parent references
        old_hips = copy.deepcopy(joints[0])
        old_spine = copy.deepcopy(joints[1])
        old_hips["parentIndex"] = -1
        old_spine["parentIndex"] = 1  # Hips is now at index 1!
        joints[0] = old_spine
        joints[1] = old_hips
        for j in joints[2:]:
            if j["parentIndex"] == 0:
                j["parentIndex"] = 1
            elif j["parentIndex"] == 1:
                j["parentIndex"] = 0
        cm = shuffled["canonicalRig"]["coreMapping"]
        cm["Hips"]["jointIndex"] = 1
        cm["Spine"]["jointIndex"] = 0

        self.assertTrue(validate_manifest(shuffled, require_topological_order=False).valid)
        self.assertFalse(validate_manifest(shuffled, require_topological_order=True).valid)

    def test_12_unsafe_resource_uris_rejected(self) -> None:
        for bad_uri in ("../secret.glb", "/etc/passwd", "C:\\Windows\\system32\\x.bin"):
            data = make_minimal_manifest(False)
            data["geometry"]["lods"][0]["uri"] = bad_uri
            res = validate_manifest(data)
            self.assertFalse(res.valid, f"Expected failure for {bad_uri}")

    def test_13_cpp_generated_registry_matches_python_and_json(self) -> None:
        import re
        root = Path(__file__).resolve().parents[2]
        json_data = json.loads((root / "source" / "avatar_core" / "schema" / "canonical_bones.json").read_text(encoding="utf-8"))
        hpp_text = (root / "source" / "avatar_core" / "include" / "uvw" / "avatar" / "CanonicalBoneTable.generated.hpp").read_text(encoding="utf-8")

        self.assertIn(f'kCanonicalRigVersion = "{json_data["schemaVersion"]}"', hpp_text)
        self.assertIn(f'kCustomBoneIDMin = {json_data["customBoneIdMin"]}', hpp_text)
        cpp_entries = re.findall(r'BoneDefinition\{(\d+)u,\s*"([^"]+)",\s*BoneTier::(\w+),\s*(true|false),', hpp_text)
        self.assertEqual(len(cpp_entries), len(json_data["bones"]))
        for (cid, cname, ctier, creq), jb in zip(cpp_entries, json_data["bones"]):
            self.assertEqual(int(cid), jb["id"])
            self.assertEqual(cname, jb["name"])
            self.assertEqual(ctier, jb["tier"])
            self.assertEqual(creq == "true", jb["required"])

    def test_14_codegen_deterministic_regardless_of_json_order(self) -> None:
        import sys
        root = Path(__file__).resolve().parents[2]
        sys.path.insert(0, str(root / "tools"))
        from gen_canonical_registry import generate_hpp_text  # type: ignore

        json_data = json.loads((root / "source" / "avatar_core" / "schema" / "canonical_bones.json").read_text(encoding="utf-8"))
        out1 = generate_hpp_text(json_data)
        out2 = generate_hpp_text(json_data)
        self.assertEqual(out1, out2)

        shuffled = copy.deepcopy(json_data)
        shuffled["bones"] = list(reversed(shuffled["bones"]))
        out_shuffled = generate_hpp_text(shuffled)
        self.assertEqual(out1, out_shuffled)
        self.assertIn('kCanonicalGeneratorVersion = "1.0.0"', out1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
