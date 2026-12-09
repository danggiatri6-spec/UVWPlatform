# `AvatarRenderBridge` 涓?Overte Backend 鎺ュ彛鏄犲皠鏂规 (`AVATAR_RENDER_BRIDGE_MAPPING.md`)

> **閲岀▼纰?*锛歎VW Milestone 2A-1
> **璁捐鍘熷垯**锛氫笉淇敼 `uvw::avatar` / `uvw::asset` / `uvw::runtime::avatar` 鍏叡鎺ュ彛锛涙墍鏈夎浆鎹㈤€昏緫灏佽鍦ㄧ嫭绔嬬殑 `AvatarRenderBridge` Adapter 灞備腑銆?
---

## 涓€銆佹牳蹇冩暟鎹槧灏勮〃

| UVW 婧愭暟鎹?(`uvw::asset` / `uvw::runtime::avatar`) | Overte 鐩爣绫诲瀷 (`graphics` / `gpu` / `render-utils`) | 鏄犲皠鏂瑰紡 | 澶囨敞涓庣姸鎬?|
| :--- | :--- | :--- | :--- |
| `MeshData` (`positions`, `normals`, `tangents`, `texCoords0/1`, `indices`, `submeshes`) | `graphics::Mesh` + `graphics::Mesh::Part` | **闇€缂栧啓 Adapter** | 灏嗗垎鏁扮粍灞炴€э紙SoA锛夎浆涓?`gpu::BufferView`锛圫lot: `POSITION`, `NORMAL`, `TANGENT`, `TEXCOORD0`, `TEXCOORD1`锛夊強 `Index` 缂撳啿锛涙寜 `submeshes` 鐢熸垚 `Mesh::Part`銆傘€愭簮浠ｇ爜纭銆?|
| `SkinningData`锛圕SR 鍙橀暱 `JointIndex` + `weight`锛?| `graphics::Mesh` 椤剁偣灞炴€?`SKIN_CLUSTER_INDEX` / `SKIN_CLUSTER_WEIGHT` | **闇€缂栧啓 Adapter** | UVW 鏀寔鍙橀暱褰卞搷鏁帮紙濡?6 楠ㄩ/椤剁偣锛夛紝闇€鍦?Adapter 涓埅鏂?褰掍竴鍖栦负 Overte 鐫€鑹插櫒绾﹀畾鐨勬瘡椤剁偣 4 楠ㄩ锛坄glm::u16vec4` + `glm::vec4`锛夈€傘€愭簮浠ｇ爜纭銆?|
| `AvatarInstance::poseState().poseBuffer().skinMatrices()` (`std::span<const glm::mat4>`) | `ModelMeshPartPayload::updateClusterBuffer(const std::vector<glm::mat4>&)` | **鍑犱箮鐩存帴鏄犲皠** | 鍧囦负鍒椾富搴?`glm::mat4`锛岀洿鎺ユ瀯閫?`std::vector<glm::mat4>` 鎻愪氦鑷?`Transaction::updateItem`銆傘€愭簮浠ｇ爜纭銆?|
| `RuntimeMorphEvaluator::evaluateMeshDeltas()` (`MeshMorphDeltaBuffer`) | `ModelMeshPartPayload::setBlendshapeBuffer(...)` **鎴?* CPU 鏇存柊 `graphics::Mesh` 椤剁偣缂撳啿 | **闇€缂栧啓 Adapter** | 鏂规 A锛堟帹鑽愭渶灏忛獙璇侊級锛欳PU 绔悎骞?Morph 澧為噺鍚庢洿鏂板姩鎬?`gpu::Buffer`锛涙柟妗?B锛氭墦鍖呬负 Overte `BlendshapeOffset` 缂撳啿銆傘€愭簮浠ｇ爜纭銆?|
| `ClothingFitEvaluator::evaluateClothingMesh()` (`std::vector<glm::vec3>`) | 鏈嶈瀛愮綉鏍?`graphics::Mesh` 鍔ㄦ€侀《鐐圭紦鍐?| **闇€缂栧啓 Adapter** | 浣撳瀷 Morph 鍙樺寲鏃舵洿鏂版湇瑁呴《鐐圭紦鍐插苟閲嶇畻灞€閮ㄥ寘鍥寸洅銆傘€愭簮浠ｇ爜纭銆?|
| `AppearanceEntry::hiddenFaceGroups` (`HiddenFaceGroup`) | `graphics::Mesh::Part` 绱㈠紩鍖洪棿瑁佸壀 | **闇€缂栧啓 Adapter** | 绌挎埓琛ｇ墿鏃惰烦杩?閲嶇紪琚伄鎸＄殑韬綋绱㈠紩鍖洪棿銆傘€愭簮浠ｇ爜纭銆?|
| `MaterialData` (`MaterialSemanticRole`, PBR 鍥犲瓙, `TextureRef`) + `RuntimeSkinOverride` | `graphics::Material` + `graphics::MaterialLayer` + `gpu::Texture` | **闇€缂栧啓 Adapter** | PBR `metallicFactor` / `roughnessFactor` 鐩存帴鏄犲皠锛沗RuntimeSkinOverride` 瑙﹀彂 `TextureCache` / 鍥剧墖瑙ｇ爜鍔犺浇鏂?`gpu::Texture` 骞堕€氳繃 `addMaterial` 瑕嗙洊瀵瑰簲 `Part`銆傘€愭簮浠ｇ爜纭銆?|
| `AvatarInstance` 鐢熷懡鍛ㄦ湡锛坄create` / `destroy`锛?| `render::Scene` + `render::Transaction`锛坄resetItem` / `removeItem`锛?| **闇€缂栧啓 Adapter** | 姣忎釜 `AvatarInstance` 缁存姢涓€缁?`render::ItemID`锛涢攢姣佹垨绉诲姩閲嶇疆鏃堕€氳繃 `Transaction::removeItem` 閲婃斁娓叉煋椤广€傘€愭簮浠ｇ爜纭銆?|

---

## 浜屻€佽皟鐢ㄥ叧绯伙紙姣忓抚鏇存柊闂幆锛?
1. **鍒濆鍖栵紙鍒涘缓瀹炰緥鏃讹級**锛?   - `AvatarRenderBridge::attach(const AvatarInstance&)` 璇诲彇 `asset()` 鐨?`meshes`銆乣skinning`銆乣materials`锛?   - 鐢熸垚 `graphics::Mesh` 涓庡垵濮?`graphics::MaterialLayer`锛岄€氳繃 `render::Transaction::resetItem` 娉ㄥ唽鍒?`render::Scene`銆?2. **姣忓抚鏇存柊锛圥ose / Morph / Skin 鍙樺寲鏃讹級**锛?   - 濮挎€佹洿鏂帮細`poseState().poseBuffer().skinMatrices()` 鈫?`Transaction::updateItem<ModelMeshPartPayload>` 鈫?`payload.updateClusterBuffer(matrices)`锛?   - 鎹㈣偆鏇存柊锛氭娴?`appearanceState().skinOverrides()` 鍙樻洿 鈫?瑙ｇ爜绾圭悊涓?`gpu::Texture` 鈫?鏇存柊 `graphics::MaterialLayer`锛?   - Morph/鏈嶈鏇存柊锛氳皟鐢?`evaluateMorphDeltas()` / `evaluateClothingPositions()` 鈫?鏇存柊瀵瑰簲鍔ㄦ€侀《鐐圭紦鍐层€?3. **閿€姣侊紙`!inst.isReady()` 鏃讹級**锛?   - 鎻愪氦 `Transaction::removeItem(itemId)` 娓呯悊 GPU 璧勬簮寮曠敤銆?
