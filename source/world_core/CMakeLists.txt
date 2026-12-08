cmake_minimum_required(VERSION 3.24)
project(uvw_world_core VERSION 0.1.0 LANGUAGES CXX)

option(UVW_WORLD_CORE_BUILD_TESTS "Build uvw_world_core unit tests" ON)
option(UVW_WORLD_CORE_BUILD_HEADLESS "Build the standalone headless world runtime smoke executable" ON)

find_package(glm CONFIG REQUIRED)

if(UVW_WORLD_CORE_BUILD_TESTS)
    enable_testing()
endif()

add_library(uvw_world_core STATIC
    src/WorldEntityStore.cpp
    src/WorldRuntime.cpp
    src/WorldPosition.cpp
    src/WorldTransform.cpp
)
add_library(uvw::world_core ALIAS uvw_world_core)

target_compile_features(uvw_world_core PUBLIC cxx_std_20)
set_target_properties(uvw_world_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_compile_definitions(uvw_world_core PUBLIC GLM_FORCE_RADIANS)
target_include_directories(uvw_world_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(uvw_world_core PUBLIC glm::glm)

if(MSVC)
    target_compile_options(uvw_world_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_world_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_WORLD_CORE_BUILD_HEADLESS)
    add_executable(uvw_world_core_headless examples/HeadlessWorldSmoke.cpp)
    target_link_libraries(uvw_world_core_headless PRIVATE uvw::world_core)
    target_compile_features(uvw_world_core_headless PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_world_core_headless PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_world_core_headless PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    if(UVW_WORLD_CORE_BUILD_TESTS)
        add_test(NAME uvw_world_core_headless_smoke COMMAND uvw_world_core_headless)
    endif()
endif()

if(UVW_WORLD_CORE_BUILD_TESTS)
    find_package(Catch2 CONFIG REQUIRED)
    add_executable(uvw_world_core_tests tests/WorldCoreTests.cpp)
    target_link_libraries(uvw_world_core_tests PRIVATE uvw::world_core Catch2::Catch2WithMain)
    target_compile_features(uvw_world_core_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_world_core_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_world_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME uvw_world_core_tests COMMAND uvw_world_core_tests)
endif()
