# version 3.11 or later of CMake or needed later for installing GoogleTest
# so let's require it now.
cmake_minimum_required(VERSION 3.11-3.18)

project(main)

add_executable(main main.cpp)

# Link order doesn't matter to CMake, but the visibility does:
#   PUBLIC  – propagated to anything that links against `main` (unlikely here,
#             but keeps the option open for test targets).
#   PRIVATE – only needed by main.cpp itself (hello is an internal detail).
target_link_libraries(main
    PUBLIC OpenGL::GL
    PUBLIC GLEW::GLEW
    PUBLIC glfw
    PUBLIC glm
    PRIVATE hello)

# Tell C++ compiler to use C++20 features. We don't actually use any of them.
target_compile_features(main PUBLIC cxx_std_20)