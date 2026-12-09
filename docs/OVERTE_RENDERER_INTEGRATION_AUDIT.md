# Overte Renderer 鎶€鏈皟鏌ヤ笌鎺ュ叆瀹¤鎶ュ憡 (`OVERTE_RENDERER_INTEGRATION_AUDIT.md`)

> **閲岀▼纰?*锛歎VW Milestone 2A-1
> **璋冩煡瀵硅薄**锛歎VW 浠撳簱 (`K:\UVW`) 涓?Overte 婧愮爜 (`K:\UVW\reference\overte`)
> **涓ユ牸澹版槑**锛氭湰鎶ュ憡浠呭仛鎶€鏈皟鏌ワ紝鏈慨鏀?Avatar Runtime 鍏叡鎺ュ彛锛屾湭閲嶆瀯 Overte Renderer锛屾湭閿佸畾灏氭湭楠岃瘉鐨?RHI銆?
---

## 涓€銆丱verte 瀹為檯 Renderer銆佹覆鏌撳悗绔笌鏍稿績鎺ュ彛璋冩煡

### 1. 瀹為檯浣跨敤鐨勬覆鏌撳悗绔?- **OpenGL 涓洪粯璁ゆ縺娲诲悗绔?*锛氥€愭簮浠ｇ爜纭銆?
  鍦?`reference/overte/CMakeLists.txt`锛圠92, L150锛変腑锛宍OVERTE_RENDERING_BACKEND` 榛樿涓?`"OpenGL"`锛岄摼鎺?`gpu-gl-common` 涓?`gpu-gl`銆?- **Vulkan 鍚庣 (`gpu-vk` / `vk`) 澶勪簬鏈畬鎴?瀹為獙鐘舵€?*锛氥€愭簮浠ｇ爜纭銆?
  `reference/overte/CMakeLists.txt`锛圠151鈥?54锛夎櫧鎻愪緵 `OVERTE_RENDERING_BACKEND="Vulkan"` 閫夐」锛屼絾浠嶅悓鏃堕摼鎺?`gpu-gl-common gpu-gl`锛堟敞閲婃槑纭?`# TODO: remove dependencies on gl libraries for Vulkan builds.`锛夛紱`libraries/gpu-vk/src/gpu/vk/VKBackend.h`锛圠31锛変粛鍖呭惈 `<glad/glad.h>`锛屼笖 `VKBackend.cpp` 瀛樺湪澶ч噺 `VKTODO` / `FIXME` / `Q_ASSERT` 璋冭瘯鍗犱綅锛堝 L44, L53, L112, L328锛夈€?
### 2. Overte 鍙緵澶栭儴 Avatar Runtime 鎺ュ叆鐨勭湡瀹炵被涓庢帴鍙?| 灞傜骇 | 婧愭枃浠惰矾寰?| 鏍稿績绫讳笌鍑芥暟 | 瀹炴祴缁撹 |
| :--- | :--- | :--- | :--- |
| **鍦烘櫙涓庝簨鍔¤皟搴?* | `reference/overte/libraries/render/src/render/Scene.h` | `render::Scene`銆乣render::Transaction`锛坄resetItem`銆乣updateItem<T>`銆乣removeItem`锛?| 銆愭簮浠ｇ爜纭銆戞墍鏈夋覆鏌撳璞″垱寤?鏇存柊/閿€姣佸繀椤婚€氳繃 `Transaction` 鎻愪氦鍒版覆鏌撶嚎绋嬨€?|
| **妯″瀷涓庤挋鐨?Payload** | `reference/overte/libraries/render-utils/src/MeshPartPayload.h` | `ModelMeshPartPayload`锛坄updateMeshPart`銆乣updateClusterBuffer(const std::vector<glm::mat4>&)`銆乣setBlendshapeBuffer`銆乣addMaterial`銆乣removeMaterial`锛?| 銆愭簮浠ｇ爜纭銆戞敮鎸佺煩闃佃皟鑹叉澘锛坄glm::mat4`锛変笌鍙屽洓鍏冩暟钂欑毊銆丅lendshape 缂撳啿鍙婂灞傛潗璐ㄦ浛鎹€?|
| **妯″瀷涓庨鏋舵€绘帶** | `reference/overte/libraries/render-utils/src/Model.h`<br>`reference/overte/libraries/avatars-renderer/src/avatars-renderer/SkeletonModel.h` | `Model`锛坄updateClusterMatrices`銆乣updateBlendshapes`銆乣setTextures`锛?br>`SkeletonModel`锛坄updateRig`銆乣initJointStates`锛?| 銆愭簮浠ｇ爜纭銆戝己鑰﹀悎 `QObject`銆乣HFMModel`銆乣Rig` 涓?`GeometryCache` / `TextureCache`銆?|
| **缃戞牸鍑犱綍** | `reference/overte/libraries/graphics/src/graphics/Geometry.h` | `graphics::Mesh`锛坄setVertexBuffer`銆乣addAttribute`銆乣setIndexBuffer`銆乣Mesh::Part`锛?| 銆愭簮浠ｇ爜纭銆戝簳灞傛寔鏈?`gpu::BufferView`锛屽彲鐢?CPU 鍐呭瓨鐩存帴鏋勯€犲苟涓婁紶鑷?GPU銆?|
| **鏉愯川涓庣汗鐞?* | `reference/overte/libraries/graphics/src/graphics/Material.h`<br>`reference/overte/libraries/gpu/src/gpu/Texture.h` | `graphics::Material`銆乣graphics::MaterialLayer`銆乣graphics::MultiMaterial`<br>`gpu::Texture`锛堟敮鎸?`ALBEDO_MAP`銆乣NORMAL_MAP`銆乣METALLIC_MAP`銆乣ROUGHNESS_MAP`锛?| 銆愭簮浠ｇ爜纭銆戞敮鎸?PBR 澶氶€氶亾绾圭悊锛涚汗鐞嗗疄闄呭垱寤轰笌缂撳瓨閫氬父缁忕敱 `TextureCache` / `gpu::Texture::createStrict`銆?|

---

## 浜屻€丱verte 鎺ュ彛鑳藉姏鏍搁獙锛堥拡瀵?UVW 闇€姹傦級

1. **鍔ㄦ€佸垱寤哄拰鏇存柊 Mesh**锛氥€愭簮浠ｇ爜纭銆戝彲閫氳繃鏋勯€?`graphics::Mesh`锛坄setVertexBuffer`銆乣addAttribute`銆乣setIndexBuffer`锛夊苟灏佽涓?`ModelMeshPartPayload`锛堟垨 `render::Payload`锛夌粡 `Transaction::resetItem` 娉ㄥ叆 `render::Scene`銆?2. **楠ㄩ钂欑毊鍜?Pose 鏇存柊**锛氥€愭簮浠ｇ爜纭銆慲ModelMeshPartPayload::updateClusterBuffer(const std::vector<glm::mat4>&)` 鐩存帴鎺ュ彈鐭╅樀鏁扮粍锛屾棤闇€缁忚繃 Overte `Rig` 姹傝В銆?3. **Morph Target 鏇存柊**锛氥€愭簮浠ｇ爜纭銆慲ModelMeshPartPayload::setBlendshapeBuffer(...)` 鏀寔 GPU Blendshape 缂撳啿锛涙澶栦篃鍙湪 CPU 绔€氳繃 `uvw::runtime::avatar::RuntimeMorphEvaluator` 璁＄畻鍚庢洿鏂?`graphics::Mesh` 椤剁偣缂撳啿锛堜簩閫変竴锛夈€?4. **BaseColor銆丯ormal銆丼pecular/Roughness 绾圭悊缁戝畾涓庡姩鎬佹潗璐ㄦ洿鏂?*锛氥€愭簮浠ｇ爜纭銆戦€氳繃 `graphics::Material` 璁剧疆 `MaterialKey::ALBEDO_MAP`銆乣NORMAL_MAP`銆乣METALLIC_MAP` / `ROUGHNESS_MAP` 瀵瑰簲鐨?`TextureMap`锛屽啀缁?`ModelMeshPartPayload::addMaterial(graphics::MaterialLayer)` / `removeMaterial` 鍔ㄦ€佹浛鎹€?5. **璧勬簮閲婃斁涓庨噸鏂板姞杞?*锛氥€愭簮浠ｇ爜纭銆戦€氳繃 `render::Transaction::removeItem(ItemID)` 浠庡満鏅Щ闄ゅ苟閲婃斁 `std::shared_ptr<graphics::Mesh>` / `gpu::Texture` 寮曠敤銆?
---

## 涓夈€佺湡瀹?GLB / VRM 浜轰綋妯″瀷瀹炴祴妫€鏌?
- **閫夊畾鐪熷疄浜轰綋妯″瀷**锛歚K:\UVW\research\avatar_candidate_audit\ara3dgen\female\ara_female_young_adult.glb`锛坄8,507,080` 瀛楄妭锛岀湡瀹?MakeHuman/Ara3DGen 濂虫€т汉浣擄級銆?- **妯″瀷缁撴瀯瀹炴祴缁撴灉**锛氥€愬疄闄呰繍琛岄獙璇併€戯紙Python 瑙ｆ瀽鍏?GLB JSON chunk锛夛細
  - `GLB version: 2`, `meshes: 1`, `materials: 8`, `textures: 8`, `images: 8`, `skins: 1`锛坄69` joints锛? `total primitives: 8`, `has_targets: True`, **`sparse accessors: 34`**銆?- **褰撳墠 UVW `GlbVrmImporter` 鑳藉惁鐩存帴鍔犺浇骞舵樉绀鸿鐪熷疄妯″瀷锛?*锛?*涓嶈兘**銆傘€愭簮浠ｇ爜纭銆戝叿浣撶己澶遍」锛?  1. **涓嶆敮鎸?`sparse` accessor**锛堣妯″瀷鏈?34 涓?sparse accessor锛岀敤浜?Morph Targets锛夛紱
  2. **涓嶆彁鍙?glTF `targets`锛圡orph Targets锛変笌 `images`/`textures`**锛? 寮犲唴宓岃创鍥惧叏閮ㄨ璺宠繃锛夛紱
  3. **楠ㄩ鍚嶇О鏄犲皠浠呮敮鎸?Canonical 绮剧‘鍖归厤**锛坄matchCanonicalBoneByName`锛夛紝鏃犳硶鏄犲皠璇ユā鍨?69 楠ㄧ殑绗笁鏂瑰懡鍚嶏紝灏嗗鑷?`AvatarAssetValidator` 鎷掔粷锛?  4. **鏃犱换浣曟覆鏌撶獥鍙?妗ユ帴浠ｇ爜**锛屾棤娉曟樉绀恒€?- **Overte 鍘熺敓 `GLTFSerializer` 瀹炴祴鐘舵€?*锛?  - 銆愭簮浠ｇ爜纭銆慲reference/overte/libraries/model-serializers/src/GLTFSerializer.cpp` 鍩轰簬 `cgltf` 瑙ｆ瀽缂撳啿鍖恒€佽挋鐨笌 Morph Target锛屽叿澶囧姞杞?GLB 鐨勫簳灞傞€昏緫锛?  - 銆愭棤娉曢獙璇併€戞湰鏈烘湭鏋勫缓瀹屾暣 Overte 瀹㈡埛绔彲鎵ц绋嬪簭锛堜緷璧?Conan + Qt锛夛紝鏁呮湭鍦ㄦ湰鏈哄疄闄呭惎鍔?Overte 绐楀彛鏄剧ず璇ユā鍨嬨€?
---

## 鍥涖€丮ilestone 2A-1 浜斿ぇ鏍稿績闂鐩寸瓟

1. **AvatarRenderBridge 搴旇璋冪敤 Overte 鐨勫摢浜涚湡瀹炴帴鍙ｏ紵**
   - `render::Scene` / `render::Transaction`锛坄resetItem`銆乣updateItem`銆乣removeItem`锛夈€乣graphics::Mesh`銆乣graphics::Material` / `graphics::MaterialLayer`銆乣gpu::Texture` 涓?`ModelMeshPartPayload`锛堟垨鍩轰簬 `MeshPartPayload` 鐨勮交閲?`UvwMeshPartPayload`锛夈€?2. **Mesh銆丼keleton銆丳ose銆丮orph銆丮aterial 鍒嗗埆濡備綍鎺ュ叆锛?*
   - 璇﹁ [AVATAR_RENDER_BRIDGE_MAPPING.md](file:///K:/UVW/docs/AVATAR_RENDER_BRIDGE_MAPPING.md)銆?3. **鍝簺鎺ュ彛闇€瑕佺紪鍐?Adapter锛?*
   - 闇€瑕佺紪鍐欙細`MeshData -> graphics::Mesh`銆乣PoseBuffer::skinMatrices() -> ClusterBuffer`銆乣MaterialData + RuntimeSkinOverride -> graphics::Material + gpu::Texture`銆乣MeshMorphDeltaBuffer -> BlendshapeBuffer / 椤剁偣缂撳啿鏇存柊`銆乣HiddenFaceGroup -> 绱㈠紩瀛愰泦鍓旈櫎` 浠ュ強 `render::Scene` 鐢熷懡鍛ㄦ湡绠＄悊鍣ㄣ€?4. **Vulkan/RHI 鐨勫疄闄呯姸鎬佹槸浠€涔堬紵**
   - Overte 榛樿杩愯 **OpenGL** (`gpu-gl`)锛沗gpu-vk` 涓烘湭瀹屾垚瀹為獙浠ｇ爜锛堜粛娣风敤 GL 搴撲笌 `glad.h`锛夛紱UVW 鑷爺 Vulkan 1.3 RHI 鐩墠**浠呮湁鏂囨。璁捐锛屽皻鏈疄鐜?*锛岃瑙?[RHI_MINIMUM_VALIDATION.md](file:///K:/UVW/docs/RHI_MINIMUM_VALIDATION.md)銆?5. **鑳藉惁鏄剧ず涓€涓湡瀹炰汉浣撴ā鍨嬶紵**
   - **褰撳墠涓嶈兘**锛堟棤 `AvatarRenderBridge`銆佹棤鍥剧墖瑙ｇ爜涓婁紶銆佷笖 UVW `GlbVrmImporter` 鏆備笉鏀寔 `ara_female_young_adult.glb` 鐨?34 涓?`sparse` accessor 涓庡唴宓?`images`锛夈€?6. **瀹屾垚鏈€灏忛獙璇侀渶瑕佷慨鏀瑰摢浜涙枃浠讹紵**
   - 浠呴渶鍦ㄦ柊澧炴ˉ鎺ユā鍧楋紙濡?`source/avatar_render_bridge/`锛変笌鏈€灏忔祴璇曞涓讳腑缂栧啓 Adapter 涓庡浘鐗囧姞杞藉櫒锛屼互鍙婅ˉ榻?`GlbVrmImporter` 鐨?`sparse` accessor / `images` 鎻愬彇锛?*鏃犻渶淇敼 `uvw::avatar` / `uvw::asset` / `uvw::runtime::avatar` 鍏叡鎺ュ彛**銆?
