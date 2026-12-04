cmake_minimum_required(VERSION 3.24)
project(uvw_v0_viewer VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32)
    return()
endif()

if(NOT TARGET uvw::avatar_runtime)
    add_subdirectory(../avatar_runtime avatar_runtime)
endif()

add_executable(uvw_v0_viewer WIN32 main.cpp)
target_compile_features(uvw_v0_viewer PRIVATE cxx_std_20)
set_target_properties(uvw_v0_viewer PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_link_libraries(uvw_v0_viewer PRIVATE
    uvw::avatar_runtime
    opengl32
    gdi32
    user32
)

if(MSVC)
    target_compile_options(uvw_v0_viewer PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_v0_viewer PRIVATE -Wall -Wextra -Wpedantic)
endif()
