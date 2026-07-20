# Single place for ALL third-party dependencies. Every dep is pinned to an exact
# tag and license-checked (no GPL — see docs/01_assumptions_risks.md A8).
#
# License ledger:
#   SDL3               zlib                     ON  (window/input/platform)
#   Box3D              MIT   (v0.1.0 ALPHA)     gated  — pin tag, NEVER track main (risk R1)
#   ozz-animation      MIT                      gated
#   Recast/Detour      zlib                     gated
#   Dear ImGui         MIT                      gated (editor only)
#   Assimp             BSD-3                    gated (editor/cook only)
#   miniaudio          MIT-0/public domain      vendored header (TODO D6: drop into Source/Engine/Audio/miniaudio/)
#   stb                MIT/public domain        vendored headers (TODO D5/D17: stb_image, stb_truetype)
#   yyjson             MIT                      vendored (TODO D2: Source/Core/Json/yyjson/)
#   Slang              Apache-2.0 w/ LLVM exc.  slangc.exe tool download, not linked (TODO D5)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

if(SDLRPG_WITH_SDL)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON  CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_AUDIO OFF CACHE BOOL "" FORCE)   # miniaudio owns audio (risk R12); do not init/ship SDL audio
    FetchContent_Declare(SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.2.0          # TODO: bump to latest release-3.2.x after D3 smoke test
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(SDL3)
endif()

if(SDLRPG_WITH_BOX3D)
    set(BOX3D_SAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(box3d
        GIT_REPOSITORY https://github.com/erincatto/box3d.git
        GIT_TAG        v0.1.0                 # ALPHA — pinned; escalate per risk R1 before any bump
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(box3d)
endif()

if(SDLRPG_WITH_OZZ)
    set(ozz_build_samples OFF CACHE BOOL "" FORCE)
    set(ozz_build_howtos  OFF CACHE BOOL "" FORCE)
    set(ozz_build_tests   OFF CACHE BOOL "" FORCE)
    # Tools OFF: dump2ozz's own post-build validation step fails under our VS18
    # setup (exit 9009). Runtime libs are all D13 needs at first; revisit the
    # gltf2ozz cook tool at D13 (separate build dir or prebuilt release).
    set(ozz_build_tools   OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(ozz
        GIT_REPOSITORY https://github.com/guillaumeblanc/ozz-animation.git
        GIT_TAG        0.16.0
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(ozz)
endif()

if(SDLRPG_WITH_RECAST)
    set(RECASTNAVIGATION_DEMO OFF CACHE BOOL "" FORCE)
    set(RECASTNAVIGATION_TESTS OFF CACHE BOOL "" FORCE)
    set(RECASTNAVIGATION_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(recastnavigation
        GIT_REPOSITORY https://github.com/recastnavigation/recastnavigation.git
        GIT_TAG        v1.6.0
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(recastnavigation)
endif()

if(SDLRPG_WITH_IMGUI)
    FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.8               # docking flags via ImGuiConfigFlags; backends: sdl3 + dx11
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(imgui)
    # imgui has no CMakeLists — TODO(D20): add_library(ImGui ...) from imgui_SOURCE_DIR sources
    # + backends/imgui_impl_sdl3.cpp + backends/imgui_impl_dx11.cpp, PRIVATE to Editor only.
endif()

if(SDLRPG_WITH_ASSIMP)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)   # static assimp — no DLL to ship
    set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
    set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
    set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
    # Only the importers the slice needs — keeps the one-time build short.
    set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_OBJ_IMPORTER ON CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_GLTF_IMPORTER ON CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_FBX_IMPORTER OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(assimp
        GIT_REPOSITORY https://github.com/assimp/assimp.git
        GIT_TAG        v5.4.3
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(assimp)
endif()
