cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_workspace VERSION 0.1.0 LANGUAGES CXX)

enable_testing()
# Keep workspace test coverage enabled while on_core itself defaults tests OFF
# when consumed as a subdirectory by an unrelated parent project.
option(ON_CORE_BUILD_TESTS "Build on_core unit tests" ON)
add_subdirectory(on_core)
add_subdirectory(avatar_core)
add_subdirectory(avatar_asset)
add_subdirectory(avatar_runtime)
add_subdirectory(avatar_import)
add_subdirectory(avatar_inspector)
