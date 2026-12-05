cmake_minimum_required(VERSION 3.20)
project(uvw_avatar_animation LANGUAGES CXX)

add_library(uvw_avatar_animation
    src/animation.cpp
    src/animation_graph.cpp
)
add_library(UVW::AvatarAnimation ALIAS uvw_avatar_animation)

target_compile_features(uvw_avatar_animation PUBLIC cxx_std_20)
target_include_directories(uvw_avatar_animation
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

if(MSVC)
    target_compile_options(uvw_avatar_animation PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_avatar_animation PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(UVW_ANIMATION_BUILD_TESTS "Build Avatar Animation tests" ON)
if(UVW_ANIMATION_BUILD_TESTS)
    enable_testing()

    add_executable(uvw_avatar_animation_tests tests/animation_tests.cpp)
    target_link_libraries(uvw_avatar_animation_tests PRIVATE UVW::AvatarAnimation)
    add_test(NAME uvw_avatar_animation_tests COMMAND uvw_avatar_animation_tests)

    add_executable(uvw_avatar_animation_graph_tests tests/animation_graph_tests.cpp)
    target_link_libraries(uvw_avatar_animation_graph_tests PRIVATE UVW::AvatarAnimation)
    add_test(NAME uvw_avatar_animation_graph_tests COMMAND uvw_avatar_animation_graph_tests)
endif()
