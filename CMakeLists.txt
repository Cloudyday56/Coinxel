cmake_minimum_required(VERSION 3.24)
project(Coinxel LANGUAGES C CXX)   # C is needed because raylib is written in C

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Download raylib at configure time and build it as part of this project.
include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        6.0
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(raylib)

add_executable(coinxel src/main.cpp)
target_link_libraries(coinxel PRIVATE raylib)
if(MSVC)
    target_compile_options(coinxel PRIVATE /W4)
endif()
