# Second Life Avatar Skeleton Source Inventory

**Purpose:** Source-backed inventory for freezing UVW's SL Legacy/Bento joint mapping.  
**Status:** Reference extraction only; not an approved UVW stable-ID table.  
**Primary source:** Second Life Viewer `indra/newview/character/avatar_skeleton.xml`  
**Repository:** [secondlife/viewer](https://github.com/secondlife/viewer)  
**Pinned commit:** [477f45be8c7d9ed129074ebdc330647bd2e613f6](https://github.com/secondlife/viewer/commit/477f45be8c7d9ed129074ebdc330647bd2e613f6)  
**Source file blob SHA:** `6cfc0b0be284682bd42dc83bcee42acc60c74cf5`  
**Root declaration:** `<linden_skeleton num_bones="133" num_collision_volumes="26" version="2.0">`

## 1. Extraction summary

| Measure | Count | Meaning |
|---|---:|---|
| Bone elements | 133 | Actual `<bone>` nodes in this XML |
| `support="base"` | 26 | Viewer source classification |
| `support="extended"` | 107 | Viewer source classification |
| Collision volumes | 26 | `<collision_volume>` nodes; not skeleton joints |

**Important:** `base` and `extended` are the literal support attributes in the pinned Viewer XML. Do not silently rename these groups to “Legacy” and “Bento”. The Project Bento guide separately states that Bento added 106 new bones, while this current XML contains 107 `extended` entries. This difference must be reconciled against source history and the exact joint inventory before UVW freezes a Legacy/Bento split or assigns stable IDs.

The file order shown below is the source document order. It is included for traceability only; it is not a stable joint ID and must not be serialized as one.

## 2. Historical source-snapshot comparison

The following four exact source snapshots were fetched from the same official Viewer repository. This comparison demonstrates why a raw node count must not be treated as the Bento-added-joint count.

| Snapshot | Commit | Root bone count | `<bone>` elements | support=base | support=extended | Notes |
|---|---|---:|---:|---:|---|
| 2013-12-03 | `83c62e7094df5ae355efc11b26ac6aa0b0c60da0` | 53 (v1.0 root attribute) | 26 | n/a | n/a | 26 bone names exactly match the current 26 `support="base"` names; 26 collision-volume nodes are separate |
| 2015-12-15 | `99f4b27020c101591de5c1cbe53185c610e48caa` | 106 | 106 | 26 | 80 | Commit message: support for avatar skeleton/avatar definition version 2.0 |
| 2016-03-01 | `789aa5e742c4f4d322576dda91d281a4487884a8` | 123 | 123 | 26 | 97 | Commit message: final Bento skeleton candidate |
| 2026-12-08 | `477f45be8c7d9ed129074ebdc330647bd2e613f6` | 133 | 133 | 26 | 107 | Current pinned source used for the inventory below |

The 2013 snapshot contains 26 `<bone>` elements and 26 `<collision_volume>` elements. Its 26 bone names match the current file's 26 `support="base"` names exactly. This is strong evidence for the current base-name set, but it does not by itself prove every historical runtime behavior or every asset compatibility rule. The 2015 snapshot is not asserted to be a pristine pre-Bento skeleton; it already contains many joints that appear in later Bento-era files. The 2016 snapshot is explicitly described by its commit message as a final Bento candidate. The 2026 snapshot contains further changes and renames relative to that candidate. Therefore:
- Treat the 2013 26-name set as the historical Legacy base-name candidate; verify hierarchy, bind transforms and alias semantics before freezing UVW IDs.
- Do not infer “Bento added 106 bones” by subtracting these snapshots' total counts.
- Do not infer that every `support="extended"` entry was introduced by Bento.
- Preserve the exact source snapshot and source attributes in the inventory.
- The definitive Legacy/Bento classification requires comparison against an independently verified pre-Bento baseline and viewer source history.

Pinned references:
- [2013 historical skeleton snapshot](https://github.com/secondlife/viewer/blob/83c62e7094df5ae355efc11b26ac6aa0b0c60da0/indra/newview/character/avatar_skeleton.xml)
- [2015 snapshot](https://github.com/secondlife/viewer/blob/99f4b27020c101591de5c1cbe53185c610e48caa/indra/newview/character/avatar_skeleton.xml)
- [2016 Bento candidate](https://github.com/secondlife/viewer/blob/789aa5e742c4f4d322576dda91d281a4487884a8/indra/newview/character/avatar_skeleton.xml)
- [2026 pinned source](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_skeleton.xml)

## 3. Bone inventory

Columns include source name, source support attribute, group, parent, aliases, pivot and position. Rotation/scale remain in the pinned source XML and should be imported from that source directly when building the full reference fixture.

| Source order | Joint name | support | group | Parent joint | Source aliases | Pivot | Position |
|---:|---|---|---|---|---|---|---|
| 1 | `mPelvis` | base | Torso | (root) | hip avatar_mPelvis | `0.000000 0.000000 1.067015` | `0.000 0.000 1.067` |
| 2 | `mSpine1` | extended | Spine | mPelvis | avatar_mSpine1 | `0.000000 0.000000 0.084073` | `0.000 0.000 0.084` |
| 3 | `mSpine2` | extended | Spine | mSpine1 | avatar_mSpine2 | `0.000000 0.000000 -0.084073` | `0.000 0.000 -0.084` |
| 4 | `mTorso` | base | Torso | mSpine2 | abdomen avatar_mTorso | `0.000000 0.000000 0.084073` | `0.000 0.000 0.084` |
| 5 | `mSpine3` | extended | Spine | mTorso | avatar_mSpine3 | `-0.015368 0.000000 0.204877` | `-0.015 0.000 0.205` |
| 6 | `mSpine4` | extended | Spine | mSpine3 | avatar_mSpine4 | `0.015368 0.000000 -0.204877` | `0.015 0.000 -0.205` |
| 7 | `mChest` | base | Torso | mSpine4 | chest avatar_mChest | `-0.015368 0.000000 0.204877` | `-0.015 0.000 0.205` |
| 8 | `mNeck` | base | Torso | mChest | neck avatar_mNeck | `-0.009507 0.000000 0.251108` | `-0.010 0.000 0.251` |
| 9 | `mHead` | base | Torso | mNeck | head avatar_mHead | `0.000000 -0.000000 0.075630` | `0.000 -0.000 0.076` |
| 10 | `mSkull` | base | Extra | mHead | figureHair avatar_mSkull | `0.000000 0.000000 0.079000` | `0.000 0.000 0.079` |
| 11 | `mEyeRight` | base | Extra | mHead | avatar_mEyeRight | `0.098466 -0.036000 0.079000` | `0.098 -0.036 0.079` |
| 12 | `mEyeLeft` | base | Extra | mHead | avatar_mEyeLeft | `0.098461 0.036000 0.079000` | `0.098 0.036 0.079` |
| 13 | `mFaceRoot` | extended | Face | mHead | avatar_mFaceRoot | `0.025000 0.000000 0.045000` | `0.025 0.000 0.045` |
| 14 | `mFaceEyeAltRight` | extended | Face | mFaceRoot | avatar_mFaceEyeAltRight | `0.073466 -0.036000 0.0339300` | `0.073 -0.036 0.034` |
| 15 | `mFaceEyeAltLeft` | extended | Face | mFaceRoot | avatar_mFaceEyeAltLeft | `0.073461 0.036000 0.0339300` | `0.073 0.036 0.034` |
| 16 | `mFaceForeheadLeft` | extended | Face | mFaceRoot | avatar_mFaceForeheadLeft | `0.061 0.035 0.083` | `0.061 0.035 0.083` |
| 17 | `mFaceForeheadRight` | extended | Face | mFaceRoot | avatar_mFaceForeheadRight | `0.061 -0.035 0.083` | `0.061 -0.035 0.083` |
| 18 | `mFaceEyebrowOuterLeft` | extended | Eyes | mFaceRoot | avatar_mFaceEyebrowOuterLeft | `0.064 0.051 0.048` | `0.064 0.051 0.048` |
| 19 | `mFaceEyebrowCenterLeft` | extended | Eyes | mFaceRoot | avatar_mFaceEyebrowCenterLeft | `0.070 0.043 0.056` | `0.070 0.043 0.056` |
| 20 | `mFaceEyebrowInnerLeft` | extended | Eyes | mFaceRoot | avatar_mFaceEyebrowInnerLeft | `0.075 0.022 0.051` | `0.075 0.022 0.051` |
| 21 | `mFaceEyebrowOuterRight` | extended | Eyes | mFaceRoot | avatar_mFaceEyebrowOuterRight | `0.064 -0.051 0.048` | `0.064 -0.051 0.048` |
| 22 | `mFaceEyebrowCenterRight` | extended | Eyes | mFaceRoot | avatar_mFaceEyebrowCenterRight | `0.070 -0.043 0.056` | `0.070 -0.043 0.056` |
| 23 | `mFaceEyebrowInnerRight` | extended | Eyes | mFaceRoot | avatar_mFaceEyebrowInnerRight | `0.075 -0.022 0.051` | `0.075 -0.022 0.051` |
| 24 | `mFaceEyeLidUpperLeft` | extended | Eyes | mFaceRoot | avatar_mFaceEyeLidUpperLeft | `0.073 0.036 0.034` | `0.073 0.036 0.034` |
| 25 | `mFaceEyeLidLowerLeft` | extended | Eyes | mFaceRoot | avatar_mFaceEyeLidLowerLeft | `0.073 0.036 0.034` | `0.073 0.036 0.034` |
| 26 | `mFaceEyeLidUpperRight` | extended | Eyes | mFaceRoot | avatar_mFaceEyeLidUpperRight | `0.073 -0.036 0.034` | `0.073 -0.036 0.034` |
| 27 | `mFaceEyeLidLowerRight` | extended | Eyes | mFaceRoot | avatar_mFaceEyeLidLowerRight | `0.073 -0.036 0.034` | `0.073 -0.036 0.034` |
| 28 | `mFaceEar1Left` | extended | Ears | mFaceRoot | avatar_mFaceEar1Left | `0.000 0.080 0.002` | `0.000 0.080 0.002` |
| 29 | `mFaceEar2Left` | extended | Ears | mFaceEar1Left | avatar_mFaceEar2Left | `-0.019 0.018 0.025` | `-0.019 0.018 0.025` |
| 30 | `mFaceEar1Right` | extended | Ears | mFaceRoot | avatar_mFaceEar1Right | `0.000 -0.080 0.002` | `0.000 -0.080 0.002` |
| 31 | `mFaceEar2Right` | extended | Ears | mFaceEar1Right | avatar_mFaceEar2Right | `-0.019 -0.018 0.025` | `-0.019 -0.018 0.025` |
| 32 | `mFaceNoseLeft` | extended | Face | mFaceRoot | avatar_mFaceNoseLeft | `0.086 0.015 -0.004` | `0.086 0.015 -0.004` |
| 33 | `mFaceNoseCenter` | extended | Face | mFaceRoot | avatar_mFaceNoseCenter | `0.102 0.000 0.000` | `0.102 0.000 0.000` |
| 34 | `mFaceNoseRight` | extended | Face | mFaceRoot | avatar_mFaceNoseRight | `0.086 -0.015 -0.004` | `0.086 -0.015 -0.004` |
| 35 | `mFaceCheekLowerLeft` | extended | Face | mFaceRoot | avatar_mFaceCheekLowerLeft | `0.050 0.034 -0.031` | `0.050 0.034 -0.031` |
| 36 | `mFaceCheekUpperLeft` | extended | Face | mFaceRoot | avatar_mFaceCheekUpperLeft | `0.070 0.034 -0.005` | `0.070 0.034 -0.005` |
| 37 | `mFaceCheekLowerRight` | extended | Face | mFaceRoot | avatar_mFaceCheekLowerRight | `0.050 -0.034 -0.031` | `0.050 -0.034 -0.031` |
| 38 | `mFaceCheekUpperRight` | extended | Face | mFaceRoot | avatar_mFaceCheekUpperRight | `0.070 -0.034 -0.005` | `0.070 -0.034 -0.005` |
| 39 | `mFaceJaw` | extended | Mouth | mFaceRoot | avatar_mFaceJaw | `-0.001 0.000 -0.015` | `-0.001 0.000 -0.015` |
| 40 | `mFaceChin` | extended | Mouth | mFaceJaw | avatar_mFaceChin | `0.074 0.000 -0.054` | `0.074 0.000 -0.054` |
| 41 | `mFaceTeethLower` | extended | Mouth | mFaceJaw | avatar_mFaceTeethLower | `0.021 0.000 -0.039` | `0.021 0.000 -0.039` |
| 42 | `mFaceLipLowerLeft` | extended | Lips | mFaceTeethLower | avatar_mFaceLipLowerLeft | `0.045 0.000 0.000` | `0.045 0.000 0.000` |
| 43 | `mFaceLipLowerRight` | extended | Lips | mFaceTeethLower | avatar_mFaceLipLowerRight | `0.045 0.000 0.000` | `0.045 0.000 0.000` |
| 44 | `mFaceLipLowerCenter` | extended | Lips | mFaceTeethLower | avatar_mFaceLipLowerCenter | `0.045 0.000 0.000` | `0.045 0.000 0.000` |
| 45 | `mFaceTongueBase` | extended | Mouth | mFaceTeethLower | avatar_mFaceTongueBase | `0.039 0.000 0.005` | `0.039 0.000 0.005` |
| 46 | `mFaceTongueTip` | extended | Mouth | mFaceTongueBase | avatar_mFaceTongueTip | `0.022 0.000 0.007` | `0.022 0.000 0.007` |
| 47 | `mFaceJawShaper` | extended | Face | mFaceRoot | avatar_mFaceJawShaper | `0.000 0.000 0.000` | `0.000 0.000 0.000` |
| 48 | `mFaceForeheadCenter` | extended | Face | mFaceRoot | avatar_mFaceForeheadCenter | `0.069 0.000 0.065` | `0.069 0.000 0.065` |
| 49 | `mFaceNoseBase` | extended | Nose | mFaceRoot | avatar_mFaceNoseBase | `0.094 0.000 -0.016` | `0.094 0.000 -0.016` |
| 50 | `mFaceTeethUpper` | extended | Mouth | mFaceRoot | avatar_mFaceTeethUpper | `0.020 0.000 -0.030` | `0.020 0.000 -0.030` |
| 51 | `mFaceLipUpperLeft` | extended | Lips | mFaceTeethUpper | avatar_mFaceLipUpperLeft | `0.045 0.000 -0.003` | `0.045 0.000 -0.003` |
| 52 | `mFaceLipUpperRight` | extended | Lips | mFaceTeethUpper | avatar_mFaceLipUpperRight | `0.045 0.000 -0.003` | `0.045 0.000 -0.003` |
| 53 | `mFaceLipCornerLeft` | extended | Lips | mFaceTeethUpper | avatar_mFaceLipCornerLeft | `0.028 -0.019 -0.010` | `0.028 -0.019 -0.010` |
| 54 | `mFaceLipCornerRight` | extended | Lips | mFaceTeethUpper | avatar_mFaceLipCornerRight | `0.028 0.019 -0.010` | `0.028 0.019 -0.010` |
| 55 | `mFaceLipUpperCenter` | extended | Lips | mFaceTeethUpper | avatar_mFaceLipUpperCenter | `0.045 0.000 -0.003` | `0.045 0.000 -0.003` |
| 56 | `mFaceEyecornerInnerLeft` | extended | Face | mFaceRoot | avatar_mFaceEyecornerInnerLeft | `0.075 0.017 0.032` | `0.075 0.017 0.032` |
| 57 | `mFaceEyecornerInnerRight` | extended | Face | mFaceRoot | avatar_mFaceEyecornerInnerRight | `0.075 -0.017 0.032` | `0.075 -0.017 0.032` |
| 58 | `mFaceNoseBridge` | extended | Nose | mFaceRoot | avatar_mFaceNoseBridge | `0.091 0.000 0.020` | `0.091 0.000 0.020` |
| 59 | `mCollarLeft` | base | Arms | mChest | lCollar avatar_mCollarLeft | `-0.020927 0.084665 0.165396` | `-0.021 0.085 0.165` |
| 60 | `mShoulderLeft` | base | Arms | mCollarLeft | lShldr avatar_mShoulderLeft | `0.000000 0.079000 -0.000000` | `0.000 0.079 -0.000` |
| 61 | `mElbowLeft` | base | Arms | mShoulderLeft | lForeArm avatar_mElbowLeft | `0.000000 0.248000 0.000000` | `0.000 0.248 0.000` |
| 62 | `mWristLeft` | base | Arms | mElbowLeft | lHand avatar_mWristLeft | `-0.000000 0.204846 0.000000` | `-0.000 0.205 0.000` |
| 63 | `mHandMiddle1Left` | extended | Hand | mWristLeft | avatar_mHandMiddle1Left | `0.013 0.101 0.015` | `0.013 0.101 0.015` |
| 64 | `mHandMiddle2Left` | extended | Hand | mHandMiddle1Left | avatar_mHandMiddle2Left | `-0.001 0.040 -0.006` | `-0.001 0.040 -0.006` |
| 65 | `mHandMiddle3Left` | extended | Hand | mHandMiddle2Left | avatar_mHandMiddle3Left | `-0.001 0.049 -0.008` | `-0.001 0.049 -0.008` |
| 66 | `mHandIndex1Left` | extended | Hand | mWristLeft | avatar_mHandIndex1Left | `0.038 0.097 0.015` | `0.038 0.097 0.015` |
| 67 | `mHandIndex2Left` | extended | Hand | mHandIndex1Left | avatar_mHandIndex2Left | `0.017 0.036 -0.006` | `0.017 0.036 -0.006` |
| 68 | `mHandIndex3Left` | extended | Hand | mHandIndex2Left | avatar_mHandIndex3Left | `0.014 0.032 -0.006` | `0.014 0.032 -0.006` |
| 69 | `mHandRing1Left` | extended | Hand | mWristLeft | avatar_mHandRing1Left | `-0.010 0.099 0.009` | `-0.010 0.099 0.009` |
| 70 | `mHandRing2Left` | extended | Hand | mHandRing1Left | avatar_mHandRing2Left | `-0.013 0.038 -0.008` | `-0.013 0.038 -0.008` |
| 71 | `mHandRing3Left` | extended | Hand | mHandRing2Left | avatar_mHandRing3Left | `-0.013 0.040 -0.009` | `-0.013 0.040 -0.009` |
| 72 | `mHandPinky1Left` | extended | Hand | mWristLeft | avatar_mHandPinky1Left | `-0.031 0.095 0.003` | `-0.031 0.095 0.003` |
| 73 | `mHandPinky2Left` | extended | Hand | mHandPinky1Left | avatar_mHandPinky2Left | `-0.024 0.025 -0.006` | `-0.024 0.025 -0.006` |
| 74 | `mHandPinky3Left` | extended | Hand | mHandPinky2Left | avatar_mHandPinky3Left | `-0.015 0.018 -0.004` | `-0.015 0.018 -0.004` |
| 75 | `mHandThumb1Left` | extended | Hand | mWristLeft | avatar_mHandThumb1Left | `0.031 0.026 0.004` | `0.031 0.026 0.004` |
| 76 | `mHandThumb2Left` | extended | Hand | mHandThumb1Left | avatar_mHandThumb2Left | `0.028 0.032 -0.001` | `0.028 0.032 -0.001` |
| 77 | `mHandThumb3Left` | extended | Hand | mHandThumb2Left | avatar_mHandThumb3Left | `0.023 0.031 -0.001` | `0.023 0.031 -0.001` |
| 78 | `mCollarRight` | base | Arms | mChest | rCollar avatar_mCollarRight | `-0.020927 -0.085000 0.165396` | `-0.021 -0.085 0.165` |
| 79 | `mShoulderRight` | base | Arms | mCollarRight | rShldr avatar_mShoulderRight | `0.000000 -0.079418 -0.000000` | `0.000 -0.079 -0.000` |
| 80 | `mElbowRight` | base | Arms | mShoulderRight | rForeArm avatar_mElbowRight | `0.000000 -0.248000 -0.000000` | `0.000 -0.248 -0.000` |
| 81 | `mWristRight` | base | Arms | mElbowRight | rHand avatar_mWristRight | `-0.000000 -0.205000 -0.000000` | `0.000 -0.205 -0.000` |
| 82 | `mHandMiddle1Right` | extended | Hand | mWristRight | avatar_mHandMiddle1Right | `0.013 -0.101 0.015` | `0.013 -0.101 0.015` |
| 83 | `mHandMiddle2Right` | extended | Hand | mHandMiddle1Right | avatar_mHandMiddle2Right | `-0.001 -0.040 -0.006` | `-0.001 -0.040 -0.006` |
| 84 | `mHandMiddle3Right` | extended | Hand | mHandMiddle2Right | avatar_mHandMiddle3Right | `-0.001 -0.049 -0.008` | `-0.001 -0.049 -0.008` |
| 85 | `mHandIndex1Right` | extended | Hand | mWristRight | avatar_mHandIndex1Right | `0.038 -0.097 0.015` | `0.038 -0.097 0.015` |
| 86 | `mHandIndex2Right` | extended | Hand | mHandIndex1Right | avatar_mHandIndex2Right | `0.017 -0.036 -0.006` | `0.017 -0.036 -0.006` |
| 87 | `mHandIndex3Right` | extended | Hand | mHandIndex2Right | avatar_mHandIndex3Right | `0.014 -0.032 -0.006` | `0.014 -0.032 -0.006` |
| 88 | `mHandRing1Right` | extended | Hand | mWristRight | avatar_mHandRing1Right | `-0.010 -0.099 0.009` | `-0.010 -0.099 0.009` |
| 89 | `mHandRing2Right` | extended | Hand | mHandRing1Right | avatar_mHandRing2Right | `-0.013 -0.038 -0.008` | `-0.013 -0.038 -0.008` |
| 90 | `mHandRing3Right` | extended | Hand | mHandRing2Right | avatar_mHandRing3Right | `-0.013 -0.040 -0.009` | `-0.013 -0.040 -0.009` |
| 91 | `mHandPinky1Right` | extended | Hand | mWristRight | avatar_mHandPinky1Right | `-0.031 -0.095 0.003` | `-0.031 -0.095 0.003` |
| 92 | `mHandPinky2Right` | extended | Hand | mHandPinky1Right | avatar_mHandPinky2Right | `-0.024 -0.025 -0.006` | `-0.024 -0.025 -0.006` |
| 93 | `mHandPinky3Right` | extended | Hand | mHandPinky2Right | avatar_mHandPinky3Right | `-0.015 -0.018 -0.004` | `-0.015 -0.018 -0.004` |
| 94 | `mHandThumb1Right` | extended | Hand | mWristRight | avatar_mHandThumb1Right | `0.031 -0.026 0.004` | `0.031 -0.026 0.004` |
| 95 | `mHandThumb2Right` | extended | Hand | mHandThumb1Right | avatar_mHandThumb2Right | `0.028 -0.032 -0.001` | `0.028 -0.032 -0.001` |
| 96 | `mHandThumb3Right` | extended | Hand | mHandThumb2Right | avatar_mHandThumb3Right | `0.023 -0.031 -0.001` | `0.023 -0.031 -0.001` |
| 97 | `mWingsRoot` | extended | Wing | mChest | avatar_mWingsRoot | `-0.014 0.000 0.000` | `-0.014 0.000 0.000` |
| 98 | `mWing1Left` | extended | Wing | mWingsRoot | avatar_mWing1Left | `-0.099 0.105 0.181` | `-0.099 0.105 0.181` |
| 99 | `mWing2Left` | extended | Wing | mWing1Left | avatar_mWing2Left | `-0.168 0.169 0.067` | `-0.168 0.169 0.067` |
| 100 | `mWing3Left` | extended | Wing | mWing2Left | avatar_mWing3Left | `-0.181 0.183 0.000` | `-0.181 0.183 0.000` |
| 101 | `mWing4Left` | extended | Wing | mWing3Left | avatar_mWing4Left | `-0.171 0.173 0.000` | `-0.171 0.173 0.000` |
| 102 | `mWing4FanLeft` | extended | Wing | mWing3Left | avatar_mWing4FanLeft | `-0.171 0.173 0.000` | `-0.171 0.173 0.000` |
| 103 | `mWing1Right` | extended | Wing | mWingsRoot | avatar_mWing1Right | `-0.099 -0.105 0.181` | `-0.099 -0.105 0.181` |
| 104 | `mWing2Right` | extended | Wing | mWing1Right | avatar_mWing2Right | `-0.168 -0.169 0.067` | `-0.168 -0.169 0.067` |
| 105 | `mWing3Right` | extended | Wing | mWing2Right | avatar_mWing3Right | `-0.181 -0.183 0.000` | `-0.181 -0.183 0.000` |
| 106 | `mWing4Right` | extended | Wing | mWing3Right | avatar_mWing4Right | `-0.171 -0.173 0.000` | `-0.171 -0.173 0.000` |
| 107 | `mWing4FanRight` | extended | Wing | mWing3Right | avatar_mWing4FanRight | `-0.171 -0.173 0.000` | `-0.171 -0.173 0.000` |
| 108 | `mHipRight` | base | Legs | mPelvis | rThigh avatar_mHipRight | `0.033620 -0.128806 -0.041086` | `0.034 -0.129 -0.041` |
| 109 | `mKneeRight` | base | Legs | mHipRight | rShin avatar_mKneeRight | `-0.000780 0.048635 -0.490922` | `-0.001 0.049 -0.491` |
| 110 | `mAnkleRight` | base | Legs | mKneeRight | rFoot avatar_mAnkleRight | `-0.028869 0.000000 -0.468494` | `-0.029 0.000 -0.468` |
| 111 | `mFootRight` | base | Extra | mAnkleRight | avatar_mFootRight | `0.111956 -0.000000 -0.060637` | `0.112 -0.000 -0.061` |
| 112 | `mToeRight` | base | Extra | mFootRight | avatar_mToeRight | `0.105399 -0.010408 -0.000104` | `0.109 0.000 0.000` |
| 113 | `mHipLeft` | base | Legs | mPelvis | lThigh avatar_mHipLeft | `0.033757 0.126765 -0.040998` | `0.034 0.127 -0.041` |
| 114 | `mKneeLeft` | base | Legs | mHipLeft | lShin avatar_mKneeLeft | `-0.000887 -0.045568 -0.491053` | `-0.001 -0.046 -0.491` |
| 115 | `mAnkleLeft` | base | Legs | mKneeLeft | lFoot avatar_mAnkleLeft | `-0.028887 0.001378 -0.468449` | `-0.029 0.001 -0.468` |
| 116 | `mFootLeft` | base | Extra | mAnkleLeft | avatar_mFootLeft | `0.111956 -0.000000 -0.060620` | `0.112 -0.000 -0.061` |
| 117 | `mToeLeft` | base | Extra | mFootLeft | avatar_mToeLeft | `0.105387 0.008270 0.000871` | `0.109 0.000 0.000` |
| 118 | `mTail1` | extended | Tail | mPelvis | avatar_mTail1 | `-0.116 0.000 0.047` | `-0.116 0.000 0.047` |
| 119 | `mTail2` | extended | Tail | mTail1 | avatar_mTail2 | `-0.197 0.000 0.000` | `-0.197 0.000 0.000` |
| 120 | `mTail3` | extended | Tail | mTail2 | avatar_mTail3 | `-0.168 0.000 0.000` | `-0.168 0.000 0.000` |
| 121 | `mTail4` | extended | Tail | mTail3 | avatar_mTail4 | `-0.142 0.000 0.000` | `-0.142 0.000 0.000` |
| 122 | `mTail5` | extended | Tail | mTail4 | avatar_mTail5 | `-0.112 0.000 0.000` | `-0.112 0.000 0.000` |
| 123 | `mTail6` | extended | Tail | mTail5 | avatar_mTail6 | `-0.094 0.000 0.000` | `-0.094 0.000 0.000` |
| 124 | `mGroin` | extended | Groin | mPelvis | avatar_mGroin | `0.064 0.000 -0.097` | `0.064 0.000 -0.097` |
| 125 | `mHindLimbsRoot` | extended | Limb | mPelvis | avatar_mHindLimbsRoot | `-0.200 0.000 0.084` | `-0.200 0.000 0.084` |
| 126 | `mHindLimb1Left` | extended | Limb | mHindLimbsRoot | avatar_mHindLimb1Left | `-0.204 0.129 -0.125` | `-0.204 0.129 -0.125` |
| 127 | `mHindLimb2Left` | extended | Limb | mHindLimb1Left | avatar_mHindLimb2Left | `0.002 -0.046 -0.491` | `0.002 -0.046 -0.491` |
| 128 | `mHindLimb3Left` | extended | Limb | mHindLimb2Left | avatar_mHindLimb3Left | `-0.030 -0.003 -0.468` | `-0.030 -0.003 -0.468` |
| 129 | `mHindLimb4Left` | extended | Limb | mHindLimb3Left | avatar_mHindLimb4Left | `0.112 0.000 -0.061` | `0.112 0.000 -0.061` |
| 130 | `mHindLimb1Right` | extended | Limb | mHindLimbsRoot | avatar_mHindLimb1Right | `-0.204 -0.129 -0.125` | `-0.204 -0.129 -0.125` |
| 131 | `mHindLimb2Right` | extended | Limb | mHindLimb1Right | avatar_mHindLimb2Right | `0.002 0.046 -0.491` | `0.002 0.046 -0.491` |
| 132 | `mHindLimb3Right` | extended | Limb | mHindLimb2Right | avatar_mHindLimb3Right | `-0.030 0.003 -0.468` | `-0.030 0.003 -0.468` |
| 133 | `mHindLimb4Right` | extended | Limb | mHindLimb3Right | avatar_mHindLimb4Right | `0.112 0.000 -0.061` | `0.112 0.000 -0.061` |

## 4. Collision-volume inventory (separate from joints)

The 26 collision volumes are not deform skeleton joints. They must not be inserted into AvatarSkeleton or assigned AvatarJointId values. They may later be represented in a separate collision/physics profile if the product scope requires fitted-mesh collision behavior.

| Source order | Collision volume | Parent joint | group | Position | Rotation | Scale |
|---:|---|---|---|---|---|---|
| 1 | `PELVIS` | mPelvis | Collision | `-0.01 0 -0.02` | `0.000000 8.00000 0.000000` | `0.12 0.16 0.17` |
| 2 | `BUTT` | mPelvis | Collision | `-0.06 0 -0.1` | `0.000000 0.00000 0.000000` | `0.1 0.1 0.1` |
| 3 | `BELLY` | mTorso | Collision | `0.028 0 0.04` | `0.000000 8.00000 0.000000` | `0.09 0.13 0.15` |
| 4 | `LEFT_HANDLE` | mTorso | Collision | `0.0 0.10 0.058` | `0.000000 0.00000 0.000000` | `0.05 0.05 0.05` |
| 5 | `RIGHT_HANDLE` | mTorso | Collision | `0.0 -0.10 0.058` | `0.000000 0.00000 0.000000` | `0.05 0.05 0.05` |
| 6 | `LOWER_BACK` | mTorso | Collision | `0.0 0.0 0.023` | `0.000000 0.00000 0.000000` | `0.09 0.13 0.15` |
| 7 | `CHEST` | mChest | Collision | `0.028 0 0.07` | `0.000000 -10.00000 0.000000` | `0.11 0.15 0.2` |
| 8 | `LEFT_PEC` | mChest | Collision | `0.119 0.082 0.042` | `0.000000 4.29000 0.000000` | `0.05 0.05 0.05` |
| 9 | `RIGHT_PEC` | mChest | Collision | `0.119 -0.082 0.042` | `0.000000 4.29000 0.000000` | `0.05 0.05 0.05` |
| 10 | `UPPER_BACK` | mChest | Collision | `0.0 0.0 0.017` | `0.000000 0.00000 0.000000` | `0.09 0.13 0.15` |
| 11 | `NECK` | mNeck | Collision | `0.0 0 0.02` | `0.000000 0.000000 0.000000` | `0.05 0.06 0.08` |
| 12 | `HEAD` | mHead | Collision | `0.02 0 0.07` | `0.000000 0.000000 0.000000` | `0.11 0.09 0.12` |
| 13 | `L_CLAVICLE` | mCollarLeft | Collision | `0.02 0 0.02` | `0.000000 0.00000 0.000000` | `0.07 0.14 0.05` |
| 14 | `L_UPPER_ARM` | mShoulderLeft | Collision | `0.0 0.12 0.01` | `-5.000000 0.00000 0.000000` | `0.05 0.17 0.05` |
| 15 | `L_LOWER_ARM` | mElbowLeft | Collision | `0.0 0.1 0.0` | `-3.000000 0.00000 0.000000` | `0.04 0.14 0.04` |
| 16 | `L_HAND` | mWristLeft | Collision | `0.01 0.05 0.0` | `-3.000000 0.00000 -10.000000` | `0.05 0.08 0.03` |
| 17 | `R_CLAVICLE` | mCollarRight | Collision | `0.02 0 0.02` | `0.000000 0.00000 0.000000` | `0.07 0.14 0.05` |
| 18 | `R_UPPER_ARM` | mShoulderRight | Collision | `0.0 -0.12 0.01` | `5.000000 0.00000 0.000000` | `0.05 0.17 0.05` |
| 19 | `R_LOWER_ARM` | mElbowRight | Collision | `0.0 -0.1 0.0` | `3.000000 0.00000 0.000000` | `0.04 0.14 0.04` |
| 20 | `R_HAND` | mWristRight | Collision | `0.01 -0.05 0.0` | `3.000000 0.00000 10.000000` | `0.05 0.08 0.03` |
| 21 | `R_UPPER_LEG` | mHipRight | Collision | `-0.02 0.05 -0.22` | `0.000000 0.00000 0.000000` | `0.09 0.09 0.32` |
| 22 | `R_LOWER_LEG` | mKneeRight | Collision | `-0.02 0.0 -0.2` | `0.000000 0.00000 0.000000` | `0.06 0.06 0.25` |
| 23 | `R_FOOT` | mAnkleRight | Collision | `0.077 0.0 -0.041` | `0.000000 10.00000 0.000000` | `0.13 0.05 0.05` |
| 24 | `L_UPPER_LEG` | mHipLeft | Collision | `-0.02 -0.05 -0.22` | `0.000000 0.00000 0.000000` | `0.09 0.09 0.32` |
| 25 | `L_LOWER_LEG` | mKneeLeft | Collision | `-0.02 0.0 -0.2` | `0.000000 0.00000 0.000000` | `0.06 0.06 0.25` |
| 26 | `L_FOOT` | mAnkleLeft | Collision | `0.077 0.0 -0.041` | `0.000000 10.00000 0.000000` | `0.13 0.05 0.05` |

## 5. Bento attachment points 41–55 — Viewer-resolved mapping

The Project Bento guide establishes the public attachment-point names and numeric IDs. For actual Viewer socket resolution, the pinned official Viewer configuration `indra/newview/character/avatar_lad.xml` at commit `477f45be8c7d9ed129074ebdc330647bd2e613f6` is the more precise source: each attachment point has one `joint`, a local `position`, a `rotation`, and first-person visibility metadata.

These are source attachment-point identities, not joint IDs. The table below records the Viewer configuration rather than paraphrasing the guide's descriptive prose.

| Attachment point | Source number | Viewer joint | Local position | Local rotation | First-person visible |
|---|---:|---|---|---|---|
| Left Ring Finger | 41 | `mHandRing1Left` | `-0.006 0.019 -0.002` | `0 0 0` | Yes |
| Right Ring Finger | 42 | `mHandRing1Right` | `-0.006 -0.019 -0.002` | `0 0 0` | Yes |
| Tail Base | 43 | `mTail1` | `0 0 0` | `0 0 0` | Yes |
| Tail Tip | 44 | `mTail6` | `-0.025 0 0` | `0 0 0` | Yes |
| Left Wing | 45 | `mWing4Left` | `0 0 0` | `0 0 0` | Yes |
| Right Wing | 46 | `mWing4Right` | `0 0 0` | `0 0 0` | Yes |
| Jaw | 47 | `mFaceJaw` | `0 0 0` | `0 0 0` | No |
| Alt Left Ear | 48 | `mFaceEar1Left` | `0 0 0` | `0 0 0` | No |
| Alt Right Ear | 49 | `mFaceEar1Right` | `0 0 0` | `0 0 0` | No |
| Alt Left Eye | 50 | `mFaceEyeAltLeft` | `0 0 0` | `0 0 0` | No |
| Alt Right Eye | 51 | `mFaceEyeAltRight` | `0 0 0` | `0 0 0` | No |
| Tongue | 52 | `mFaceTongueTip` | `0 0 0` | `0 0 0` | No |
| Groin | 53 | `mGroin` | `0 0 0` | `0 0 0` | Yes |
| Left Hind Foot | 54 | `mHindLimb4Left` | `0 0 0` | `0 0 0` | Yes |
| Right Hind Foot | 55 | `mHindLimb4Right` | `0 0 0` | `0 0 0` | Yes |

**Source reconciliation:** the guide's prose describes some associations as paired (for example, both ring-finger joints under the left ring-finger entry and both ear joints under the left alt-ear entry). The pinned Viewer attachment configuration resolves 41 and 42 separately to the left and right ring joints, and 48 and 49 separately to `mFaceEar1Left` and `mFaceEar1Right`. UVW must preserve the Viewer-resolved one-point/one-joint mapping above for this pinned compatibility profile; do not derive socket transforms from the guide prose alone.

Sources: [Project Bento Skeleton Guide](https://wiki.secondlife.com/wiki/Project_Bento_Skeleton_Guide); [pinned Viewer avatar_lad.xml](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_lad.xml).

The guide also documents that rigged content may omit unused/missing bones from its skinning data. A per-Mesh-Part partial joint palette is therefore a normal case, not an invalid incomplete skeleton.

## 6. Reconciliation findings and cautions

1. The pinned Viewer XML declares 133 bones, of which 26 carry `support="base"` and 107 carry `support="extended"`; it separately declares 26 collision volumes.
2. The 26 historical base names also retain identical `pos`, `pivot`, `rot` and `scale` attribute strings between the 2013 and 2026 snapshots. However, the parent of `mTorso` changed from `mPelvis` to `mSpine2`, and the parent of `mChest` changed from `mTorso` to `mSpine4`, reflecting the inserted `mSpine1`–`mSpine4` joints. A Legacy-profile conversion must collapse those intermediate local transforms into the retained child transforms; deleting the four joints without transform composition changes the hierarchy's absolute bind result. A source-data calculation that sums the hierarchical local `pos` translations found no absolute-translation differences for any of the 26 base joints: `mTorso` is `(0, 0, 1.151)` in both snapshots and `mChest` is `(-0.015, 0, 1.356)` in both. This verifies the base-joint bind translations, not a full runtime matrix/deformation test; matrix convention and complete bind-pose equivalence still require the planned Viewer-compatible fixture.
3. The official Bento guide states “106 new bones”. The count 107 in the XML's `extended` attribute must not be reported as “107 Bento bones” without historical/source reconciliation.
4. The SL Mesh Asset Format page documents a legacy skin joint-name subset and 0–31 joint indices in its encoded mesh format. That page may not fully enumerate later Bento extensions. It must not be used as the sole complete skeleton inventory.
5. Attachment-point numbers and joint names belong to separate identity domains.
6. Collision-volume names (for example `PELVIS`, `CHEST`, `HEAD`) are not AvatarJointId values.
7. XML source order, source names and aliases are not UVW stable IDs.
8. This inventory does not define a final SL Legacy subset, Bento-only subset, required-joint policy, or stable UVW numeric IDs. Those remain architecture decisions.

### 6.1. 2016 Bento candidate to current Viewer evolution

A direct name/parent comparison was performed against the official Viewer XML at the 2016-03-01 candidate commit `789aa5e742c4f4d322576dda91d281a4487884a8` and the current pinned commit `477f45be8c7d9ed129074ebdc330647bd2e613f6`. Both files were parsed as nested XML bone hierarchies; the results below are source-extraction findings.

| Measure | 2016 candidate | Current pinned Viewer |
|---|---:|---:|
| Bone elements | 123 | 133 |
| `support="base"` | 26 | 26 |
| `support="extended"` | 97 | 107 |

The current file has 20 names not present in the 2016 candidate:

- Face: `mFaceCheekLowerLeft`, `mFaceCheekUpperLeft`, `mFaceCheekLowerRight`, `mFaceCheekUpperRight`, `mFaceChin`, `mFaceTeethLower`, `mFaceJawShaper`, `mFaceNoseBase`, `mFaceTeethUpper`, `mFaceEyecornerInnerLeft`, `mFaceEyecornerInnerRight`, `mFaceNoseBridge`.
- Hind limbs: `mHindLimb1Left`–`mHindLimb4Left` and `mHindLimb1Right`–`mHindLimb4Right`.

The current file no longer contains these 10 candidate names:

- Face: `mFaceCheekUpperInnerLeft`, `mFaceCheekUpperOuterLeft`, `mFaceCheekUpperInnerRight`, `mFaceCheekUpperOuterRight`.
- Hind limbs: `mHindLimbs1Left`, `mHindLimbs2Left`, `mHindLimbs3Left`, `mHindLimbs1Right`, `mHindLimbs2Right`, `mHindLimbs3Right`.

The net difference is +10 nodes, but it is not a simple append-only extension: the hind-limb names were reorganized, face joints were replaced/expanded, and nine existing mouth/face joints changed parent:

| Joint | 2016 parent | Current parent |
|---|---|---|
| `mFaceLipLowerLeft` | `mFaceJaw` | `mFaceTeethLower` |
| `mFaceLipLowerRight` | `mFaceJaw` | `mFaceTeethLower` |
| `mFaceLipLowerCenter` | `mFaceJaw` | `mFaceTeethLower` |
| `mFaceTongueBase` | `mFaceJaw` | `mFaceTeethLower` |
| `mFaceLipUpperLeft` | `mFaceRoot` | `mFaceTeethUpper` |
| `mFaceLipUpperRight` | `mFaceRoot` | `mFaceTeethUpper` |
| `mFaceLipCornerLeft` | `mFaceRoot` | `mFaceTeethUpper` |
| `mFaceLipCornerRight` | `mFaceRoot` | `mFaceTeethUpper` |
| `mFaceLipUpperCenter` | `mFaceRoot` | `mFaceTeethUpper` |

This comparison is a change inventory, not a classification of every changed node as a Bento addition. It establishes that the 2016 candidate cannot be used as the current canonical source without explicit alias/rename and hierarchy migration rules. Any migration must preserve source provenance and must not silently reinterpret old joint names.

Pinned comparison sources: [2016 candidate XML](https://github.com/secondlife/viewer/blob/789aa5e742c4f4d322576dda91d281a4487884a8/indra/newview/character/avatar_skeleton.xml); [current Viewer XML](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_skeleton.xml).

## 7. Required next verification

Before generating a committed UVW joint-ID registry:

- Use the 2013 snapshot as the historical 26-name base candidate; compare the pinned XML with Bento release/history and viewer source to distinguish Bento additions from later extended joints.
- Confirm the currently supported Viewer skeleton parsing rules for `support`, aliases, parent links, and collision volumes.
- Verify attachment point numeric IDs and their actual anchor resolution in Viewer source.
- Compare representative SL DAE and simulator-produced mesh skin blocks, especially partial `joint_names`, inverse-bind matrices, alternate inverse-bind matrices and pelvis offset.
- Only then freeze `AvatarJointId`, `AttachmentPointId`, required/optional capabilities and migration rules.

## 8. Source references

- [Pinned Viewer skeleton XML](https://github.com/secondlife/viewer/blob/477f45be8c7d9ed129074ebdc330647bd2e613f6/indra/newview/character/avatar_skeleton.xml)
- [Project Bento Skeleton Guide](https://wiki.secondlife.com/wiki/Project_Bento_Skeleton_Guide)
- [SL Mesh Asset Format](https://wiki.secondlife.com/wiki/Mesh/Mesh_Asset_Format)
- [Uploading and wearing a rigged mesh](https://wiki.secondlife.com/wiki/Mesh/Uploading_and_wearing_a_rigged_mesh)

No UVW source code, canonical bone table, stable IDs or runtime behavior was changed by this extraction.
