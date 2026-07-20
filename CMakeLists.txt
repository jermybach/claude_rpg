cmake_minimum_required(VERSION 3.24)
project(sdl_rpg LANGUAGES C CXX)

# -- Hard constraints: C++17, x64 only, exceptions off, RTTI off (see docs/05_coding_standards.md)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 17)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "sdl_rpg is 64-bit only. Configure with an x64 toolchain.")
endif()

option(SDLRPG_WITH_SDL      "Build SDL3 (Client window/input/platform)"        ON)
option(SDLRPG_WITH_BOX3D    "Build Box3D physics (enable in Week 2, D9)"       OFF)
option(SDLRPG_WITH_OZZ      "Build ozz-animation (enable in Week 3, D13)"      OFF)
option(SDLRPG_WITH_RECAST   "Build Recast/Detour (enable in Week 3, D14)"      OFF)
option(SDLRPG_WITH_IMGUI    "Build Dear ImGui (Editor, Week 4, D20)"           OFF)
option(SDLRPG_WITH_ASSIMP   "Build Assimp import (Editor/cook, Week 1, D6)"    OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerFlags)
include(Deps)

# ---------------------------------------------------------------------------
# Core — no in-repo dependencies. Win32 usage confined to Source/Core/Platform.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS Source/Core/*.cpp Source/Core/*.h)
add_library(Core STATIC ${CORE_SOURCES})
target_include_directories(Core PUBLIC Source)
sdlrpg_apply_flags(Core)

# ---------------------------------------------------------------------------
# Engine — runtime variant. TODO(D20): add EngineEditor variant (same sources,
# EDITOR=1, + Assimp/Recast-bake/ImGui) per docs/04_module_layout.md.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS Source/Engine/*.cpp Source/Engine/*.h)
add_library(Engine STATIC ${ENGINE_SOURCES})
target_link_libraries(Engine PUBLIC Core)
target_compile_definitions(Engine PUBLIC EDITOR=0)
sdlrpg_apply_flags(Engine)
if(SDLRPG_WITH_SDL)
    target_link_libraries(Engine PRIVATE SDL3::SDL3)
    target_compile_definitions(Engine PRIVATE SDLRPG_HAS_SDL=1)
endif()
if(SDLRPG_WITH_BOX3D)
    target_link_libraries(Engine PRIVATE box3d)   # b3* types must never leak past Engine/Physics
endif()

# ---------------------------------------------------------------------------
# Game — gameplay layer (quests, AI, items, combat, screens)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS Source/Game/*.cpp Source/Game/*.h)
add_library(Game STATIC ${GAME_SOURCES})
target_link_libraries(Game PUBLIC Engine)
sdlrpg_apply_flags(Game)

# ---------------------------------------------------------------------------
# Client — the game executable
# ---------------------------------------------------------------------------
file(GLOB_RECURSE CLIENT_SOURCES CONFIGURE_DEPENDS Source/Client/*.cpp Source/Client/*.h)
add_executable(Client ${CLIENT_SOURCES})
# WHOLE_ARCHIVE: ConVar/ConCommand/TEST registration relies on static-init in
# otherwise-unreferenced objects — without this the linker drops them silently.
target_link_libraries(Client PRIVATE $<LINK_LIBRARY:WHOLE_ARCHIVE,Game,Engine>)
sdlrpg_apply_flags(Client)
if(SDLRPG_WITH_SDL)
    target_link_libraries(Client PRIVATE SDL3::SDL3)
    target_compile_definitions(Client PRIVATE SDLRPG_HAS_SDL=1)
endif()

# ---------------------------------------------------------------------------
# Editor — tooling executable. TODO(D20): link EngineEditor + ImGui docked shell.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS Source/Editor/*.cpp Source/Editor/*.h)
add_executable(Editor ${EDITOR_SOURCES})
target_link_libraries(Editor PRIVATE $<LINK_LIBRARY:WHOLE_ARCHIVE,Game,Engine>)
target_compile_definitions(Editor PRIVATE EDITOR=1)
sdlrpg_apply_flags(Editor)

# ---------------------------------------------------------------------------
# CoreTests — unit tests (containers, string, formid, console, save round-trip)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS Source/Tests/*.cpp Source/Tests/*.h)
add_executable(CoreTests ${TEST_SOURCES})
target_link_libraries(CoreTests PRIVATE Engine)
sdlrpg_apply_flags(CoreTests)

enable_testing()
add_test(NAME CoreTests COMMAND CoreTests)
