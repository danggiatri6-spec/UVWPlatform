cmake_minimum_required(VERSION 3.24)
project(uvw_v0_viewer VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32)
    return()
endif()

if(NOT TARGET uvw::avatar_runtime)
    add_subdirectory(../avatar_runtime avatar_runtime)
endif()
if(NOT TARGET uvw::avatar_import)
    add_subdirectory(../avatar_import avatar_import)
endif()

add_executable(uvw_v0_viewer WIN32 main.cpp MpFb2Preview.cpp)
target_compile_features(uvw_v0_viewer PRIVATE cxx_std_20)
set_target_properties(uvw_v0_viewer PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_link_libraries(uvw_v0_viewer PRIVATE
    uvw::avatar_runtime
    uvw::avatar_import
    opengl32
    gdi32
    user32
    windowscodecs
    ole32
)

if(MSVC)
    target_compile_options(uvw_v0_viewer PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_v0_viewer PRIVATE -Wall -Wextra -Wpedantic)
    target_link_options(uvw_v0_viewer PRIVATE -static)
endif()

option(UVW_V0_VIEWER_BUILD_TESTS "Build V0 viewer skinning audit tests" ON)
if(UVW_V0_VIEWER_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_v0_viewer_audit_tests tests/V0SkinningAuditTests.cpp)
    target_link_libraries(uvw_v0_viewer_audit_tests
        PRIVATE uvw::avatar_runtime Catch2::Catch2WithMain)
    target_compile_features(uvw_v0_viewer_audit_tests PRIVATE cxx_std_20)
    set_target_properties(uvw_v0_viewer_audit_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    if(MSVC)
        target_compile_options(uvw_v0_viewer_audit_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_v0_viewer_audit_tests PRIVATE -Wall -Wextra -Wpedantic)
        target_link_options(uvw_v0_viewer_audit_tests PRIVATE -static)
    endif()
    add_test(NAME uvw_v0_viewer_audit_tests COMMAND uvw_v0_viewer_audit_tests)
endif()
