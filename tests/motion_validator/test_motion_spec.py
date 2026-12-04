import json
import os
import unittest
from jsonschema import Draft202012Validator, ValidationError

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SCHEMA_PATH = os.path.join(ROOT, "schemas", "motion_spec.schema.json")


class MotionSpecSchemaTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(SCHEMA_PATH, "r", encoding="utf-8") as f:
            cls.schema = json.load(f)
        Draft202012Validator.check_schema(cls.schema)
        cls.validator = Draft202012Validator(cls.schema)

    def test_valid_motion_spec(self):
        sample = {
            "specVersion": "1.0.0",
            "motionId": "wave_walk_001",
            "canonicalRigRef": {"rigId": "uvw.canonical.humanoid", "rigVersion": "1.0.0"},
            "semantics": {
                "actionType": "gesture",
                "bodyRegions": ["RightArm"],
                "style": "friendly_casual",
                "speedMultiplier": 1.0,
                "rhythmBpm": 110.0,
            },
            "timeline": {
                "durationSeconds": 1.5,
                "loop": {"enabled": True, "inPointSeconds": 0.2, "outPointSeconds": 1.3},
                "easeInSeconds": 0.2,
                "easeOutSeconds": 0.25,
            },
            "rootMotion": {"mode": "none", "totalDisplacementMeters": [0.0, 0.0, 0.0]},
            "tracks": [
                {
                    "boneName": "RightUpperArm",
                    "priority": 4,
                    "blendMode": "override",
                    "keyframes": [
                        {"time": 0.0, "rotationWxyz": [1.0, 0.0, 0.0, 0.0], "interpolation": "linear"},
                        {"time": 1.5, "rotationWxyz": [1.0, 0.0, 0.0, 0.0], "interpolation": "linear"},
                    ],
                }
            ],
            "provenance": {"sourceType": "ai_generated", "license": "CC0-1.0"},
        }
        self.validator.validate(sample)

    def test_missing_license_rejected(self):
        bad = {
            "specVersion": "1.0.0",
            "motionId": "bad_001",
            "canonicalRigRef": {"rigId": "uvw.canonical.humanoid", "rigVersion": "1.0.0"},
            "semantics": {"actionType": "idle"},
            "timeline": {
                "durationSeconds": 1.0,
                "loop": {"enabled": False, "inPointSeconds": 0.0, "outPointSeconds": 0.0},
                "easeInSeconds": 0.1,
                "easeOutSeconds": 0.1,
            },
            "tracks": [{"boneName": "Hips", "keyframes": [{"time": 0.0}]}],
            "provenance": {"sourceType": "authored"},
        }
        with self.assertRaises(ValidationError):
            self.validator.validate(bad)


if __name__ == "__main__":
    unittest.main()
