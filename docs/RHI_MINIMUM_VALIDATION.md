# RHI 涓庢覆鏌撳悗绔渶灏忛獙璇佺姸鎬佹姤鍛?(`RHI_MINIMUM_VALIDATION.md`)

> **閲岀▼纰?*锛歎VW Milestone 2A-1
> **鏍稿績缁撹**锛氬綋鍓?**RHI 灏氭湭鏈€缁堥攣瀹?*锛沄ulkan 1.3 淇濇寔涓?*棣栭€夋妧鏈柟鍚?*锛岄渶瀹屾垚鏈€灏忔覆鏌撳師鍨嬪疄娴嬪悗鍐嶄緷鎹?`ADR-003` 鎷嶆澘銆?
---

## 涓€銆佺幇鏈夋覆鏌撳悗绔湡瀹炵姸鎬佺洏鐐?
| 鍚庣 / 鏂规 | 浠撳簱浣嶇疆 | 瀹為檯鐘舵€佸垎绫?| 渚濇嵁涓庤鏄?|
| :--- | :--- | :--- | :--- |
| **Overte OpenGL 鍚庣 (`gpu-gl` / `gpu-gl-common`)** | `K:\UVW\reference\overte\libraries\gpu-gl*` | **宸茬粡杩愯鐨勬覆鏌撳悗绔?*锛圤verte 鍘熺敓榛樿锛?br>*(鏈満鏈瀯寤鸿繍琛岋紝鐘舵€佷负銆愭簮浠ｇ爜纭銆?銆愭棤娉曢獙璇併€?* | `reference/overte/CMakeLists.txt` L92 榛樿鍚敤 `"OpenGL"`锛孫verte 鎵€鏈夋覆鏌撶壒鎬у潎浠ユ鍚庣涓哄熀鍑嗐€?|
| **Overte Vulkan 瀹為獙鍚庣 (`gpu-vk` / `vk`)** | `K:\UVW\reference\overte\libraries\gpu-vk\` | **宸叉湁浣嗘湭瀹屽叏鎺ュ叆/鏈畬宸ョ殑鍚庣**銆愭簮浠ｇ爜纭銆?| `CMakeLists.txt` L151鈥?54 铏藉厑璁?`-DOVERTE_RENDERING_BACKEND=Vulkan`锛屼絾浠嶅己鍒朵緷璧?`gpu-gl-common gpu-gl`锛沗VKBackend.h` L31 浠嶅惈 `<glad/glad.h>`锛宍VKBackend.cpp` 瀛樺湪澶ч噺 `VKTODO`/`FIXME`銆?|
| **UVW 鑷爺 `uvw_rhi` (Vulkan 1.3)** | `docs/TECH_STACK.md`銆乣docs/architecture/2030_DESKTOP_FIRST_XR_READY_SPEC.md` | **浠呮湁鏂囨。璁捐锛屽皻鏈疄鐜?*銆愪粎鏂囨。鎻忚堪銆戙€愬皻鏈疄鐜般€?| `K:\UVW\source\` 涓棤浠讳綍 RHI 婧愮爜鎴?CMake Target銆?|
| **DiligentCore / bgfx 鍊欓€夊弬鑰冩簮鐮?* | `K:\OverteNext\DiligentEngine`銆乣K:\OverteNext\bgfx` | **鏈湴瀛樺湪涓婃父鍙傝€冩簮鐮侊紝灏氭湭鍦?UVW 涓帴鍏ラ獙璇?*銆愭簮浠ｇ爜纭銆戙€愬皻鏈疄鐜般€?| 灏氭湭鎸?`RHI_EVALUATION.md` 缂栧啓鏈€灏忎笁瑙掑舰/钂欑毊瀵规瘮鍘熷瀷銆?|

---

## 浜屻€丷HI 鏂囨。鐘舵€佺粺涓€寤鸿锛堜笉淇敼宸插畾 Desktop-First 鏂瑰悜锛?
- **鐜扮姸鍐茬獊**銆愭簮浠ｇ爜纭銆戯細
  - `2030_DESKTOP_FIRST_XR_READY_SPEC.md` 涓?`TECH_STACK.md` 灏?`Vulkan 1.3` 鍐欏叆鈥滃喕缁撻€夊瀷 / 涓诲悗绔€濓紱
  - `ARCHITECTURE_DECISIONS.md` (`ADR-003`) 涓?`RHI_EVALUATION.md` 瑕佹眰鍦ㄥ畬鎴愭渶灏忓師鍨嬮獙璇佸墠**鏆備笉閿佸畾鏈€缁?RHI**锛堜笁閫変竴锛歚DiligentCore` / `bgfx` / 鑷爺 Vulkan 1.3锛夈€?- **缁熶竴鍙ｅ緞**锛?  - 淇濈暀 **Desktop-First, XR-Ready** 涓?**浠?Vulkan 1.3 涓洪閫夊浘褰㈡柟鍚戯紙Preferred Direction锛?* 涓嶅彉锛?  - 灏嗏€滄渶缁堥攣瀹?`uvw_rhi` 瀹炵幇鏂规鈥濇槑纭负 **Milestone 2A-2 鏈€灏忓師鍨嬮獙璇佸悗鐨勯棬绂佸喅绛?*銆?
---

## 涓夈€佷笅涓€闃舵 RHI 鏈€灏忛獙璇佽鍒掞紙鍓嶇疆闂ㄧ锛?
鍦ㄨ繘鍏ュ畬鏁?`PC Viewer` 涔嬪墠锛屾寜 `RHI_EVALUATION.md` 鎵ц鏈€灏忓姣旈獙璇侊細
1. **楠岃瘉杈撳叆**锛氱洿鎺ヤ娇鐢?`uvw_avatar_runtime` 杈撳嚭鐨勭湡瀹炰汉浣撶綉鏍笺€?4 楠?`skinMatrices()` 涓庝袱娈靛紡 `HeadSkin`/`BodySkin` 绾圭悊銆?2. **涓ゆ潯楠岃瘉璺緞**锛?   - **璺緞 A**锛氶€氳繃 `AvatarRenderBridge` 鎺ュ叆 Overte 鐜版湁娓叉煋鍣ㄩ獙璇侊紱
   - **璺緞 B**锛氱敤 `SDL3` + Vulkan 1.3锛堟垨 `DiligentCore` Vulkan 鍚庣锛夋惌寤烘渶灏忕嫭绔嬭鍙ｅ師鍨嬶紝楠岃瘉闈欐€?+ 钂欑毊娓叉煋銆佺汗鐞嗕笂浼犱笌甯х巼绋冲畾鎬с€?3. **閿佸畾鏉′欢**锛氬疄娴嬬紪璇戝鏉傚害銆佹樉瀛?绾圭悊涓婁紶璺緞銆佽挋鐨€ц兘涓庡悗鏈?OpenXR 鍙€夋墿灞曞吋瀹规€у悗锛屽啀姝ｅ紡鍏抽棴 `ADR-003` 鎮康銆?
