cmake_minimum_required(VERSION 3.24)
project(on_core VERSION 0.1.0 LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    set(_ON_CORE_BUILD_TESTS_DEFAULT ON)
else()
    set(_ON_CORE_BUILD_TESTS_DEFAULT OFF)
endif()
option(ON_CORE_BUILD_TESTS "Build on_core unit tests" ${_ON_CORE_BUILD_TESTS_DEFAULT})

find_package(glm CONFIG REQUIRED)

add_library(on_core STATIC
    src/Assert.cpp
    src/Clock.cpp
    src/Log.cpp
    src/ResourceId.cpp
)
add_library(on::core ALIAS on_core)
target_compile_features(on_core PUBLIC cxx_std_20)
set_target_properties(on_core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_definitions(on_core PUBLIC GLM_FORCE_RADIANS)
target_include_directories(on_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(on_core PUBLIC glm::glm)

if(MSVC)
    target_compile_options(on_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(on_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(ON_CORE_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)
    find_package(Threads REQUIRED)
    add_executable(on_core_tests tests/OnCoreTests.cpp)
    target_link_libraries(on_core_tests PRIVATE on::core Catch2::Catch2WithMain Threads::Threads)
    target_compile_features(on_core_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(on_core_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(on_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME on_core_tests COMMAND on_core_tests)
endif()
