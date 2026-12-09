cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_inspector VERSION 0.1.0 LANGUAGES CXX)

if(NOT TARGET uvw::avatar_import)
    add_subdirectory(../avatar_import avatar_import)
endif()
if(NOT TARGET uvw::avatar_runtime)
    add_subdirectory(../avatar_runtime avatar_runtime)
endif()

add_executable(avatar-inspector main.cpp)
target_link_libraries(avatar-inspector PRIVATE uvw::avatar_import uvw::avatar_runtime)
target_compile_features(avatar-inspector PRIVATE cxx_std_20)
set_target_properties(avatar-inspector PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(MSVC)
    target_compile_options(avatar-inspector PRIVATE /W4 /permissive-)
else()
    target_compile_options(avatar-inspector PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME avatar_inspector_reports_phase1_animation_defer COMMAND avatar-inspector --mock vrm)
set_tests_properties(avatar_inspector_reports_phase1_animation_defer PROPERTIES
    PASS_REGULAR_EXPRESSION "Animation Clip parsing: omitted in Phase 1"
)
