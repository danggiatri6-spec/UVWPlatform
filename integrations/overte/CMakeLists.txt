cmake_minimum_required(VERSION 3.24)
project(uvw_overte_integration VERSION 0.1.0 LANGUAGES CXX)

option(UVW_OVERTE_POSE_BRIDGE_BUILD_TESTS "Build Overte pose bridge unit tests" ON)

if(NOT TARGET uvw::avatar_runtime)
    add_subdirectory(../../source/avatar_runtime avatar_runtime)
endif()

if(NOT TARGET uvw::world_core)
    add_subdirectory(../../source/world_core world_core)
endif()

add_library(uvw_overte_pose_bridge STATIC
    src/OvertePoseBridge.cpp
)

add_library(uvw::overte_pose_bridge ALIAS uvw_overte_pose_bridge)

target_compile_features(uvw_overte_pose_bridge PUBLIC cxx_std_20)
set_target_properties(uvw_overte_pose_bridge PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(uvw_overte_pose_bridge
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(uvw_overte_pose_bridge PUBLIC uvw::avatar_runtime)

if(MSVC)
    target_compile_options(uvw_overte_pose_bridge PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_overte_pose_bridge PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_OVERTE_POSE_BRIDGE_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)

    add_executable(uvw_overte_adapter_tests tests/OvertePoseBridgeTests.cpp)
    target_link_libraries(uvw_overte_adapter_tests
        PRIVATE uvw::overte_pose_bridge Catch2::Catch2WithMain)
    target_compile_features(uvw_overte_adapter_tests PRIVATE cxx_std_20)

    if(MSVC)
        target_compile_options(uvw_overte_adapter_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_overte_adapter_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME uvw_overte_adapter_tests COMMAND uvw_overte_adapter_tests)
endif()

add_library(uvw_overte_world_adapter STATIC
    src/OverteRegionCoordinates.cpp
    src/OverteEntityId.cpp
    src/OvertePlayerSessionRegistry.cpp
    src/OverteEntityTreeProjectionPlanner.cpp
    src/OverteEntityTreeProjectionExecutor.cpp
)
add_library(uvw::overte_world_adapter ALIAS uvw_overte_world_adapter)
target_compile_features(uvw_overte_world_adapter PUBLIC cxx_std_20)
target_include_directories(uvw_overte_world_adapter
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(uvw_overte_world_adapter PUBLIC uvw::world_core)
if(MSVC)
    target_compile_options(uvw_overte_world_adapter PRIVATE /W4 /permissive-)
else()
    target_compile_options(uvw_overte_world_adapter PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UVW_OVERTE_POSE_BRIDGE_BUILD_TESTS)
    add_executable(uvw_overte_world_adapter_tests
        tests/OverteRegionCoordinatesTests.cpp
        tests/OverteEntityIdTests.cpp
        tests/OvertePlayerSessionRegistryTests.cpp
        tests/OverteEntityTreeProjectionPlannerTests.cpp
        tests/OverteEntityTreeProjectionExecutorTests.cpp
    )
    target_link_libraries(uvw_overte_world_adapter_tests
        PRIVATE uvw::overte_world_adapter Catch2::Catch2WithMain)
    target_compile_features(uvw_overte_world_adapter_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(uvw_overte_world_adapter_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(uvw_overte_world_adapter_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME uvw_overte_world_adapter_tests COMMAND uvw_overte_world_adapter_tests)
endif()
