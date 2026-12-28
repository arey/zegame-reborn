# The map editor: its core, then its window.
add_library(zegame_editor STATIC EXCLUDE_FROM_ALL
    EditorWindow.cpp
    LevelLibrary.cpp
    MapCanvas.cpp
    MapChecks.cpp
    MapDocument.cpp
    MapExchange.cpp
    MapFile.cpp
    MapScene.cpp
    Scripts.cpp
    TileCatalog.cpp
)
target_include_directories(zegame_editor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
                           ${PROJECT_SOURCE_DIR}/platform/sdl3)
target_link_libraries(zegame_editor PUBLIC zegame_engine PRIVATE imgui)
zg_strict_warnings(EditorWindow.cpp LevelLibrary.cpp MapCanvas.cpp MapChecks.cpp
                   MapDocument.cpp MapExchange.cpp MapFile.cpp MapScene.cpp Scripts.cpp TileCatalog.cpp)

if(EMSCRIPTEN)
    target_sources(zegame_editor PRIVATE WebPage.cpp)
    zg_strict_warnings(WebPage.cpp)
endif()

# Not on phones.
if(NOT ANDROID)
    add_executable(zegame-editor main.cpp)
    target_link_libraries(zegame-editor PRIVATE zegame_editor)
    zg_strict_warnings(main.cpp)
    # Next to the game, which it starts to try a map.
    set_target_properties(zegame-editor PROPERTIES
                          RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/game)
    if(WIN32)
        set(ZG_PROGRAM ZeGame-Editeur)
        configure_file(${PROJECT_SOURCE_DIR}/game/package/zegame.rc.in editor.rc @ONLY)
        target_sources(zegame-editor PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/editor.rc
                       ${PROJECT_SOURCE_DIR}/game/package/zegame.manifest)
    endif()
endif()
