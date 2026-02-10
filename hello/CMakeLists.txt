# version 3.11 or later of CMake or needed later for installing GoogleTest
# so let's require it now.
cmake_minimum_required(VERSION 3.11-3.18)

project(hello)

# Build a static library from the hello utility source.
add_library(hello src/hello.cpp)

# PUBLIC propagates the include path to any target that links against `hello`,
# so consumers can simply #include "hello.h" without extra -I flags.
target_include_directories(${PROJECT_NAME}
    PUBLIC ${PROJECT_SOURCE_DIR}/include)

# Tell compiler to use C++20 features. The code doesn't actually use any of them.
target_compile_features(hello PUBLIC cxx_std_20)