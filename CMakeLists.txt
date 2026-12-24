cmake_minimum_required(VERSION 3.26)
project(Coinxel LANGUAGES C CXX)   # C is needed because raylib is written in C

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# EMSCRIPTEN is set when configuring through `emcmake`, which builds for the browser.
if(EMSCRIPTEN)
    set(PLATFORM Web CACHE STRING "" FORCE)   # tells raylib what to build for
endif()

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

FetchContent_MakeAvailable(raylib raygui)

# ---- Simulation: pure C++. It does NOT link raylib. ----
add_library(sim STATIC
    src/sim/portfolio.cpp
    src/sim/price_model.cpp
    src/sim/timeline.cpp)
target_include_directories(sim PUBLIC src/sim)
target_compile_options(sim PRIVATE ${WARNINGS})

# ---- raygui, compiled without our warning flags ----
add_library(raygui_lib STATIC src/render/raygui_impl.cpp)
target_include_directories(raygui_lib SYSTEM PUBLIC ${raygui_SOURCE_DIR}/src)
target_link_libraries(raygui_lib PUBLIC raylib)

# ---- The game, shared by desktop and web ----
add_library(game STATIC
    src/app.cpp
    src/render/camera.cpp
    src/render/hud.cpp
    src/render/scene.cpp
    src/render/text.cpp
    src/render/widgets.cpp
    src/studio/studio.cpp
    src/studio/studio_desktop.cpp
    src/studio/studio_hud.cpp)
target_include_directories(game PUBLIC src)
target_link_libraries(game PUBLIC sim raylib raygui_lib)
target_compile_options(game PRIVATE ${WARNINGS})

if(EMSCRIPTEN)
    # ---- C++ for the web page: coinxel.js, .wasm and .data, placed in web/public/wasm ----
    add_executable(coinxel_web src/web/main_web.cpp)
    target_link_libraries(coinxel_web PRIVATE game)
    target_compile_options(coinxel_web PRIVATE ${WARNINGS})
    set_target_properties(coinxel_web PROPERTIES
        OUTPUT_NAME coinxel
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/web/public/wasm)
    target_link_options(coinxel_web PRIVATE
        -sUSE_GLFW=3
        -lembind
        -sMODULARIZE=1
        -sEXPORT_NAME=createCoinxel
        -sENVIRONMENT=web
        -sALLOW_MEMORY_GROWTH=1
        "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/assets@/assets")
    # Relink when an asset changes.
    file(GLOB_RECURSE ASSET_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/*)
    set_target_properties(coinxel_web PROPERTIES
        LINK_DEPENDS "${ASSET_FILES}")
else()
    # ---- Desktop app ----
    add_executable(coinxel src/main.cpp)
    target_link_libraries(coinxel PRIVATE game)
    target_compile_options(coinxel PRIVATE ${WARNINGS})

    # Copy models and fonts next to the app on every build.
    add_custom_target(copy_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:coinxel>/assets)
    add_dependencies(coinxel copy_assets)

    # ---- The studio on desktop, for running and debugging in CLion ----
    add_executable(coinxel_studio src/studio/main_studio.cpp)
    target_link_libraries(coinxel_studio PRIVATE game)
    target_compile_options(coinxel_studio PRIVATE ${WARNINGS})
    add_dependencies(coinxel_studio copy_assets)

    # ---- Tests: link only the simulation ----
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(Catch2)

    enable_testing()
    add_executable(coinxel_tests
        tests/portfolio_tests.cpp
        tests/price_model_tests.cpp
        tests/timeline_tests.cpp)
    target_link_libraries(coinxel_tests PRIVATE sim Catch2::Catch2WithMain)
    target_compile_options(coinxel_tests PRIVATE ${WARNINGS})
    include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
    catch_discover_tests(coinxel_tests DISCOVERY_MODE PRE_TEST)
endif()
