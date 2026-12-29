cmake_minimum_required(VERSION 3.20)

project(ja2)

# Define one project-wide install layout before any subdirectory consumes it.
# On newer CMake releases GNUInstallDirs keeps derived paths such as DATADIR as
# directory-scoped normal variables (the cache entry itself can be empty), so a
# subdirectory-only include does not make those paths visible to sibling tests.
include(GNUInstallDirs)

include(cmake/CopyUserPresetTemplate.cmake)
CopyUserPresetTemplate()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Use ccache as the compiler launcher when available -- makes branch-switch and
# the JA2/JA2UB/MapEditor x language target-matrix rebuilds near-free. No-op if
# ccache isn't installed, so it never breaks a build that lacks it.
option(USE_CCACHE "Use ccache as compiler launcher if found" ON)
if(USE_CCACHE)
  find_program(CCACHE_PROGRAM ccache)
  if(CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    message(STATUS "ccache enabled: ${CCACHE_PROGRAM}")
  endif()
endif()

option(LTO_OPTION "Enable link-time optimization if supported by compiler" OFF)

include(CheckIPOSupported)
check_ipo_supported(RESULT LinkTimeOptimization OUTPUT IpoError LANGUAGES C CXX)
if(LinkTimeOptimization AND LTO_OPTION)
  message(STATUS "Configuring WITH link-time optimization")
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
else()
  message(STATUS "Configuring WITHOUT link-time optimization ${IpoError}")
endif()

option(ADDRESS_SANITIZER OFF)
if(ADDRESS_SANITIZER)
  message(STATUS "AddressSanitizer ENABLED for non-Release builds")
  add_compile_options($<IF:$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>,-fsanitize=address,>)
  add_compile_options($<IF:$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>,-fno-omit-frame-pointer,>)
  add_link_options($<IF:$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>,-fsanitize=address,>)
  # Linux shared dependency targets use --no-undefined. Clang's default
  # executable-only ASan runtime cannot satisfy those links, so use the shared
  # runtime consistently for dependencies and the final test executables.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_link_options($<IF:$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>,-shared-libasan,>)
  endif()
endif()

if(MSVC)
  add_compile_options("/wd4838") # silence implicit narrowing conversion warnings
else()
  # Demote clang strictness that the JA2 codebase massively trips:
  # - invalid-offsetof: the engine deliberately uses offsetof(T, endOfPod) on
  #   structs that have non-trivially-copyable (STL) members after the marker,
  #   to memset/memcpy only the POD prefix (see SIZEOF_*_POD). That's an
  #   intentional, reviewed idiom, so the warning is pure noise here (and
  #   fanned out across every TU including those headers). Silence it. We KEEP
  #   -Wnontrivial-memcall active (it catches careless memset of whole STL
  #   structs -- a real crash class); the known-good POD-prefix sites cast the
  #   pointer to (void*) instead.
  add_compile_options(-Wno-invalid-offsetof)
  # OBJECTTYPE::exists() answers "no" for a null object, and stock asks it of
  # attachments that were not found (EnoughAmmo with an empty attached launcher).
  # An optimizer may take `this` for never null and drop that test, and clang
  # does for Linux and Windows. Apple's clang keeps it by itself.
  if(NOT APPLE)
    add_compile_options(-fno-delete-null-pointer-checks)
  endif()
endif()

# whether we are using MSBuild as a generator
set(usingMsBuild $<STREQUAL:${CMAKE_VS_PLATFORM_NAME},Win32>)

# lua51.lib and lua51.vc9.lib have been built with /MTx, so we must as well
# TODO: build our own Lua 5.1.2 from source so we can use whichever
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Campaign-independent engine targets live under Engine/. Configure them after
# project-wide compiler, sanitizer, LTO, and runtime-library policy so the
# standalone archive uses the same ABI and instrumentation as every consumer.
# It still precedes all legacy libraries, keeping dependency direction explicit.
add_subdirectory(Engine)

# SDL3: window/input/audio backend on every platform. The end state
# of this port is that SDL3 fully replaces Win32 + DirectDraw + FMOD
# + GDI. We fetch SDL3 and SDL3_mixer BEFORE adding our own global
# include_directories / add_compile_definitions, because FetchContent
# subprojects (especially SDL3_mixer's vendored decoders like opus)
# inherit those globals -- and opus's `#include "debug.h"` ends up
# matching JA2's `sgp/DEBUG.H` on case-insensitive filesystems (APFS,
# NTFS), which then includes our types.h which expects to be inside
# the JA2 build.
# Build everything statically so the shipped executable is self-contained
# (no SDL3 / SDL3_mixer / vendored-codec / zlib / png dylibs to ship). This
# must be set before any FetchContent_MakeAvailable so the fetched
# subprojects (SDL3_mixer's vendored decoders, lua, expat, zlib, png) pick
# it up. SDL3 itself uses SDL_SHARED/SDL_STATIC rather than BUILD_SHARED_LIBS.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

find_package(SDL3 QUIET CONFIG)
if(NOT TARGET SDL3::SDL3)
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    # SDL3_mixer (pinned to main below) uses SDL3-main APIs like
    # SDL_ALIGNED that aren't in tagged release-3.2.16, so we track
    # main here too. Re-pin to a release tag once both libraries cut
    # compatible stable releases. PINNED to a current main snapshot for
    # reproducibility (a moving 'main' silently broke our linux builds once);
    # bump deliberately. GIT_SHALLOW must be FALSE to fetch a bare commit SHA.
    # This revision includes libsdl-org/SDL@e575093c's Apple timer-frequency
    # correction. Earlier main snapshots paired a nanosecond performance
    # counter with the Mach raw-counter frequency, making SDL_GetTicks() run
    # roughly 41.67x too fast on affected Apple Silicon machines.
    GIT_TAG e575093c83002b22ff31bf781da69ef937df1fd8  # libsdl-org/SDL main snapshot
    GIT_SHALLOW FALSE
  )
  FetchContent_MakeAvailable(SDL3)
endif()

# SDL3_mixer: audio backend on every platform. Replaces FMOD entirely
# -- the Win32-only fmodvc.lib path is gone in Phase 6r. Handles WAV
# (incl. IMA ADPCM, which JA2 SFX uses) + OGG + MP3 + FLAC + Opus
# decoding and mixing with vendored decoders.
# Pinned to a recent main snapshot because SDL3_mixer hasn't cut a
# release tag yet (the SDL3 line is still pre-3.0 stable).
find_package(SDL3_mixer QUIET CONFIG)
if(NOT TARGET SDL3_mixer::SDL3_mixer)
  include(FetchContent)
  set(SDLMIXER_VENDORED ON CACHE BOOL "" FORCE)
  # SDL3_mixer controls decoder linkage independently from
  # BUILD_SHARED_LIBS. Its default is to compile a static mixer that still
  # dlopens codec libraries by name, which leaves an apparently self-contained
  # executable with audio backends that are absent from the release archive.
  # Force every current optional decoder onto the static link, including when
  # reconfiguring a build tree whose cache previously selected shared codecs.
  set(SDLMIXER_DEPS_SHARED OFF CACHE BOOL "" FORCE)
  foreach(sdlmixer_shared_decoder_option IN ITEMS
      SDLMIXER_FLAC_LIBFLAC_SHARED
      SDLMIXER_GME_SHARED
      SDLMIXER_MIDI_FLUIDSYNTH_SHARED
      SDLMIXER_MOD_XMP_SHARED
      SDLMIXER_MP3_MPG123_SHARED
      SDLMIXER_OPUS_SHARED
      SDLMIXER_VORBIS_TREMOR_SHARED
      SDLMIXER_VORBIS_VORBISFILE_SHARED
      SDLMIXER_WAVPACK_SHARED)
    set(${sdlmixer_shared_decoder_option} OFF CACHE BOOL "" FORCE)
  endforeach()
  # Drop the mpg123 MP3 backend: on arm64 its vendored build selects OPT_NEON64
  # together with REAL_IS_FIXED -- an invalid combo that hard-#errors ("Bad decoder
  # choice together with fixed point math!"), breaking the linux-arm64 build. dr_mp3
  # (pure C, every arch, stays ON) still provides MP3 decoding, so MP3 audio is
  # unaffected on all platforms.
  set(SDLMIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    SDL3_mixer
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_mixer.git
    # PINNED for reproducibility (see SDL3 above). GIT_SHALLOW FALSE for a bare SHA.
    GIT_TAG 4aab76ed760ce521501e36b07962ba18d4a73e34  # libsdl-org/SDL_mixer main snapshot
    GIT_SHALLOW FALSE
  )
  FetchContent_MakeAvailable(SDL3_mixer)
endif()

# SDL3_net: native transport for multiplayer. Pinned to the first
# stable SDL3-line release (release-3.2.0, May 2026) -- unlike the
# main-tracking SDL3/SDL3_mixer above, this one has a real tag.
find_package(SDL3_net QUIET CONFIG)
if(NOT TARGET SDL3_net::SDL3_net)
  include(FetchContent)
  FetchContent_Declare(
    SDL3_net
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_net.git
    GIT_TAG release-3.2.0
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(SDL3_net)
endif()

# stb_truetype: portable rasterizer for the optional scalable-font path.
# Keep the upstream snapshot pinned: font output and parser behavior are part
# of the release surface, and a moving header would make builds non-reproducible.
include(FetchContent)
FetchContent_Declare(
  stb
  GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG 2c980bb59875b0d32144a71867fbdebb2f77cd20
  GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(stb)
add_library(ja2_stb_truetype INTERFACE)
target_include_directories(ja2_stb_truetype INTERFACE
  "${stb_SOURCE_DIR}")

# libsmacker: Smacker (.SMK) video decoder. Replaces the Win32-only
# binkw32.lib + Smacker-via-binkw32 path (Phase 6u). All JA2 cinematics
# (intro, helicopter flyby, meanwhile scenes) ship as .SMK files, so
# this covers the actual asset set; .BIK (Bink proprietary) support
# stays stubbed since the data doesn't include any.
#
# Vendored in ext/libsmacker rather than FetchContent'd from upstream
# SourceForge -- SF has had availability issues and the project is
# barely maintained, so a local copy keeps the build reproducible
# offline.
add_subdirectory("ext/libsmacker")
# Keep the legacy global smacker include available to targets created below.
# JA2_Utils also links its actual dependencies directly (see the application
# target loop), which is what makes both vendored and find_package(SDL3) builds
# reliable.
include_directories("${CMAKE_SOURCE_DIR}/ext/libsmacker")
# SDL3's installed header layout is `<SDL3/SDL.h>` style. The fetched
# source has it at `${sdl3_SOURCE_DIR}/include/SDL3/SDL.h`, plus the
# generated build_config under `${sdl3_BINARY_DIR}/include-revision`.
# Both need to be on the include path for JA2_Utils to use SDL_AudioStream.
if(DEFINED sdl3_SOURCE_DIR)
  include_directories("${sdl3_SOURCE_DIR}/include")
endif()
if(DEFINED sdl3_BINARY_DIR)
  include_directories("${sdl3_BINARY_DIR}/include-revision")
endif()

add_compile_definitions(CINTERFACE XML_STATIC VFS_STATIC VFS_WITH_SLF VFS_WITH_7ZIP _CRT_SECURE_NO_DEPRECATE)

# bfVFS (and a few JA2 spots) gate Windows code on bare `WIN32`, not
# `_WIN32`. MSVC's IDE / CMake's MSVC generator define WIN32 for you,
# but our Ninja + clang Windows build only gets the compiler-builtin
# `_WIN32`/`_WIN64`. Define WIN32 explicitly so bfVFS takes its
# Windows branches (e.g. vfs_os_functions.h includes <windows.h>
# instead of POSIX <sys/dir.h>).
if(WIN32)
  add_compile_definitions(WIN32)
endif()
include_directories(
  "${CMAKE_SOURCE_DIR}"
  "${CMAKE_SOURCE_DIR}/Ja2"
  "${CMAKE_SOURCE_DIR}/ext/VFS/include"
  "${CMAKE_SOURCE_DIR}/Utils"
  "${CMAKE_SOURCE_DIR}/TileEngine"
  "${CMAKE_SOURCE_DIR}/TacticalAI"
  "${CMAKE_SOURCE_DIR}/ModularizedTacticalAI/include"
  "${CMAKE_SOURCE_DIR}/Tactical"
  "${CMAKE_SOURCE_DIR}/Strategic"
  "${CMAKE_SOURCE_DIR}/sgp"
  "${CMAKE_SOURCE_DIR}/Ja2/Res"
  "${CMAKE_SOURCE_DIR}/lua"
  "${CMAKE_SOURCE_DIR}/Laptop"
  "${CMAKE_SOURCE_DIR}/Multiplayer"
  "${CMAKE_SOURCE_DIR}/Editor"
  "${CMAKE_SOURCE_DIR}/i18n/include"
)

# external libraries
add_subdirectory("ext/libpng")
add_subdirectory("ext/zlib")
add_subdirectory("ext/VFS")
target_link_libraries(bfVFS PRIVATE 7z)

# Lua 5.5.0 built from source (upgraded from 5.1.5). The shipped 1.13 scripts
# are 5.5-clean (no setfenv/table.getn/unpack/loadstring, no `global` identifier
# or for-var reassignment); mods migrate per docs/LUA_5.x_MIGRATION.md. Built
# ourselves on every platform (no system Lua) so the version is identical across
# Win/Lin/Mac, like the other vendored deps. Upstream Lua ships no CMakeLists,
# so glob the library .c (excluding the standalone interpreter/compiler mains
# lua.c/luac.c) into a tiny static lib. NB: lua.org still flags 5.4.8 as the
# "current" recommended release; re-pin the tarball/hash below to change line.
include(FetchContent)
FetchContent_Declare(
  lua
  # Use Lua's official GitHub mirror: lua.org outages otherwise prevent every
  # CI platform from reaching even the configure step.
  URL https://github.com/lua/lua/archive/refs/tags/v5.5.0.tar.gz
  URL_HASH SHA256=a33484f7ce4c14e12ea4d51cc5a7353bff2796a8074004b96ae2dc246f33f16e
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(lua)
if(EXISTS "${lua_SOURCE_DIR}/src/lua.h")
  set(LUA_SOURCE_ROOT "${lua_SOURCE_DIR}/src")
else()
  set(LUA_SOURCE_ROOT "${lua_SOURCE_DIR}")
endif()
file(GLOB LUA_SRC "${LUA_SOURCE_ROOT}/*.c")
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac|onelua|ltests)[.]c$")
add_library(lua STATIC ${LUA_SRC})
target_include_directories(lua PUBLIC "${LUA_SOURCE_ROOT}")
if(UNIX)
  target_compile_definitions(lua PRIVATE LUA_USE_POSIX LUA_USE_DLOPEN)
  target_link_libraries(lua PRIVATE dl m)
endif()
# JA2 modules outside the `Lua` wrapper include "lua.h" directly and used to
# pick it up from the globally-included lua/ dir (which held stale 5.1 header
# copies). Those were removed in the upgrade, so put the fetched Lua src on the
# global include path for every target defined after this point.
include_directories("${LUA_SOURCE_ROOT}")

# Expat (XML parser). Always built from the pinned source on every platform
# (no find_package fallback to the OS copy): the system expat's patch level
# varies by platform/OS version, so building R_2_8_1 ourselves guarantees the
# security fixes through that release everywhere, and matches how the other
# vendored deps (zlib/libpng/utfcpp/7z) are handled. Re-pin GIT_TAG to bump.
include(FetchContent)
set(EXPAT_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(EXPAT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(EXPAT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(EXPAT_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(EXPAT_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  expat
  GIT_REPOSITORY https://github.com/libexpat/libexpat.git
  GIT_TAG R_2_8_1
  SOURCE_SUBDIR expat
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(expat)

# ja2export utility
add_subdirectory("ext/export/src")

# static libraries whose translation units don't rely on Application preprocessor definitions.
add_subdirectory(lua)
add_subdirectory(Multiplayer)
add_subdirectory(Engine/Adapters/Legacy)

enable_testing()
add_subdirectory(tests)

set(Ja2_Libraries
bfVFS
Lua
Multiplayer
)

# Windows-only legacy and system libraries. Replaced cross-platform in
# later phases (Lua/Expat from source, FMOD -> SDL_mixer, Smacker/Bink
# -> libsmacker, ddraw -> SDL3).
if(WIN32)
  # libexpatMT.lib / lua51.lib / lua51.vc9.lib are no longer listed
  # -- Expat and Lua are now built from source via FetchContent on
  # every platform. The Lua target is linked transitively through
  # the JA2 Lua wrapper library; Expat is linked at executable
  # level alongside SDL3.
  # binkw32.lib / SMACKW32.LIB removed: the proprietary Bink/Smacker path is
  # gone (libsmacker handles SMK, Bink is stubbed -- Phase 6u), so no symbols
  # from those libs are referenced. Only the system libs remain.
  list(APPEND Ja2_Libraries
    "Dbghelp.lib"
    "Winmm.lib"
    "ws2_32.lib"
  )
endif()

# Legacy static-library source manifests. Three high-fanout libraries now
# explicitly partition campaign-neutral translation units from sources that
# consume Application preprocessor definitions; the remaining libraries are
# still compiled wholly per application.
set(Ja2_Libs
  Editor
  Ja2
  Laptop
  ModularizedTacticalAI
  sgp
  Strategic
  Tactical
  TacticalAI
  TileEngine
  Utils
)
foreach(lib IN LISTS Ja2_Libs)
  add_subdirectory(${lib})
endforeach()

# Define the language-neutral and legacy variant source partitions. The text
# catalogs still consume Application and Language definitions; see the staged
# runtime-i18n architecture for their removal contract.
add_subdirectory(i18n)

# simple function to validate Languages and Application choices
include(cmake/ValidateOptions.cmake)

set(ValidLanguages CHINESE DUTCH ENGLISH FRENCH GERMAN ITALIAN POLISH RUSSIAN)
ValidateOptions("${ValidLanguages}" "Languages" "${Languages}" "LangTargets")

set(ValidApplications JA2 JA2MAPEDITOR JA2UB JA2UBMAPEDITOR)
ValidateOptions("${ValidApplications}" "Applications" "${Applications}" "ApplicationTargets")


# preprocessor definitions for Debug build, per the legacy MSBuild
set(debugFlags $<IF:$<CONFIG:Debug>,JA2BETAVERSION;JA2TESTVERSION;DEBUG_ATTACKBUSY,>)

# Archive metadata and runtime graphic selection consume neither Application
# nor legacy language preprocessor definitions. Compile them once per build
# configuration and reuse the exact objects in each compatibility i18n archive.
# The remaining sources still define the legacy global text ABI and therefore
# stay variant-specific until those globals move behind language packs.
add_library(ja2_i18n_runtime OBJECT ${i18nCommonSrc})
target_compile_definitions(ja2_i18n_runtime PRIVATE ${debugFlags})
set_target_properties(ja2_i18n_runtime PROPERTIES
  FOLDER "Language-neutral legacy objects")

# SGP, Utils, and Laptop contained 128 translation units whose Release and
# Debug/ASan objects were proven identical across JA2, UB, Map Editor, and UB
# Map Editor. Compile those once per build configuration, then place the same
# objects into each application's existing archive. The archive names and final
# link topology stay unchanged, so this is compatible with every executable,
# headless test, and downstream build that consumes the legacy targets.
include(cmake/CampaignNeutralLibraries.cmake)
set(CampaignNeutralLibs sgp Utils Laptop)
foreach(lib IN LISTS CampaignNeutralLibs)
  ja2_validate_campaign_source_partition(${lib})

  string(TOLOWER "${lib}" lib_lower)
  set(common_target "ja2_campaign_neutral_${lib_lower}")
  add_library(${common_target} OBJECT ${${lib}CommonSrc})
  target_compile_definitions(${common_target} PRIVATE ${debugFlags})
  target_link_libraries(${common_target} PRIVATE JA2::RuntimeAdapter)
  set_target_properties(${common_target} PROPERTIES
    FOLDER "Campaign-neutral legacy objects")
endforeach()

# Preserve the compile usage requirements formerly inherited by every
# application-specific copy of these sources.
target_compile_definitions(ja2_campaign_neutral_sgp PRIVATE
  NO_ZLIB_COMPRESSION)
target_link_libraries(ja2_campaign_neutral_sgp PRIVATE
  libpng
  SDL3::SDL3
  SDL3_mixer::SDL3_mixer
  libsmacker
  ja2_stb_truetype)
target_link_libraries(ja2_campaign_neutral_utils PRIVATE
  SDL3::SDL3
  libsmacker)

foreach(app IN LISTS ApplicationTargets)
  set(isEditor $<STREQUAL:${app},JA2MAPEDITOR>)
  set(isUb $<STREQUAL:${app},JA2UB>)
  set(isUbEditor $<STREQUAL:${app},JA2UBMAPEDITOR>)
  set(compilationFlags
    $<IF:${isEditor},JA2EDITOR;JA2BETAVERSION,>
    $<IF:${isUb},JA2UB;JA2UBMAPS,>
    $<IF:${isUbEditor},JA2UB;JA2UBMAPS;JA2EDITOR;JA2BETAVERSION,>
  )

  foreach(lib IN LISTS Ja2_Libs)
    # library for an application, e.g. JA2UB_sgp
    set(game_library ${app}_${lib})
    # STATIC: the JA2 internal libs have cyclic symbol references
    # between them (Tactical -> TileEngine -> sgp -> Tactical, etc.).
    # macOS's two-level-namespace dylib linker can't resolve those
    # the way it can with static archives. SDL3_mixer's CMakeLists
    # turns BUILD_SHARED_LIBS on globally when it builds, which used
    # to make these default to SHARED -- explicit STATIC keeps the
    # final executable a clean single-archive link.
    add_library(${game_library} STATIC)
    if("${lib}" IN_LIST CampaignNeutralLibs)
      string(TOLOWER "${lib}" lib_lower)
      target_sources(${game_library} PRIVATE
        ${${lib}VariantSrc}
        $<TARGET_OBJECTS:ja2_campaign_neutral_${lib_lower}>)
    else()
      target_sources(${game_library} PRIVATE ${${lib}Src})
    endif()
    if(${lib} STREQUAL "sgp")
      target_sources(${game_library} PRIVATE
        $<TARGET_OBJECTS:ja2_engine_legacy_adapters>)
    endif()
    target_compile_definitions(${game_library} PRIVATE ${compilationFlags} ${debugFlags})
    target_link_libraries(${game_library} PUBLIC JA2::RuntimeAdapter)

	# Cinematics.cpp is compiled as part of Utils and directly consumes both
	# SDL3 and libsmacker headers/APIs. Express that relationship on the target
	# instead of relying on FetchContent-only global include directories. This
	# also works when SDL3 is supplied by an installed CMake package.
	if(${lib} STREQUAL "Utils")
	  target_link_libraries(${game_library} PRIVATE SDL3::SDL3 libsmacker)
	endif()
	# The co-op start (its window while waiting, its folder for saved games) asks
	# SDL3 directly.
	if(${lib} STREQUAL "Ja2")
	  target_link_libraries(${game_library} PRIVATE SDL3::SDL3)
	endif()

    # Precompile a deliberately-STABLE core header set for the highest fan-in
    # libraries. These headers are pulled (directly or transitively) by nearly
    # every TU and change rarely, so precompiling them eliminates re-parsing tens
    # of thousands of header lines per TU. Kept intentionally small and stable:
    # high-churn hubs (GameSettings.h/Overhead.h/Text.h) are deliberately EXCLUDED
    # so an edit there doesn't invalidate the PCH. Build-config only -- it cannot
    # change emitted code; worst case is a CI-caught build break.
    # Scoped to the top-3 fan-in libs first; roll out to the rest once measured.
    if(${lib} STREQUAL "Tactical" OR ${lib} STREQUAL "Strategic" OR ${lib} STREQUAL "TileEngine")
      # Absolute paths for the project headers (unambiguous, and handles the space
      # in "Debug Control.h" which the angle-bracket form can't); angle brackets for
      # the std headers.
      target_precompile_headers(${game_library} PRIVATE
        "${CMAKE_SOURCE_DIR}/Ja2/builddefines.h"
        "${CMAKE_SOURCE_DIR}/sgp/types.h"
        "${CMAKE_SOURCE_DIR}/sgp/sgp.h"
        "${CMAKE_SOURCE_DIR}/Utils/Debug Control.h"
        <string>
        <vector>
        <cstdint>
      )
    endif()
  endforeach()

  foreach(lang IN LISTS LangTargets)
    # executable for an application/language combination, e.g. JA2_ENGLISH.exe
    set(exe ${app}_${lang})
    set(exe_platform_sources)
    if(WIN32)
      list(APPEND exe_platform_sources Ja2/Res/ja2.rc)
    endif()
    add_executable(${exe} WIN32 MACOSX_BUNDLE
      sgp/sgp.cpp
      ${exe_platform_sources}
    )
    if(APPLE)
      # Build the macOS executable as a .app bundle so Finder launches it GUI-style
      # (no Terminal window). The game DATA is NOT bundled: the .app is just the
      # binary + Info.plist, dropped into an existing JA2 1.13 folder next to Data/
      # and Ja2.ini; the working-directory rescue in sgp.cpp walks out of the bundle
      # to find that folder. (MACOSX_BUNDLE is ignored on non-Apple platforms, like
      # the WIN32 keyword above.)
      set_target_properties(${exe} PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "${exe}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.ja2v113.${exe}"
        MACOSX_BUNDLE_BUNDLE_VERSION "1.13"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.13")
    endif()
    target_link_libraries(${exe} PRIVATE SDL3::SDL3)
    target_link_options(${exe} PRIVATE $<IF:${usingMsBuild},/SAFESEH:NO,>)
    target_compile_definitions(${exe} PRIVATE ${compilationFlags} ${debugFlags})

    # language library for an application, e.g. JA2MAPEDITOR_ENGLISH_i18n
    set(language_library ${exe}_i18n)
    add_library(${language_library} STATIC)
    target_sources(${language_library} PRIVATE
      ${i18nVariantSrc}
      $<TARGET_OBJECTS:ja2_i18n_runtime>)
    target_compile_definitions(${language_library} PRIVATE ${compilationFlags} ${debugFlags} ${lang})

    # JA2's internal static libs have cyclic symbol refs (Tactical <->
    # TileEngine <-> sgp <-> ..., Strategic <-> lua, JA2 libs <-> expat).
    # GNU ld is single-pass so wrap them in --start-group/--end-group;
    # Apple ld resolves the same archives without help.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_libraries(${exe} PRIVATE -Wl,--start-group)
    endif()
    target_link_libraries(${exe} PRIVATE ${Ja2_Libraries} $<IF:${usingMsBuild},legacy_stdio_definitions.lib,>)
    target_link_libraries(${exe} PRIVATE ${language_library})
    foreach(lib IN LISTS Ja2_Libs)
      target_link_libraries(${exe} PRIVATE ${app}_${lib})
    endforeach()
    if(TARGET EXPAT::EXPAT)
      target_link_libraries(${exe} PRIVATE EXPAT::EXPAT)
    elseif(TARGET expat)
      target_link_libraries(${exe} PRIVATE expat)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_libraries(${exe} PRIVATE -Wl,--end-group)
    endif()
  endforeach()

  # for SGP only
  # ddraw.lib dropped: SDL3 replaces DirectDraw on every platform.
  # fmodvc.lib dropped (Phase 6r): SDL3_mixer replaces FMOD on every
  # platform too. JA2 is now fully SDL3-backed for video + audio.
  target_link_libraries(${app}_sgp PRIVATE libpng)
  target_link_libraries(${app}_sgp PRIVATE SDL3::SDL3)
  target_link_libraries(${app}_sgp PRIVATE SDL3_mixer::SDL3_mixer)
  target_link_libraries(${app}_sgp PRIVATE libsmacker)
  target_link_libraries(${app}_sgp PRIVATE ja2_stb_truetype)
  target_compile_definitions(${app}_sgp PRIVATE ${compilationFlags} ${debugFlags} NO_ZLIB_COMPRESSION)
endforeach()

# ---- Headless engine smoke test (first slice of the engine test harness) ----
# Links the JA2/ENGLISH engine libs into a standalone binary (proving the engine
# is testable outside the game exe) and boots the data-free SGP subsystems.
# Built only when the JA2 app + ENGLISH language are in the build set.
# See tests/ja2_headless_tests.cpp.
if(("JA2" IN_LIST ApplicationTargets) AND ("ENGLISH" IN_LIST LangTargets))
  add_executable(ja2_headless_tests tests/ja2_headless_tests.cpp)
  target_compile_definitions(ja2_headless_tests PRIVATE ${debugFlags})
  target_link_libraries(ja2_headless_tests PRIVATE SDL3::SDL3)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(ja2_headless_tests PRIVATE -Wl,--start-group)
  endif()
  target_link_libraries(ja2_headless_tests PRIVATE ${Ja2_Libraries} JA2_ENGLISH_i18n)
  foreach(lib IN LISTS Ja2_Libs)
    target_link_libraries(ja2_headless_tests PRIVATE JA2_${lib})
  endforeach()
  if(TARGET EXPAT::EXPAT)
    target_link_libraries(ja2_headless_tests PRIVATE EXPAT::EXPAT)
  elseif(TARGET expat)
    target_link_libraries(ja2_headless_tests PRIVATE expat)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(ja2_headless_tests PRIVATE -Wl,--end-group)
  endif()
  add_test(NAME ja2_headless COMMAND ja2_headless_tests)
  add_test(NAME ja2_headless_dedicated_coop_resume_classifier
    COMMAND ja2_headless_tests --dedicated-coop-resume-classifier)
  # Read native actor/lighting projection without initializing SDL, faces or
  # installed assets; RNG installation needs its own fresh process.
  add_test(NAME ja2_headless_authoritative_render_capture
    COMMAND ja2_headless_tests --authoritative-render-capture)

  # Actual constructor/queue and native preflight coverage for checked AIM hires.
  add_executable(native_campaign_aim_hire_tests tests/native_campaign_aim_hire_tests.cpp)
  target_compile_definitions(native_campaign_aim_hire_tests PRIVATE ${debugFlags})
  get_target_property(campaign_aim_hire_native_libraries ja2_headless_tests LINK_LIBRARIES)
  add_executable(native_reinforcement_save_tests tests/native_reinforcement_save_tests.cpp)
  target_compile_definitions(native_reinforcement_save_tests PRIVATE ${debugFlags})
  target_link_libraries(native_reinforcement_save_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_reinforcement_save COMMAND native_reinforcement_save_tests)
  add_dependencies(ja2_headless_tests native_reinforcement_save_tests)
  target_link_libraries(native_campaign_aim_hire_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_campaign_aim_hire COMMAND native_campaign_aim_hire_tests)
  add_dependencies(ja2_headless_tests native_campaign_aim_hire_tests)

  # Native carried-inventory projection shares the shipping libraries and is
  # included in ja2_headless_tests' sanitizer build closure.
  add_executable(native_coop_inventory_capture_tests tests/native_coop_inventory_capture_tests.cpp)
  target_compile_definitions(native_coop_inventory_capture_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_inventory_capture_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_coop_inventory_capture COMMAND native_coop_inventory_capture_tests)
  set_tests_properties(native_coop_inventory_capture PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_inventory_capture_tests)

  # The team's complete records: read from the campaign, built again as stock's objects.
  add_executable(native_coop_merc_records_tests tests/native_coop_merc_records_tests.cpp)
  target_compile_definitions(native_coop_merc_records_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_merc_records_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_coop_merc_records COMMAND native_coop_merc_records_tests)
  set_tests_properties(native_coop_merc_records PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_merc_records_tests)
  add_executable(native_coop_item_gestures_tests tests/native_coop_item_gestures_tests.cpp)
  target_compile_definitions(native_coop_item_gestures_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_item_gestures_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_coop_item_gestures COMMAND native_coop_item_gestures_tests)
  set_tests_properties(native_coop_item_gestures PROPERTIES TIMEOUT 120)
  add_dependencies(ja2_headless_tests native_coop_item_gestures_tests)

  # Stock's own team and merc panel on the client, drawn over pictures made by the test.
  add_executable(native_coop_stock_panels_tests tests/native_coop_stock_panels_tests.cpp)
  target_compile_definitions(native_coop_stock_panels_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_stock_panels_tests PRIVATE ${campaign_aim_hire_native_libraries})
  foreach(coop_panel_screen 640 1024 1280)
    add_test(NAME native_coop_stock_panels_${coop_panel_screen}
      COMMAND native_coop_stock_panels_tests ${coop_panel_screen})
    set_tests_properties(native_coop_stock_panels_${coop_panel_screen} PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 180)
  endforeach()
  add_dependencies(ja2_headless_tests native_coop_stock_panels_tests)

  # Stock's character panel on the map: the server's orders for several mercs, and the same
  # picture on the client as stock draws of the campaign itself.
  add_executable(native_coop_map_character_tests tests/native_coop_map_character_tests.cpp)
  target_compile_definitions(native_coop_map_character_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_map_character_tests PRIVATE ${campaign_aim_hire_native_libraries})
  foreach(coop_map_character_part orders 640 1024 1280)
    add_test(NAME native_coop_map_character_${coop_map_character_part}
      COMMAND native_coop_map_character_tests ${coop_map_character_part})
    set_tests_properties(native_coop_map_character_${coop_map_character_part} PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 180)
  endforeach()
  add_dependencies(ja2_headless_tests native_coop_map_character_tests)

  # Stock's item box, stack popup, money box and key ring over that panel.
  add_executable(native_coop_item_box_tests tests/native_coop_item_box_tests.cpp)
  target_compile_definitions(native_coop_item_box_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_item_box_tests PRIVATE ${campaign_aim_hire_native_libraries})
  foreach(coop_box_screen 640 1024 1280)
    add_test(NAME native_coop_item_box_${coop_box_screen}
      COMMAND native_coop_item_box_tests ${coop_box_screen})
    set_tests_properties(native_coop_item_box_${coop_box_screen} PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 180)
  endforeach()
  add_dependencies(ja2_headless_tests native_coop_item_box_tests)

  # Stock's two inventories on the strategic map: a merc's and a sector's.
  add_executable(native_coop_client_map_inventory_tests tests/native_coop_client_map_inventory_tests.cpp)
  target_compile_definitions(native_coop_client_map_inventory_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_client_map_inventory_tests PRIVATE ${campaign_aim_hire_native_libraries})
  foreach(coop_map_inventory_screen 640 1024 1280)
    add_test(NAME native_coop_client_map_inventory_${coop_map_inventory_screen}
      COMMAND native_coop_client_map_inventory_tests ${coop_map_inventory_screen})
    set_tests_properties(native_coop_client_map_inventory_${coop_map_inventory_screen} PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 180)
  endforeach()
  add_dependencies(ja2_headless_tests native_coop_client_map_inventory_tests)

  # Stock's shop screen over that panel, on the pages of a server that the test plays.
  add_executable(native_coop_client_shop_tests tests/native_coop_client_shop_tests.cpp)
  target_compile_definitions(native_coop_client_shop_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_client_shop_tests PRIVATE ${campaign_aim_hire_native_libraries})
  foreach(coop_shop_screen 640 1024 1280)
    add_test(NAME native_coop_client_shop_${coop_shop_screen}
      COMMAND native_coop_client_shop_tests ${coop_shop_screen})
    set_tests_properties(native_coop_client_shop_${coop_shop_screen} PROPERTIES
      ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 180)
  endforeach()
  add_dependencies(ja2_headless_tests native_coop_client_shop_tests)

  add_executable(native_campaign_aim_arrival_tests tests/native_campaign_aim_arrival_tests.cpp)
  target_compile_definitions(native_campaign_aim_arrival_tests PRIVATE ${debugFlags})
  target_link_libraries(native_campaign_aim_arrival_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_campaign_aim_arrival COMMAND native_campaign_aim_arrival_tests)
  add_dependencies(ja2_headless_tests native_campaign_aim_arrival_tests)

  add_executable(native_coop_inventory_runtime_tests tests/native_coop_inventory_runtime_tests.cpp)
  target_compile_definitions(native_coop_inventory_runtime_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_inventory_runtime_tests PRIVATE ${campaign_aim_hire_native_libraries})
  add_test(NAME native_coop_inventory_runtime COMMAND native_coop_inventory_runtime_tests)
  set_tests_properties(native_coop_inventory_runtime PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_inventory_runtime_tests)

  # Exercise the shared native willingness reader against real profiles,
  # soldier repositories and campaign reputation, without installed assets.
  add_executable(native_campaign_aim_willingness_tests
    tests/native_campaign_aim_willingness_tests.cpp)
  target_compile_definitions(native_campaign_aim_willingness_tests PRIVATE ${debugFlags})
  get_target_property(campaign_aim_native_libraries ja2_headless_tests LINK_LIBRARIES)
  target_link_libraries(native_campaign_aim_willingness_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_campaign_aim_willingness COMMAND native_campaign_aim_willingness_tests)
  add_dependencies(ja2_headless_tests native_campaign_aim_willingness_tests)
  target_link_libraries(native_reinforcement_save_tests PRIVATE ${campaign_aim_native_libraries})
  add_executable(native_schedule_save_tests tests/native_schedule_save_tests.cpp)
  target_compile_definitions(native_schedule_save_tests PRIVATE ${debugFlags})
  target_link_libraries(native_schedule_save_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_schedule_save COMMAND native_schedule_save_tests)
  set_tests_properties(native_schedule_save PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_schedule_save_tests)
  add_executable(native_passive_checkpoint_tests tests/native_passive_checkpoint_tests.cpp)
  target_compile_definitions(native_passive_checkpoint_tests PRIVATE ${debugFlags})
  target_link_libraries(native_passive_checkpoint_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_passive_checkpoint COMMAND native_passive_checkpoint_tests)
  set_tests_properties(native_passive_checkpoint PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_passive_checkpoint_tests)
  add_executable(native_fence_path_start_tests tests/native_fence_path_start_tests.cpp)
  target_compile_definitions(native_fence_path_start_tests PRIVATE ${debugFlags})
  target_link_libraries(native_fence_path_start_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_fence_path_start COMMAND native_fence_path_start_tests)
  set_tests_properties(native_fence_path_start PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_fence_path_start_tests)
  add_executable(native_coop_move_preflight_tests tests/native_coop_move_preflight_tests.cpp)
  target_compile_definitions(native_coop_move_preflight_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_move_preflight_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_move_preflight COMMAND native_coop_move_preflight_tests)
  set_tests_properties(native_coop_move_preflight PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_move_preflight_tests)
  add_executable(native_coop_squad_orders_tests tests/native_coop_squad_orders_tests.cpp)
  target_compile_definitions(native_coop_squad_orders_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_squad_orders_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_squad_orders COMMAND native_coop_squad_orders_tests)
  set_tests_properties(native_coop_squad_orders PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_squad_orders_tests)
  add_executable(native_coop_shop_tests tests/native_coop_shop_tests.cpp)
  target_compile_definitions(native_coop_shop_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_shop_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_shop COMMAND native_coop_shop_tests)
  set_tests_properties(native_coop_shop PROPERTIES TIMEOUT 120)
  add_dependencies(ja2_headless_tests native_coop_shop_tests)
  add_executable(native_battle_resolution_tests tests/native_battle_resolution_tests.cpp)
  target_compile_definitions(native_battle_resolution_tests PRIVATE ${debugFlags})
  target_link_libraries(native_battle_resolution_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_battle_resolution COMMAND native_battle_resolution_tests)
  set_tests_properties(native_battle_resolution PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_battle_resolution_tests)

  # Read-only native evidence; this does not enable tactical checkpoint policy.
  add_executable(native_tactical_checkpoint_readiness_tests tests/native_tactical_checkpoint_readiness_tests.cpp)
  target_compile_definitions(native_tactical_checkpoint_readiness_tests PRIVATE ${debugFlags})
  target_link_libraries(native_tactical_checkpoint_readiness_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_tactical_checkpoint_readiness COMMAND native_tactical_checkpoint_readiness_tests)
  set_tests_properties(native_tactical_checkpoint_readiness PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_tactical_checkpoint_readiness_tests)

  # Actual playlist restoration must not consume the campaign random stream.
  add_executable(native_music_random_tests tests/native_music_random_tests.cpp)
  target_compile_definitions(native_music_random_tests PRIVATE ${debugFlags})
  target_link_libraries(native_music_random_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_music_random COMMAND native_music_random_tests)
  set_tests_properties(native_music_random PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_music_random_tests)

  add_executable(native_route_buffer_continuation_tests tests/native_route_buffer_continuation_tests.cpp)
  target_compile_definitions(native_route_buffer_continuation_tests PRIVATE ${debugFlags})
  target_link_libraries(native_route_buffer_continuation_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_route_buffer_continuation COMMAND native_route_buffer_continuation_tests)
  set_tests_properties(native_route_buffer_continuation PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_route_buffer_continuation_tests)

  # Instrument only this native fixture's transition object: array bounds
  # detects an exhausted cursor reading adjacent fields inside TacticalActor.
  add_executable(native_animation_route_cursor_tests
    tests/native_animation_route_cursor_tests.cpp Tactical/TacticalActorAnimationTransitions.cpp)
  target_compile_definitions(native_animation_route_cursor_tests PRIVATE ${debugFlags})
  target_link_libraries(native_animation_route_cursor_tests PRIVATE ${campaign_aim_native_libraries})
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      set(native_animation_bounds_sanitizer array-bounds)
    else()
      set(native_animation_bounds_sanitizer bounds)
    endif()
    target_compile_options(native_animation_route_cursor_tests PRIVATE
      -fsanitize=${native_animation_bounds_sanitizer} -fno-sanitize-recover=${native_animation_bounds_sanitizer})
    target_link_options(native_animation_route_cursor_tests PRIVATE -fsanitize=${native_animation_bounds_sanitizer})
  endif()
  add_test(NAME native_animation_route_cursor COMMAND native_animation_route_cursor_tests)
  set_tests_properties(native_animation_route_cursor PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_animation_route_cursor_tests)
  add_executable(native_campaign_economy_tests tests/native_campaign_economy_tests.cpp)
  target_compile_definitions(native_campaign_economy_tests PRIVATE ${debugFlags})
  target_link_libraries(native_campaign_economy_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_campaign_economy COMMAND native_campaign_economy_tests)
  add_dependencies(ja2_headless_tests native_campaign_economy_tests)
  # A new co-op campaign's options over the real game settings and features.
  add_executable(native_campaign_features_tests tests/native_campaign_features_tests.cpp)
  target_compile_definitions(native_campaign_features_tests PRIVATE ${debugFlags})
  target_link_libraries(native_campaign_features_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_campaign_features COMMAND native_campaign_features_tests)
  set_tests_properties(native_campaign_features PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_campaign_features_tests)

  # The co-op campaign stream: stock's own records out, and in again.
  add_executable(native_campaign_sections_tests tests/native_campaign_sections_tests.cpp)
  target_compile_definitions(native_campaign_sections_tests PRIVATE ${debugFlags})
  target_link_libraries(native_campaign_sections_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_campaign_sections COMMAND native_campaign_sections_tests)
  set_tests_properties(native_campaign_sections PROPERTIES TIMEOUT 60)
  add_dependencies(ja2_headless_tests native_campaign_sections_tests)

  # Stock's laptop on a co-op client: orders on the server, nothing on the client's copy.
  add_executable(native_coop_laptop_orders_tests tests/native_coop_laptop_orders_tests.cpp)
  target_compile_definitions(native_coop_laptop_orders_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_laptop_orders_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_laptop_orders COMMAND native_coop_laptop_orders_tests)
  set_tests_properties(native_coop_laptop_orders PROPERTIES TIMEOUT 60)
  add_dependencies(ja2_headless_tests native_coop_laptop_orders_tests)

  # Bobby Ray in a co-op campaign: one shelf for two players, the post and the airport.
  add_executable(native_coop_bobby_ray_tests tests/native_coop_bobby_ray_tests.cpp)
  target_compile_definitions(native_coop_bobby_ray_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_bobby_ray_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_bobby_ray COMMAND native_coop_bobby_ray_tests)
  set_tests_properties(native_coop_bobby_ray PROPERTIES TIMEOUT 60)
  add_dependencies(ja2_headless_tests native_coop_bobby_ray_tests)

  # Compose checked actor/event creation with exact native payment and history.
  add_executable(native_coop_aim_hire_transaction_tests tests/native_coop_aim_hire_transaction_tests.cpp)
  target_compile_definitions(native_coop_aim_hire_transaction_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_aim_hire_transaction_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_aim_hire_transaction COMMAND native_coop_aim_hire_transaction_tests)
  set_tests_properties(native_coop_aim_hire_transaction PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_aim_hire_transaction_tests)


  # Real native event failures must stop co-op frames and preserve legacy scopes.
  # Exact native death cleanup followed by read-only cold roster inspection.
  add_executable(native_coop_meanwhile_tests tests/native_coop_meanwhile_tests.cpp)
  target_compile_definitions(native_coop_meanwhile_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_meanwhile_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_meanwhile COMMAND native_coop_meanwhile_tests)
  add_test(NAME native_coop_meanwhile_stale COMMAND native_coop_meanwhile_tests --stale)
  add_test(NAME native_coop_meanwhile_stale_after_ack COMMAND native_coop_meanwhile_tests --stale-after-ack)
  add_test(NAME native_coop_meanwhile_failure COMMAND native_coop_meanwhile_tests --native-failure)
  add_test(NAME native_coop_meanwhile_after_a_line COMMAND native_coop_meanwhile_tests --after-a-line)
  add_test(NAME native_coop_meanwhile_foreign_lock COMMAND native_coop_meanwhile_tests --foreign-lock)
  set_tests_properties(native_coop_meanwhile native_coop_meanwhile_stale native_coop_meanwhile_stale_after_ack native_coop_meanwhile_failure
    native_coop_meanwhile_after_a_line native_coop_meanwhile_foreign_lock PROPERTIES TIMEOUT 30)
  add_executable(native_coop_scenes_tests tests/native_coop_scenes_tests.cpp)
  target_compile_definitions(native_coop_scenes_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_scenes_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_scenes COMMAND native_coop_scenes_tests)
  set_tests_properties(native_coop_scenes PROPERTIES TIMEOUT 60)
  add_dependencies(ja2_headless_tests native_coop_scenes_tests)
  add_dependencies(ja2_headless_tests native_coop_meanwhile_tests coop_campaign_meanwhile_tests)
  target_link_libraries(native_campaign_aim_hire_tests PRIVATE ${campaign_aim_native_libraries})
  target_link_libraries(native_campaign_aim_arrival_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_campaign_aim_arrival_dispatch COMMAND native_campaign_aim_arrival_tests --dispatch)
  add_executable(native_campaign_simulation_failure_tests tests/native_campaign_simulation_failure_tests.cpp)
  target_compile_definitions(native_campaign_simulation_failure_tests PRIVATE ${debugFlags})
  target_link_libraries(native_campaign_simulation_failure_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_campaign_simulation_failure COMMAND native_campaign_simulation_failure_tests)
  add_test(NAME native_campaign_simulation_failure_single_player COMMAND native_campaign_simulation_failure_tests --single-player)
  add_test(NAME native_campaign_simulation_failure_pvp COMMAND native_campaign_simulation_failure_tests --pvp)
  add_dependencies(ja2_headless_tests native_campaign_simulation_failure_tests)
  add_dependencies(ja2_headless_tests native_coop_meanwhile_tests)

  add_executable(native_coop_pending_hire_death_tests tests/native_coop_pending_hire_death_tests.cpp)
  target_compile_definitions(native_coop_pending_hire_death_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_pending_hire_death_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_pending_hire_death COMMAND native_coop_pending_hire_death_tests)
  add_test(NAME native_coop_pending_hire_capture COMMAND native_coop_pending_hire_death_tests --capture)
  add_dependencies(ja2_headless_tests native_coop_pending_hire_death_tests)

  # The talking-face overlay has a 50-character sector label, not 60.
  add_executable(native_sector_label_tests tests/native_sector_label_tests.cpp)
  target_compile_definitions(native_sector_label_tests PRIVATE ${debugFlags})
  target_link_libraries(native_sector_label_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_sector_label COMMAND native_sector_label_tests)
  add_dependencies(ja2_headless_tests native_sector_label_tests)

  # A native window swap must not leave a projectile using freed structure data.
  add_executable(native_bullet_window_tests tests/native_bullet_window_tests.cpp)
  target_compile_definitions(native_bullet_window_tests PRIVATE ${debugFlags})
  target_link_libraries(native_bullet_window_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_bullet_window COMMAND native_bullet_window_tests)
  add_dependencies(ja2_headless_tests native_bullet_window_tests)

  # Blood dropped off the map (a merc who bled to death this turn) reads no tile.
  add_executable(native_drop_blood_tests tests/native_drop_blood_tests.cpp)
  target_compile_definitions(native_drop_blood_tests PRIVATE ${debugFlags})
  target_link_libraries(native_drop_blood_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_drop_blood COMMAND native_drop_blood_tests)
  add_dependencies(ja2_headless_tests native_drop_blood_tests)

  # An army group with no movement orders joins a battle late from a random edge (stock asserted).
  add_executable(native_pending_enemy_edge_tests tests/native_pending_enemy_edge_tests.cpp)
  target_compile_definitions(native_pending_enemy_edge_tests PRIVATE ${debugFlags})
  target_link_libraries(native_pending_enemy_edge_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_pending_enemy_edge COMMAND native_pending_enemy_edge_tests)
  add_dependencies(ja2_headless_tests native_pending_enemy_edge_tests)

  # The co-op exit walk's last step onto stairs (an exit tile a structure stands on) is taken, as stock's walk takes it.
  add_executable(native_exit_step_tests tests/native_exit_step_tests.cpp)
  target_compile_definitions(native_exit_step_tests PRIVATE ${debugFlags})
  target_link_libraries(native_exit_step_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_exit_step COMMAND native_exit_step_tests)
  add_dependencies(ja2_headless_tests native_exit_step_tests)

  # Exercise real turn decay at both ends of the public knowledge table.
  add_executable(native_opplist_decay_tests tests/native_opplist_decay_tests.cpp)
  target_compile_definitions(native_opplist_decay_tests PRIVATE ${debugFlags})
  target_link_libraries(native_opplist_decay_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_opplist_decay_heard COMMAND native_opplist_decay_tests)
  add_test(NAME native_opplist_decay_seen COMMAND native_opplist_decay_tests --seen)
  add_dependencies(ja2_headless_tests native_opplist_decay_tests)

  # Dedicated Debug servers must recover without a local AI inspection UI.
  add_executable(native_ai_deadlock_tests tests/native_ai_deadlock_tests.cpp)
  target_compile_definitions(native_ai_deadlock_tests PRIVATE ${debugFlags})
  target_link_libraries(native_ai_deadlock_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_ai_deadlock_dedicated COMMAND native_ai_deadlock_tests)
  add_test(NAME native_ai_deadlock_interactive COMMAND native_ai_deadlock_tests --interactive)
  set_tests_properties(native_ai_deadlock_dedicated native_ai_deadlock_interactive PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_ai_deadlock_tests)

  add_executable(native_coop_surrender_tests tests/native_coop_surrender_tests.cpp)
  target_compile_definitions(native_coop_surrender_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_surrender_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_surrender COMMAND native_coop_surrender_tests)
  add_test(NAME native_coop_surrender_stale COMMAND native_coop_surrender_tests --stale)
  add_test(NAME native_coop_native_prompts COMMAND native_coop_surrender_tests --native-prompts)
  add_test(NAME native_coop_creature_attack COMMAND native_coop_surrender_tests --creatures)
  add_test(NAME native_coop_assignments COMMAND native_coop_surrender_tests --assignments)
  add_test(NAME native_coop_speech COMMAND native_coop_surrender_tests --speech)
  set_tests_properties(native_coop_surrender native_coop_surrender_stale native_coop_native_prompts native_coop_creature_attack native_coop_assignments
    native_coop_speech
    PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_surrender_tests)
  add_executable(native_coop_battle_notice_tests tests/native_coop_battle_notice_tests.cpp)
  target_compile_definitions(native_coop_battle_notice_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_battle_notice_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_battle_notice COMMAND native_coop_battle_notice_tests)
  add_test(NAME native_coop_battle_notice_stale COMMAND native_coop_battle_notice_tests --stale)
  add_test(NAME native_coop_battle_notice_stale_after_ack COMMAND native_coop_battle_notice_tests --stale-after-ack)
  add_test(NAME native_coop_battle_notice_capture COMMAND native_coop_battle_notice_tests --capture)
  add_test(NAME native_coop_battle_notice_creatures COMMAND native_coop_battle_notice_tests --creatures)
  add_test(NAME native_coop_battle_notice_late_sector_loss COMMAND native_coop_battle_notice_tests --late-sector-loss)
  add_test(NAME native_coop_head_miner COMMAND native_coop_battle_notice_tests --head-miner)
  add_test(NAME native_coop_militia_notice COMMAND native_coop_battle_notice_tests --militia)
  set_tests_properties(native_coop_militia_notice native_coop_battle_notice native_coop_battle_notice_stale native_coop_battle_notice_stale_after_ack native_coop_battle_notice_capture native_coop_battle_notice_creatures native_coop_battle_notice_late_sector_loss native_coop_head_miner PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_battle_notice_tests)
  add_executable(native_coop_battle_events_tests tests/native_coop_battle_events_tests.cpp)
  target_compile_definitions(native_coop_battle_events_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_battle_events_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_battle_events COMMAND native_coop_battle_events_tests)
  set_tests_properties(native_coop_battle_events PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_battle_events_tests)
  add_executable(native_coop_map_boxes_tests tests/native_coop_map_boxes_tests.cpp)
  target_compile_definitions(native_coop_map_boxes_tests PRIVATE ${debugFlags}
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  target_link_libraries(native_coop_map_boxes_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_map_boxes COMMAND native_coop_map_boxes_tests)
  add_test(NAME native_coop_map_boxes_dismiss COMMAND native_coop_map_boxes_tests --dismiss)
  set_tests_properties(native_coop_map_boxes native_coop_map_boxes_dismiss PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_map_boxes_tests)
  add_executable(native_coop_map_inventory_tests tests/native_coop_map_inventory_tests.cpp)
  target_compile_definitions(native_coop_map_inventory_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_map_inventory_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_map_inventory COMMAND native_coop_map_inventory_tests)
  set_tests_properties(native_coop_map_inventory PROPERTIES TIMEOUT 60)
  add_dependencies(ja2_headless_tests native_coop_map_inventory_tests)
  add_executable(native_load_idle_animation_tests tests/native_load_idle_animation_tests.cpp)
  target_compile_definitions(native_load_idle_animation_tests PRIVATE ${debugFlags})
  target_link_libraries(native_load_idle_animation_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_load_idle_animation COMMAND native_load_idle_animation_tests)
  set_tests_properties(native_load_idle_animation PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_load_idle_animation_tests)
  add_executable(native_checkpoint_runtime_evidence_tests tests/native_checkpoint_runtime_evidence_tests.cpp)
  target_compile_definitions(native_checkpoint_runtime_evidence_tests PRIVATE ${debugFlags})
  target_link_libraries(native_checkpoint_runtime_evidence_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_checkpoint_runtime_evidence COMMAND native_checkpoint_runtime_evidence_tests)
  add_dependencies(ja2_headless_tests native_checkpoint_runtime_evidence_tests)
  add_executable(native_coop_remote_attack_completion_tests tests/native_coop_remote_attack_completion_tests.cpp)
  target_compile_definitions(native_coop_remote_attack_completion_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_remote_attack_completion_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_remote_attack_completion COMMAND native_coop_remote_attack_completion_tests)
  add_test(NAME native_coop_remote_attack_completion_points COMMAND native_coop_remote_attack_completion_tests --points-only)
  add_test(NAME native_coop_attack_lifecycle COMMAND native_coop_remote_attack_completion_tests --attack-lifecycle)
  add_test(NAME native_coop_suppression_stance_cost COMMAND native_coop_remote_attack_completion_tests --suppression-stance)
  add_test(NAME native_coop_stance_command COMMAND native_coop_remote_attack_completion_tests --stance-command)
  add_test(NAME native_coop_melee_approach COMMAND native_coop_remote_attack_completion_tests --melee-approach)
  add_test(NAME native_coop_launch COMMAND native_coop_remote_attack_completion_tests --launch)
  set_tests_properties(native_coop_remote_attack_completion native_coop_remote_attack_completion_points native_coop_attack_lifecycle native_coop_suppression_stance_cost native_coop_stance_command native_coop_melee_approach native_coop_launch PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_remote_attack_completion_tests)

  # Queued medical input uses the shipping controller, replica, private cache and input manager.
  add_executable(native_coop_medical_input_tests tests/native_coop_medical_input_tests.cpp)
  target_compile_definitions(native_coop_medical_input_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_medical_input_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_medical_input COMMAND native_coop_medical_input_tests)
  set_tests_properties(native_coop_medical_input PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_medical_input_tests)

  # What the co-op battle view puts into the world stands there for one picture only.
  add_executable(native_coop_battle_view_tests tests/native_coop_battle_view_tests.cpp)
  target_compile_definitions(native_coop_battle_view_tests PRIVATE ${debugFlags})
  target_link_libraries(native_coop_battle_view_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_coop_battle_view COMMAND native_coop_battle_view_tests)
  set_tests_properties(native_coop_battle_view PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_coop_battle_view_tests)

  # Isolated ROOT integration checks for the reviewed medical command graft.
  add_executable(native_integrated_first_aid_tests tests/native_integrated_first_aid_tests.cpp)
  target_compile_definitions(native_integrated_first_aid_tests PRIVATE ${debugFlags})
  target_link_libraries(native_integrated_first_aid_tests PRIVATE ${campaign_aim_native_libraries})
  add_test(NAME native_integrated_first_aid_allocation_failure COMMAND native_integrated_first_aid_tests)
  foreach(integrated_aid_case IN ITEMS missing-animation missing-mapping missing-prone-mapping standing-missing-mapping standing-start prone-start native-success prone-recipient prone-pair auto-bandage lying-patient cowering water)
    string(REPLACE "-" "_" integrated_aid_name ${integrated_aid_case})
    add_test(NAME native_integrated_first_aid_${integrated_aid_name}
      COMMAND native_integrated_first_aid_tests --${integrated_aid_case})
    set_tests_properties(native_integrated_first_aid_${integrated_aid_name} PROPERTIES TIMEOUT 30)
  endforeach()
  set_tests_properties(native_integrated_first_aid_allocation_failure PROPERTIES TIMEOUT 30)
  add_dependencies(ja2_headless_tests native_integrated_first_aid_tests)

  set_tests_properties(native_campaign_aim_arrival native_campaign_aim_arrival_dispatch PROPERTIES TIMEOUT 30)

  # SimulationRandom installation is process-lifetime state. Run the strict
  # checkpoint coordinator in a fresh process before any legacy RNG accessor
  # can seal the default source.
  add_test(NAME ja2_headless_strict_runtime_execution
    COMMAND ja2_headless_tests --strict-runtime-execution)
  # Shutdown is process-lifetime state; isolate native combat cleanup checks
  # from the regular suite's running-game context.
  add_test(NAME ja2_headless_combat_shutdown_lifecycle
    COMMAND ja2_headless_tests --combat-shutdown-lifecycle)
  add_test(NAME ja2_headless_partial_auto_reload
    COMMAND ja2_headless_tests --partial-auto-reload)
  add_test(NAME ja2_headless_instant_interrupt_pending
    COMMAND ja2_headless_tests --instant-interrupt-pending)
  add_test(NAME ja2_headless_authoritative_first_aid
    COMMAND ja2_headless_tests --authoritative-first-aid)
  add_test(NAME ja2_headless_authoritative_portraits
    COMMAND ja2_headless_tests --authoritative-portraits)
  # These native regressions need isolated process state. In particular, the
  # first-aid fixture injects allocation failures without shipping test hooks.
  foreach(native_dispatch_test IN ITEMS
      native_actor_structure native_coop_arrival native_coop_defensive_arrival native_coop_travel_commit native_coop_exit_grid native_coop_travel native_campaign_groups native_campaign_map native_campaign_knowledge native_campaign_time_controls equipment_change_dispatch authoritative_first_aid_failure authoritative_inventory_swap native_coop_skills native_coop_world_use native_coop_saves
      authoritative_item_box
      authoritative_inventory_transfer authoritative_ground_pickup authoritative_ground_drop native_coop_on_assignment_battle native_coop_routes native_coop_auto_resolve native_coop_vehicles)
    add_executable(${native_dispatch_test}_tests tests/${native_dispatch_test}_tests.cpp)
    target_compile_definitions(${native_dispatch_test}_tests PRIVATE ${debugFlags})
    target_link_libraries(${native_dispatch_test}_tests PRIVATE SDL3::SDL3)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_libraries(${native_dispatch_test}_tests PRIVATE -Wl,--start-group)
    endif()
    target_link_libraries(${native_dispatch_test}_tests PRIVATE ${Ja2_Libraries} JA2_ENGLISH_i18n)
    foreach(lib IN LISTS Ja2_Libs)
      target_link_libraries(${native_dispatch_test}_tests PRIVATE JA2_${lib})
    endforeach()
    if(TARGET EXPAT::EXPAT)
      target_link_libraries(${native_dispatch_test}_tests PRIVATE EXPAT::EXPAT)
    elseif(TARGET expat)
      target_link_libraries(${native_dispatch_test}_tests PRIVATE expat)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_libraries(${native_dispatch_test}_tests PRIVATE -Wl,--end-group)
    endif()
    add_test(NAME ${native_dispatch_test} COMMAND ${native_dispatch_test}_tests)
  endforeach()
  add_test(NAME native_coop_exit_grid_menu COMMAND native_coop_exit_grid_tests --menu)
  target_compile_definitions(native_coop_travel_commit_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  target_compile_definitions(native_coop_routes_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  target_compile_definitions(native_coop_arrival_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  target_compile_definitions(native_coop_defensive_arrival_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  target_compile_definitions(native_coop_on_assignment_battle_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  target_compile_definitions(native_coop_auto_resolve_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  foreach(auto_resolve_case IN ITEMS militia server-stops retreat surrender one-surrenders crowd creatures creatures-militia creatures-win)
    add_test(NAME native_coop_auto_resolve_${auto_resolve_case}
      COMMAND native_coop_auto_resolve_tests --${auto_resolve_case})
  endforeach()
  set_tests_properties(native_coop_auto_resolve native_coop_auto_resolve_militia native_coop_auto_resolve_server-stops
    native_coop_auto_resolve_retreat native_coop_auto_resolve_surrender native_coop_auto_resolve_one-surrenders native_coop_auto_resolve_crowd
    native_coop_auto_resolve_creatures native_coop_auto_resolve_creatures-militia native_coop_auto_resolve_creatures-win PROPERTIES TIMEOUT 60)
  target_compile_definitions(native_coop_vehicles_tests PRIVATE
    NATIVE_COOP_TRAVEL_FIXTURE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/coop_travel")
  foreach(vehicle_case IN ITEMS flight debt shot-down questions sector exit-menu)
    add_test(NAME native_coop_vehicles_${vehicle_case}
      COMMAND native_coop_vehicles_tests --${vehicle_case})
  endforeach()
  foreach(assignment_case IN ITEMS patient with-squad dead landed unconscious captive spy vehicle closed escort escorted robot in-sector hiding)
    add_test(NAME native_coop_on_assignment_battle_${assignment_case}
      COMMAND native_coop_on_assignment_battle_tests --${assignment_case})
  endforeach()
  add_test(NAME native_coop_defensive_arrival_pending_hire
    COMMAND native_coop_defensive_arrival_tests --pending-hire)
  add_test(NAME native_coop_defensive_arrival_invasion
    COMMAND native_coop_defensive_arrival_tests --invasion)
  add_test(NAME native_coop_defensive_arrival_retreat
    COMMAND native_coop_defensive_arrival_tests --retreat)
  add_test(NAME native_coop_defensive_arrival_loaded_sector
    COMMAND native_coop_defensive_arrival_tests --loaded-sector)
  add_test(NAME native_coop_defensive_arrival_militia_stays
    COMMAND native_coop_defensive_arrival_tests --militia-stays)
  add_test(NAME native_coop_defensive_arrival_meets_somebody
    COMMAND native_coop_defensive_arrival_tests --meets-somebody)
  add_test(NAME native_coop_defensive_arrival_soldiers_land
    COMMAND native_coop_defensive_arrival_tests --soldiers-land)
  foreach(arrival_case IN ITEMS battle coordinate coordinate-together coordinate-alone coordinate-onward coordinate-three bloodcats nonfinal stale capacity multiple invalid ambush deployment scout retreat concealed reinforcements prepare-failure retreat-action retreat-failure retreat-warning-failure)
    add_test(NAME native_coop_arrival_${arrival_case} COMMAND native_coop_arrival_tests --${arrival_case})
    set_tests_properties(native_coop_arrival_${arrival_case} PROPERTIES TIMEOUT 30)
  endforeach()
  # The same scenarios with the server stopped and resumed on the pending
  # decision (6.5), before and, for a battle, after its preparation.
  foreach(arrival_case IN ITEMS wilderness nonfinal multiple coordinate coordinate-together coordinate-alone battle bloodcats ambush deployment scout retreat concealed reinforcements retreat-action)
    add_test(NAME native_coop_arrival_saved_${arrival_case} COMMAND native_coop_arrival_tests --${arrival_case} --saved)
    set_tests_properties(native_coop_arrival_saved_${arrival_case} PROPERTIES TIMEOUT 30)
  endforeach()
  # A self-linked group must fail the map capture, not hang it.
  set_tests_properties(native_campaign_map native_campaign_knowledge PROPERTIES TIMEOUT 30)
  add_test(NAME authoritative_inventory_swap_copy_failure COMMAND authoritative_inventory_swap_tests --copy-failure)
  add_test(NAME authoritative_inventory_swap_missing_light COMMAND authoritative_inventory_swap_tests --missing-light)
  add_test(NAME authoritative_inventory_swap_missing_animation COMMAND authoritative_inventory_swap_tests --missing-animation)
  set_tests_properties(authoritative_inventory_swap authoritative_inventory_swap_copy_failure
    authoritative_inventory_swap_missing_light authoritative_inventory_swap_missing_animation PROPERTIES TIMEOUT 30)
  add_test(NAME authoritative_first_aid_missing_animation
    COMMAND authoritative_first_aid_failure_tests --missing-animation)
  add_test(NAME authoritative_first_aid_standing_start
    COMMAND authoritative_first_aid_failure_tests --standing-start)
  add_test(NAME authoritative_ground_pickup_removal_failure
    COMMAND authoritative_ground_pickup_tests --removal-failure)
  add_test(NAME authoritative_ground_drop_identity_exhausted
    COMMAND authoritative_ground_drop_tests --identity-exhausted)
  add_test(NAME authoritative_inventory_transfer_missing_animation
    COMMAND authoritative_inventory_transfer_tests --missing-animation)
  # Exercise the real engine-coupled legacy server.cpp admission and relay
  # callbacks through production loopback framing without installed game data.
  add_test(NAME legacy_embedded_host_loopback
    COMMAND ja2_headless_tests --legacy-host-loopback)
  set_tests_properties(legacy_embedded_host_loopback PROPERTIES
    SKIP_RETURN_CODE 77
    TIMEOUT 30)
  # CI's sanitizer slice builds this target directly before running the full
  # registered test set, so keep focused compile guards in that build closure.
  add_dependencies(ja2_headless_tests tactical_actor_header_tests)
  add_dependencies(ja2_headless_tests tactical_actor_api_headers_tests)
  add_dependencies(ja2_headless_tests tactical_actor_service_api_headers_tests)
  add_dependencies(ja2_headless_tests native_actor_structure_tests native_coop_arrival_tests native_coop_defensive_arrival_tests native_coop_travel_commit_tests native_coop_exit_grid_tests native_coop_travel_tests native_campaign_groups_tests native_campaign_map_tests native_campaign_knowledge_tests native_campaign_time_controls_tests equipment_change_dispatch_tests native_coop_skills_tests native_coop_world_use_tests native_coop_saves_tests
    authoritative_first_aid_failure_tests authoritative_inventory_swap_tests
    authoritative_item_box_tests
    authoritative_inventory_transfer_tests authoritative_ground_pickup_tests authoritative_ground_drop_tests native_coop_on_assignment_battle_tests native_coop_auto_resolve_tests native_coop_routes_tests native_coop_vehicles_tests)

  # Opt-in installed-data gameplay driver. Only this entry-point object renames
  # its GameLoop call: the test wrapper runs the unchanged game loop, then reads
  # the committed client replica and submits ordinary controller intents. No
  # test input hook or command-line option is compiled into the shipped apps.
  if(UNIX)
    add_library(ja2_coop_installed_test_entry OBJECT sgp/sgp.cpp)
    set_target_properties(ja2_coop_installed_test_entry PROPERTIES
      EXCLUDE_FROM_ALL TRUE)
    target_compile_definitions(ja2_coop_installed_test_entry PRIVATE
      ${debugFlags} GameLoop=FullEngineCoopInstalledTestGameLoop)
    target_link_libraries(ja2_coop_installed_test_entry PRIVATE
      SDL3::SDL3 JA2::RuntimeAdapter)
    add_executable(full_engine_coop_installed_client EXCLUDE_FROM_ALL
      tests/full_engine_coop_installed_client.cpp
      tests/installed_gallery_view.cpp
      $<TARGET_OBJECTS:ja2_coop_installed_test_entry>)
    target_compile_definitions(full_engine_coop_installed_client PRIVATE
      ${debugFlags})
    target_link_libraries(full_engine_coop_installed_client PRIVATE SDL3::SDL3)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_libraries(full_engine_coop_installed_client PRIVATE
        -Wl,--start-group)
    endif()
    target_link_libraries(full_engine_coop_installed_client PRIVATE
      ${Ja2_Libraries} JA2_ENGLISH_i18n)
    foreach(lib IN LISTS Ja2_Libs)
      target_link_libraries(full_engine_coop_installed_client PRIVATE JA2_${lib})
    endforeach()
    if(TARGET EXPAT::EXPAT)
      target_link_libraries(full_engine_coop_installed_client PRIVATE EXPAT::EXPAT)
    elseif(TARGET expat)
      target_link_libraries(full_engine_coop_installed_client PRIVATE expat)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      target_link_libraries(full_engine_coop_installed_client PRIVATE
        -Wl,--end-group)
    endif()
    # Separate opt-in native battle-entry fixture, also using the real boot and
    # loader. Scenario setup is confined to this executable, never the apps.
    add_executable(full_engine_coop_installed_entry EXCLUDE_FROM_ALL
      tests/full_engine_coop_installed_entry.cpp
      tests/installed_gallery_stage.cpp
      tests/installed_gallery_view.cpp
      $<TARGET_OBJECTS:ja2_coop_installed_test_entry>)
    target_compile_definitions(full_engine_coop_installed_entry PRIVATE ${debugFlags})
    get_target_property(coop_installed_driver_libraries full_engine_coop_installed_client LINK_LIBRARIES)
    target_link_libraries(full_engine_coop_installed_entry PRIVATE ${coop_installed_driver_libraries})
    # The ordinary game played without a window on installed data, by the same
    # wrapper around the real loop (tests/installed_single_player.py).
    add_executable(installed_single_player EXCLUDE_FROM_ALL
      tests/installed_single_player.cpp
      tests/installed_gallery_stage.cpp
      tests/installed_gallery_view.cpp
      $<TARGET_OBJECTS:ja2_coop_installed_test_entry>)
    target_compile_definitions(installed_single_player PRIVATE ${debugFlags})
    target_link_libraries(installed_single_player PRIVATE ${coop_installed_driver_libraries})
  endif()

  # Focused platform/VFS/input/audio lifecycle coverage. It deliberately uses
  # a separate process from the broad headless suite so global compatibility
  # managers can be initialized, torn down, and faulted independently.
  add_executable(platform_legacy_tests tests/platform_legacy_tests.cpp)
  target_compile_definitions(platform_legacy_tests PRIVATE ${debugFlags})
  target_link_libraries(platform_legacy_tests PRIVATE SDL3::SDL3)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(platform_legacy_tests PRIVATE -Wl,--start-group)
  endif()
  target_link_libraries(platform_legacy_tests PRIVATE ${Ja2_Libraries} JA2_ENGLISH_i18n)
  foreach(lib IN LISTS Ja2_Libs)
    target_link_libraries(platform_legacy_tests PRIVATE JA2_${lib})
  endforeach()
  if(TARGET EXPAT::EXPAT)
    target_link_libraries(platform_legacy_tests PRIVATE EXPAT::EXPAT)
  elseif(TARGET expat)
    target_link_libraries(platform_legacy_tests PRIVATE expat)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(platform_legacy_tests PRIVATE -Wl,--end-group)
  endif()
  add_test(NAME platform_legacy COMMAND platform_legacy_tests)
  # Ledger failures must exercise the real native state and private VFS, not a
  # mirror of the persistence algorithm. Reuse the full native link closure.
  add_executable(campaign_ledger_tests tests/campaign_ledger_tests.cpp)
  target_compile_definitions(campaign_ledger_tests PRIVATE ${debugFlags})
  get_target_property(campaign_ledger_native_libraries platform_legacy_tests LINK_LIBRARIES)
  target_link_libraries(campaign_ledger_tests PRIVATE ${campaign_ledger_native_libraries})
  add_test(NAME campaign_ledger COMMAND campaign_ledger_tests)

  # Both suites exercise fixed-name legacy VFS/profile fixtures. Keep only
  # those two mutually exclusive while allowing the remaining CTests to run
  # in parallel.
  set_tests_properties(ja2_headless platform_legacy PROPERTIES
    RESOURCE_LOCK ja2_legacy_vfs_profile)
  set_tests_properties(platform_legacy PROPERTIES ENVIRONMENT
    "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")

  # Passive co-op clients reuse only renderer-facing TileEngine world state.
  # Keep this lifecycle/failure-rollback coverage in its own process so it can
  # deliberately manipulate the legacy singleton storage without colliding
  # with the broad headless suite.
  add_executable(static_presentation_world_lifecycle_tests
    tests/static_presentation_world_lifecycle_tests.cpp)
  target_compile_definitions(static_presentation_world_lifecycle_tests
    PRIVATE ${debugFlags})
  target_link_libraries(static_presentation_world_lifecycle_tests
    PRIVATE SDL3::SDL3)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(static_presentation_world_lifecycle_tests
      PRIVATE -Wl,--start-group)
  endif()
  target_link_libraries(static_presentation_world_lifecycle_tests
    PRIVATE ${Ja2_Libraries} JA2_ENGLISH_i18n)
  foreach(lib IN LISTS Ja2_Libs)
    target_link_libraries(static_presentation_world_lifecycle_tests
      PRIVATE JA2_${lib})
  endforeach()
  if(TARGET EXPAT::EXPAT)
    target_link_libraries(static_presentation_world_lifecycle_tests
      PRIVATE EXPAT::EXPAT)
  elseif(TARGET expat)
    target_link_libraries(static_presentation_world_lifecycle_tests
      PRIVATE expat)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(static_presentation_world_lifecycle_tests
      PRIVATE -Wl,--end-group)
  endif()
  add_test(NAME static_presentation_world_lifecycle
    COMMAND static_presentation_world_lifecycle_tests)
  set_tests_properties(static_presentation_world_lifecycle PROPERTIES
    RESOURCE_LOCK ja2_legacy_vfs_profile
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")

  # The passive renderer shares legacy camera bounds/correction math, but it
  # must not drive dialog/input/UI/debug/audio state. Exercise both policies
  # against the production TileEngine globals without installed game data.
  add_executable(static_presentation_scrolling_tests
    tests/static_presentation_scrolling_tests.cpp)
  target_compile_definitions(static_presentation_scrolling_tests
    PRIVATE ${debugFlags})
  target_link_libraries(static_presentation_scrolling_tests PRIVATE SDL3::SDL3)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(static_presentation_scrolling_tests
      PRIVATE -Wl,--start-group)
  endif()
  target_link_libraries(static_presentation_scrolling_tests
    PRIVATE ${Ja2_Libraries} JA2_ENGLISH_i18n)
  foreach(lib IN LISTS Ja2_Libs)
    target_link_libraries(static_presentation_scrolling_tests
      PRIVATE JA2_${lib})
  endforeach()
  if(TARGET EXPAT::EXPAT)
    target_link_libraries(static_presentation_scrolling_tests
      PRIVATE EXPAT::EXPAT)
  elseif(TARGET expat)
    target_link_libraries(static_presentation_scrolling_tests PRIVATE expat)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(static_presentation_scrolling_tests
      PRIVATE -Wl,--end-group)
  endif()
  add_test(NAME static_presentation_scrolling
    COMMAND static_presentation_scrolling_tests)
  set_tests_properties(static_presentation_scrolling PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")

  # Renderer actor projection owns a fixed hidden/staged repository pair and
  # exercises merc-only publication, rollback, and repository restoration in
  # a dedicated process without requiring installed game data.
  add_executable(full_engine_coop_client_presentation_actor_proxy_bank_tests
    tests/full_engine_coop_client_presentation_actor_proxy_bank_tests.cpp)
  target_compile_definitions(
    full_engine_coop_client_presentation_actor_proxy_bank_tests
    PRIVATE ${debugFlags})
  target_link_libraries(
    full_engine_coop_client_presentation_actor_proxy_bank_tests
    PRIVATE SDL3::SDL3)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(
      full_engine_coop_client_presentation_actor_proxy_bank_tests
      PRIVATE -Wl,--start-group)
  endif()
  target_link_libraries(
    full_engine_coop_client_presentation_actor_proxy_bank_tests
    PRIVATE ${Ja2_Libraries} JA2_ENGLISH_i18n)
  foreach(lib IN LISTS Ja2_Libs)
    target_link_libraries(
      full_engine_coop_client_presentation_actor_proxy_bank_tests
      PRIVATE JA2_${lib})
  endforeach()
  if(TARGET EXPAT::EXPAT)
    target_link_libraries(
      full_engine_coop_client_presentation_actor_proxy_bank_tests
      PRIVATE EXPAT::EXPAT)
  elseif(TARGET expat)
    target_link_libraries(
      full_engine_coop_client_presentation_actor_proxy_bank_tests
      PRIVATE expat)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(
      full_engine_coop_client_presentation_actor_proxy_bank_tests
      PRIVATE -Wl,--end-group)
  endif()
  add_test(NAME full_engine_coop_client_presentation_actor_proxy_bank
    COMMAND full_engine_coop_client_presentation_actor_proxy_bank_tests)
  set_tests_properties(
    full_engine_coop_client_presentation_actor_proxy_bank PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endif()
