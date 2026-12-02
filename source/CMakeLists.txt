cmake_minimum_required(VERSION 3.24)
project(uvw_avatar_workspace VERSION 0.1.0 LANGUAGES CXX)

enable_testing()
add_subdirectory(avatar_core)
add_subdirectory(avatar_asset)
add_subdirectory(avatar_runtime)
add_subdirectory(avatar_import)
add_subdirectory(avatar_inspector)
