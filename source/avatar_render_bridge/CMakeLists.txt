cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_render_bridge VERSION 0.1.0 LANGUAGES CXX)

option(UVW_AVATAR_RENDER_BRIDGE_BUILD_TESTS "Build AvatarRenderBridge unit tests" ON)

if(NOT TARGET uvw::avatar_runtime)
    add_subdirectory(../avatar_runtime avatar_runtime)
endif()

add_library(uvw_avatar_render_bridge STATIC
    src/AvatarRenderBridge.cpp
)

add_library(uvw::avatar_render_bridge ALIAS uvw_avatar_render_bridge)

target_compile_features(uvw_avatar_render_bridge PUBLIC cxx_std_20)
set_target_properties(uvw_avatar_render_bridge PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(uvw_avatar_render_bridge
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(uvw_avatar_render_bridge PUBLIC uvw::avatar_runtime)

if(MSVC)
    target_compile_options(uvw_avatar_render_bridge PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_avatar_render_bridge PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_AVATAR_RENDER_BRIDGE_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_avatar_render_bridge_tests tests/AvatarRenderBridgeTests.cpp)
    target_link_libraries(uvw_avatar_render_bridge_tests
        PRIVATE uvw::avatar_render_bridge Catch2::Catch2WithMain)
    target_compile_features(uvw_avatar_render_bridge_tests PRIVATE cxx_std_20)

    if(MSVC)
        target_compile_options(uvw_avatar_render_bridge_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_avatar_render_bridge_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_avatar_render_bridge_tests COMMAND uvw_avatar_render_bridge_tests)
endif()
