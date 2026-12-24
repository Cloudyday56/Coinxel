cmake_minimum_required(VERSION 3.26)
project(Coinxel LANGUAGES C CXX)   # C is needed because raylib is written in C

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Warning level for our own code (not the downloaded libraries).
if(MSVC)
    set(WARNINGS /W4)
else()
    set(WARNINGS -Wall -Wextra)
endif()

# ---- Dependencies, downloaded at configure time ----
include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        6.0
    GIT_SHALLOW    TRUE)

# raygui is one header, so only download it. SOURCE_SUBDIR names a folder that
# doesn't exist, which stops CMake from trying to build anything in the repo.
FetchContent_Declare(raygui
    GIT_REPOSITORY https://github.com/raysan5/raygui.git
    GIT_TAG        5.0
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  header-only)

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.16.1
    GIT_SHALLOW    TRUE)

FetchContent_MakeAvailable(raylib raygui Catch2)

# ---- Simulation: pure C++. It does NOT link raylib. ----
add_library(sim STATIC
    src/sim/portfolio.cpp
    src/sim/price_model.cpp)
target_include_directories(sim PUBLIC src/sim)
target_compile_options(sim PRIVATE ${WARNINGS})

# ---- raygui, compiled without our warning flags ----
add_library(raygui_lib STATIC src/render/raygui_impl.cpp)
target_include_directories(raygui_lib SYSTEM PUBLIC ${raygui_SOURCE_DIR}/src)
target_link_libraries(raygui_lib PUBLIC raylib)

# ---- The app ----
add_executable(coinxel
    src/main.cpp
    src/render/camera.cpp
    src/render/hud.cpp
    src/render/scene.cpp
    src/render/text.cpp)
target_include_directories(coinxel PRIVATE src)
target_link_libraries(coinxel PRIVATE sim raylib raygui_lib)
target_compile_options(coinxel PRIVATE ${WARNINGS})

# Copy models and fonts next to the app on every build.
add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:coinxel>/assets)
add_dependencies(coinxel copy_assets)

# ---- Tests: link only the simulation ----
enable_testing()
add_executable(coinxel_tests
    tests/portfolio_tests.cpp
    tests/price_model_tests.cpp)
target_link_libraries(coinxel_tests PRIVATE sim Catch2::Catch2WithMain)
target_compile_options(coinxel_tests PRIVATE ${WARNINGS})
include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(coinxel_tests DISCOVERY_MODE PRE_TEST)
