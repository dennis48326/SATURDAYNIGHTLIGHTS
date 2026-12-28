cmake_minimum_required(VERSION 3.20)
# NCAA Football 06 (Xbox), recompiled: see ../README.md
project(ncaa06 C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)    # RelWithDebInfo inlines only what asks for it (/Ob1): the game's small functions were all calls
    string(REPLACE "/Ob1" "/Ob2" CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}")
    string(REPLACE "/Ob1" "/Ob2" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
endif()

set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xboxrecomp" CACHE PATH "xboxrecomp toolkit")
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

file(GLOB RECOMP_GEN_SOURCES CONFIGURE_DEPENDS "src/recomp/gen/*.c")

# SDL3: window, keyboard and gamepads (any SDL3 Visual C++ development package)
set(NCAA_SDL3_DIR "Q:/Claude/SIMMY/decomp/build/_deps/sdl3_prebuilt-src/cmake" CACHE PATH
    "Directory holding SDL3Config.cmake")
find_package(SDL3 CONFIG REQUIRED PATHS "${NCAA_SDL3_DIR}" NO_DEFAULT_PATH)

# Dear ImGui for the launcher (any source tree with its SDL3 and Direct3D 11 backends)
set(NCAA_IMGUI_DIR "Q:/Claude/SIMMY/decomp/build/_deps/imgui-src" CACHE PATH "Dear ImGui source tree")

add_executable(${PROJECT_NAME} WIN32
    src/launcher.cpp     # the start-up launcher, ncaa06.ini
    ${NCAA_IMGUI_DIR}/imgui.cpp ${NCAA_IMGUI_DIR}/imgui_draw.cpp ${NCAA_IMGUI_DIR}/imgui_tables.cpp ${NCAA_IMGUI_DIR}/imgui_widgets.cpp
    ${NCAA_IMGUI_DIR}/backends/imgui_impl_sdl3.cpp ${NCAA_IMGUI_DIR}/backends/imgui_impl_dx11.cpp
    src/main.c
    src/recomp_manual.c
    src/hle.c            # what the port replaces in the game
    src/gfx_d3d11.c      # Direct3D 11 back end for the NV2A executor
    src/input_sdl.c      # SDL3 gamepads (replaces the toolkit's XInput backend)
    src/prof.c           # NCAA_PROF sampling profiler (debug aid)
    ${RECOMP_GEN_SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE
    src src/recomp ${XBOXRECOMP_DIR}/include ${XBOXRECOMP_DIR}/src/kernel ${XBOXRECOMP_DIR}/src/input
    ${NCAA_IMGUI_DIR} ${NCAA_IMGUI_DIR}/backends)
target_link_libraries(${PROJECT_NAME} PRIVATE xboxrecomp SDL3::SDL3
    d3d11 dxgi dxguid d3dcompiler dbghelp winmm ws2_32 xinput
    mfplat mfreadwrite mfuuid mf ole32 windowscodecs)
# analysis/build.sh links in build/test and copies the result to build/RelWithDebInfo,
# so a game being played doesn't stop a build.
if(NCAA_TEST_DIR)
    set_target_properties(${PROJECT_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO ${CMAKE_BINARY_DIR}/test)
endif()
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_COMMAND} -E
    copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:${PROJECT_NAME}>)
if(MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE /LARGEADDRESSAWARE)
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj)
endif()
