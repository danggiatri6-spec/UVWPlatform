cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_core VERSION 0.1.0 LANGUAGES CXX)

option(UVW_AVATAR_BUILD_TESTS "Build uvw_avatar_core unit tests" ON)

find_package(glm CONFIG REQUIRED)

add_library(uvw_avatar_core STATIC
    src/Transform.cpp
    src/SkeletonDefinition.cpp
    src/HumanoidMapping.cpp
    src/BindPose.cpp
    src/PoseBuffer.cpp
    src/SkeletonValidator.cpp
    src/CanonicalBoneRegistry.cpp
    src/CanonicalReferencePose.cpp
)

add_library(uvw::avatar_core ALIAS uvw_avatar_core)

target_compile_features(uvw_avatar_core PUBLIC cxx_std_20)
set_target_properties(uvw_avatar_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# Use radians in GLM; do NOT force GLM_FORCE_DEPTH_ZERO_TO_ONE or rely on
# GLM_FORCE_XYZW_ONLY for quaternion memory layout.
target_compile_definitions(uvw_avatar_core PUBLIC GLM_FORCE_RADIANS)

target_include_directories(uvw_avatar_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(uvw_avatar_core PUBLIC glm::glm)

if(MSVC)
    target_compile_options(uvw_avatar_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_avatar_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_AVATAR_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_avatar_core_tests
        tests/AvatarCoreTests.cpp
        tests/CanonicalRegistryTests.cpp
    )
    target_link_libraries(uvw_avatar_core_tests PRIVATE uvw::avatar_core Catch2::Catch2WithMain)
    target_compile_features(uvw_avatar_core_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_avatar_core_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_avatar_core_tests COMMAND uvw_avatar_core_tests)

    # Compile the complete public header surface as a downstream consumer would.
    # This target deliberately does not depend on Catch2.
    add_executable(uvw_avatar_core_api_compatibility
        tests/PublicApiCompatibility.cpp
    )
    target_link_libraries(uvw_avatar_core_api_compatibility PRIVATE uvw::avatar_core)
    target_compile_features(uvw_avatar_core_api_compatibility PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_avatar_core_api_compatibility PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_core_api_compatibility PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME uvw_avatar_core_api_compatibility
        COMMAND uvw_avatar_core_api_compatibility
    )
endif()
