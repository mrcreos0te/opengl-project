# version 3.11 or later of CMake needed later for installing GoogleTest
# so let's require it now.
cmake_minimum_required(VERSION 3.11-3.18)

project(
    VscodeCmakeHello
    VERSION 0.1
    DESCRIPTION "Small CMake example built with VSCode")

# --- Locate system-installed dependencies ---
# These must be installed via the system package manager (see README.md).
find_package(OpenGL REQUIRED)   # Core OpenGL library
find_package(GLEW REQUIRED)     # OpenGL Extension Wrangler (loads GL function pointers)
find_package(glfw3 3.3 REQUIRED)# Windowing / input / GL context creation

# --- Sub-projects ---
add_subdirectory(hello)   # Utility library (provides generateHelloString)
add_subdirectory(apps)    # Main executable (the OpenGL renderer)
add_subdirectory(glm)     # GLM math library (header-only, embedded in repo)