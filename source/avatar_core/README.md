# `uvw_avatar_core` (Milestone 1A)

独立、纯 C++20、零 Qt / 零 V8 / 零渲染后端依赖的 UVW Universal Avatar 核心数学与骨架基础库。

## 目录结构

- `CMakeLists.txt` — C++20 构建脚本（仅定义 `GLM_FORCE_RADIANS`，不全局强制 `GLM_FORCE_DEPTH_ZERO_TO_ONE`）
- `vcpkg.json` — 依赖清单：`glm` (MIT)、`catch2` (BSL-1.0)
- `include/uvw/avatar/` — 公共头文件：
  - `MathTypes.hpp` (`QuatXYZW`, `toQuatXYZW`, `fromQuatXYZW`, `Transform`)
  - `JointDefinition.hpp` (`JointIndex`, `kInvalidJointIndex`, `JointDefinition`)
  - `SkeletonDefinition.hpp` (`SkeletonDefinition`)
  - `HumanoidBone.hpp` (`HumanoidBone`, `humanoidBoneCount`, `isRequiredHumanoidBone`, `humanoidBoneName`)
  - `HumanoidMapping.hpp` (`HumanoidMapping`)
  - `BindPose.hpp` (`BindPose`)
  - `PoseBuffer.hpp` (`PoseBuffer`)
  - `SkeletonValidator.hpp` (`ValidationResult`, `SkeletonValidator`)
  - `CanonicalBoneTable.generated.hpp`（由 `schema/canonical_bones.json` 自动生成，64 骨）
  - `CanonicalBoneRegistry.hpp` (`MappingRole`, `RigCapabilities`, `CanonicalBoneRegistry`, `CanonicalRigBinding`)
  - `CanonicalReferencePose.hpp` (`CanonicalReferencePose`, `ReferencePoseValidator`)
- `tools/generate_canonical_bones.py` — 标准库 Python 生成器；运行 `python tools/generate_canonical_bones.py` 更新头文件，运行 `python tools/generate_canonical_bones.py --check` 检查 JSON 与生成头文件的一致性。
- `src/` — 对应实现文件（含 `CanonicalBoneRegistry.cpp`, `CanonicalReferencePose.cpp`）
- `tests/` — Catch2 单元测试（`AvatarCoreTests.cpp` + `CanonicalRegistryTests.cpp`），以及独立的 `PublicApiCompatibility.cpp` 下游公共头/API 编译测试。

## 坐标与数学规范（与 `MathTypes.hpp` 一致）

- **坐标系**：右手坐标系，`+Y` 向上，`+Z` 为 Avatar 前方，`+X` 为 Avatar 左侧（`-X` 为右侧），单位米（m），角度弧度（rad）。
- **矩阵与变换**：列主序 `glm::mat4`，列向量右乘（$v' = M \cdot v$），局部矩阵 $M_{\text{local}} = T \cdot R \cdot S$。
- **四元数序列化**：显式使用 `QuatXYZW`（`x, y, z, w`）进行读写转换，不直接转储 `glm::quat` 原始内存。
- **Bind Pose 与 IBM**：$\text{IBM}[i] = (M_{\text{bind\_model}}[i])^{-1}$，$M_{\text{skin}}[i] = M_{\text{current\_model}}[i] \cdot \text{IBM}[i]$。

## 构建与测试（K 盘本地环境）

```powershell
. K:\UVW\tools\uvw_env.ps1
cmake -S K:\UVW\source\avatar_core -B K:\UVW\build\avatar_core -G Ninja `
  -DCMAKE_BUILD_TYPE=RelWithDebInfo `
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ `
  -DCMAKE_TOOLCHAIN_FILE="K:\UVW\tools\vcpkg\scripts\buildsystems\vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-mingw-static -DVCPKG_HOST_TRIPLET=x64-mingw-static
cmake --build K:\UVW\build\avatar_core
ctest --test-dir K:\UVW\build\avatar_core --output-on-failure -V
```
