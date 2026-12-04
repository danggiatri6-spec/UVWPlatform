cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_import VERSION 0.1.0 LANGUAGES CXX)

option(UVW_AVATAR_IMPORT_BUILD_TESTS "Build uvw_avatar_import unit tests" ON)

if(NOT TARGET uvw::avatar_asset)
    add_subdirectory(../avatar_asset avatar_asset)
endif()
if(NOT TARGET uvw::avatar_runtime)
    add_subdirectory(../avatar_runtime avatar_runtime)
endif()

add_library(uvw_avatar_import STATIC
    src/AvatarAssetBuilder.cpp
    src/GlbImporter.cpp
    src/GlbAnimationDecoder.cpp
    src/BvhAnimationImporter.cpp
    src/AnimationRetargeter.cpp
    src/MockAvatarImporters.cpp
    src/ObjImporter.cpp
)

add_library(uvw::avatar_import ALIAS uvw_avatar_import)

target_compile_features(uvw_avatar_import PUBLIC cxx_std_20)
set_target_properties(uvw_avatar_import PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(uvw_avatar_import
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(uvw_avatar_import PUBLIC uvw::avatar_asset uvw::avatar_runtime)

if(MSVC)
    target_compile_options(uvw_avatar_import PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_avatar_import PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_AVATAR_IMPORT_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_avatar_import_tests
        tests/AvatarImportTests.cpp
        tests/BvhAnimationImporterTests.cpp
        tests/AnimationRetargeterTests.cpp
    )
    target_link_libraries(uvw_avatar_import_tests PRIVATE uvw::avatar_import uvw::avatar_runtime Catch2::Catch2WithMain)
    target_compile_features(uvw_avatar_import_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_avatar_import_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_import_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_avatar_import_tests COMMAND uvw_avatar_import_tests)
endif()
