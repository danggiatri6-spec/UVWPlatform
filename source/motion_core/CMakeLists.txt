cmake_minimum_required(VERSION 3.24)
project(uvw_motion_core VERSION 0.1.0 LANGUAGES CXX)

option(UVW_MOTION_CORE_BUILD_TESTS "Build UVW Motion Core unit tests" ON)

if(NOT TARGET uvw::avatar_core)
    add_subdirectory(../avatar_core avatar_core)
endif()

add_library(uvw_motion_core STATIC
    src/MotionSpec.cpp
)

add_library(uvw::motion_core ALIAS uvw_motion_core)

target_compile_features(uvw_motion_core PUBLIC cxx_std_20)
set_target_properties(uvw_motion_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(uvw_motion_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(uvw_motion_core PUBLIC uvw::avatar_core)

if(MSVC)
    target_compile_options(uvw_motion_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_motion_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_MOTION_CORE_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_motion_core_tests tests/MotionSpecTests.cpp)
    target_link_libraries(uvw_motion_core_tests
        PRIVATE uvw::motion_core Catch2::Catch2WithMain)
    target_compile_features(uvw_motion_core_tests PRIVATE cxx_std_20)

    if(MSVC)
        target_compile_options(uvw_motion_core_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_motion_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_motion_core_tests COMMAND uvw_motion_core_tests)
endif()
