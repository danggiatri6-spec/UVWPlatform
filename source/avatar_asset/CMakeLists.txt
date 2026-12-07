cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_asset VERSION 0.1.0 LANGUAGES CXX)

option(UVW_AVATAR_ASSET_BUILD_TESTS "Build uvw_avatar_asset unit tests" ON)

if(NOT TARGET uvw::avatar_core)
    add_subdirectory(../avatar_core avatar_core)
endif()

add_library(uvw_avatar_asset STATIC
    src/MeshData.cpp
    src/SkinningData.cpp
    src/MorphTargetData.cpp
    src/UvTriangleRasterizer.cpp
    src/SurfaceMapper.cpp
    src/BaseColorBaker.cpp
    src/SkinUvProfile.cpp
    src/AvatarAssetValidator.cpp
)

add_library(uvw::avatar_asset ALIAS uvw_avatar_asset)

target_compile_features(uvw_avatar_asset PUBLIC cxx_std_20)
set_target_properties(uvw_avatar_asset PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(uvw_avatar_asset
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(uvw_avatar_asset PUBLIC uvw::avatar_core)

if(MSVC)
    target_compile_options(uvw_avatar_asset PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_avatar_asset PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_AVATAR_ASSET_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_avatar_asset_tests tests/AvatarAssetTests.cpp)
    target_link_libraries(uvw_avatar_asset_tests PRIVATE uvw::avatar_asset Catch2::Catch2WithMain)
    target_compile_features(uvw_avatar_asset_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_avatar_asset_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_asset_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_avatar_asset_tests COMMAND uvw_avatar_asset_tests)

    add_executable(uvw_uv_rasterizer_tests tests/UvTriangleRasterizerTests.cpp)
    target_link_libraries(uvw_uv_rasterizer_tests PRIVATE uvw::avatar_asset Catch2::Catch2WithMain)
    target_compile_features(uvw_uv_rasterizer_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_uv_rasterizer_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_uv_rasterizer_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_uv_rasterizer_tests COMMAND uvw_uv_rasterizer_tests)

    add_executable(uvw_surface_mapper_tests tests/SurfaceMapperTests.cpp)
    target_link_libraries(uvw_surface_mapper_tests PRIVATE uvw::avatar_asset Catch2::Catch2WithMain)
    target_compile_features(uvw_surface_mapper_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_surface_mapper_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_surface_mapper_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_surface_mapper_tests COMMAND uvw_surface_mapper_tests)

    add_executable(uvw_base_color_baker_tests tests/BaseColorBakerTests.cpp)
    target_link_libraries(uvw_base_color_baker_tests PRIVATE uvw::avatar_asset Catch2::Catch2WithMain)
    target_compile_features(uvw_base_color_baker_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_base_color_baker_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_base_color_baker_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_base_color_baker_tests COMMAND uvw_base_color_baker_tests)

    add_executable(uvw_skin_uv_profile_tests tests/SkinUvProfileTests.cpp)
    target_link_libraries(uvw_skin_uv_profile_tests PRIVATE uvw::avatar_asset Catch2::Catch2WithMain)
    target_compile_features(uvw_skin_uv_profile_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_skin_uv_profile_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_skin_uv_profile_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_skin_uv_profile_tests COMMAND uvw_skin_uv_profile_tests)
endif()
