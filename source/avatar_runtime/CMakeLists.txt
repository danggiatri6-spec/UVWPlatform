cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_runtime VERSION 0.1.0 LANGUAGES CXX)

option(UVW_AVATAR_RUNTIME_BUILD_TESTS "Build uvw_avatar_runtime unit tests" ON)

if(NOT TARGET uvw::avatar_asset)
    add_subdirectory(../avatar_asset avatar_asset)
endif()

add_library(uvw_avatar_runtime STATIC
    src/AnimationClip.cpp
    src/AnimationGraph.cpp
    src/AnimationGraphPlayer.cpp
    src/AnimationPlayer.cpp
    src/AvatarInstance.cpp
    src/AvatarSaveData.cpp
    src/ClothingFitEvaluator.cpp
    src/FacialAnimator.cpp
    src/RuntimeAppearanceState.cpp
    src/RuntimeMorphEvaluator.cpp
    src/RuntimeMorphState.cpp
    src/RuntimePoseState.cpp
    src/SkeletonProfile.cpp
    src/SkinPackage.cpp
)

add_library(uvw::avatar_runtime ALIAS uvw_avatar_runtime)

target_compile_features(uvw_avatar_runtime PUBLIC cxx_std_20)
set_target_properties(uvw_avatar_runtime PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(uvw_avatar_runtime
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(uvw_avatar_runtime PUBLIC uvw::avatar_asset)

if(MSVC)
    target_compile_options(uvw_avatar_runtime PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_avatar_runtime PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_AVATAR_RUNTIME_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_avatar_runtime_tests tests/AvatarRuntimeTests.cpp)
    target_link_libraries(uvw_avatar_runtime_tests PRIVATE uvw::avatar_runtime Catch2::Catch2WithMain)
    target_compile_features(uvw_avatar_runtime_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_avatar_runtime_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_runtime_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_avatar_runtime_tests COMMAND uvw_avatar_runtime_tests)

    add_executable(uvw_avatar_retarget_tests tests/SkeletonProfileTests.cpp)
    target_link_libraries(uvw_avatar_retarget_tests PRIVATE uvw::avatar_runtime Catch2::Catch2WithMain)
    target_compile_features(uvw_avatar_retarget_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_avatar_retarget_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_retarget_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME uvw_avatar_retarget_tests COMMAND uvw_avatar_retarget_tests)
endif()
