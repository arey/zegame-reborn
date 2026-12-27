cmake_minimum_required(VERSION 3.25)

project(ZeGameReborn VERSION 2.0.0 LANGUAGES C CXX)

option(ZG_MULTIPLAYER "Build the original multiplayer code (not ported yet)" OFF)
if(ZG_MULTIPLAYER)
    message(FATAL_ERROR "ZG_MULTIPLAYER is not ported yet: keep it OFF.")
endif()

option(ZG_PACKAGE "Build the game as it is distributed: see cmake/Package.cmake" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

include(CTest)
include(cmake/Dependencies.cmake)
include(cmake/Warnings.cmake)

# Game engine: original code plus its SDL3 platform layer. The two sides call each other,
# so they form a single library.
file(GLOB ZG_ENGINE_SOURCES CONFIGURE_DEPENDS engine/*.cpp)
file(GLOB ZG_PLATFORM_SOURCES CONFIGURE_DEPENDS compat/*.cpp platform/sdl3/*.cpp)

add_library(zegame_engine STATIC ${ZG_ENGINE_SOURCES} ${ZG_PLATFORM_SOURCES})
target_include_directories(zegame_engine PUBLIC compat engine)
# Same switches as the original Visual C++ project.
target_compile_definitions(zegame_engine PUBLIC VISUALC=1 MICROSOFT=1 NEW_FILE_MANAGER=1)
if(MSVC)
    # M_PI, and no warning for the standard functions that Microsoft replaced (fopen, strcpy...).
    target_compile_definitions(zegame_engine PUBLIC _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
endif()
target_link_libraries(zegame_engine PUBLIC SDL3::SDL3 PRIVATE miniaudio imgui)
zg_engine_warnings(${ZG_ENGINE_SOURCES})
zg_strict_warnings(${ZG_PLATFORM_SOURCES})

if(ANDROID) # loaded by the Java activity of SDL: see android/
    add_library(zegame SHARED game/main.cpp)
    set_target_properties(zegame PROPERTIES OUTPUT_NAME main)
else()
    add_executable(zegame game/main.cpp)
endif()
# Whole archive: a missing engine or platform function fails the build, even if unused so far.
target_link_libraries(zegame PRIVATE $<LINK_LIBRARY:WHOLE_ARCHIVE,zegame_engine>)
target_compile_definitions(zegame PRIVATE ZG_VERSION="${PROJECT_VERSION}")
target_include_directories(zegame PRIVATE platform/sdl3)
zg_strict_warnings(game/main.cpp)
set_target_properties(zegame PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/game)

if(WIN32)
    set(ZG_PROGRAM ZeGame)
    configure_file(game/package/zegame.rc.in zegame.rc @ONLY)
    target_sources(zegame PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/zegame.rc game/package/zegame.manifest)
endif()

add_subdirectory(editor)

if(EMSCRIPTEN)
    include(cmake/Web.cmake)
elseif(ZG_PACKAGE)
    include(cmake/Package.cmake)
endif()

add_subdirectory(tools/zgpak)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
