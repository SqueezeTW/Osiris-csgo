cmake_minimum_required(VERSION 3.16.0)
project(NetworkHelper)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(Source)
add_subdirectory(Dependencies)
add_subdirectory(Injector)

option(BUILD_TESTS "Build unit tests" OFF)

if (BUILD_TESTS)
  enable_testing()
  add_subdirectory(Tests)
endif()

# Injector
add_subdirectory(Injector)
