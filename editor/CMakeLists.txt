# The map editor: its core, then its window.
add_library(zegame_editor STATIC EXCLUDE_FROM_ALL
    EditorWindow.cpp
    LevelLibrary.cpp
    MapCanvas.cpp
    MapDocument.cpp
    MapFile.cpp
    MapScene.cpp
    TileCatalog.cpp
)
target_include_directories(zegame_editor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(zegame_editor PRIVATE ${PROJECT_SOURCE_DIR}/platform/sdl3)
target_link_libraries(zegame_editor PUBLIC zegame_engine PRIVATE imgui)
zg_strict_warnings(EditorWindow.cpp LevelLibrary.cpp MapCanvas.cpp MapDocument.cpp MapFile.cpp
                   MapScene.cpp TileCatalog.cpp)

# Not in the browser, on phones nor in the packages of the players for now.
if(NOT EMSCRIPTEN AND NOT ANDROID AND NOT ZG_PACKAGE)
    add_executable(zegame-editor main.cpp)
    target_link_libraries(zegame-editor PRIVATE zegame_editor)
    zg_strict_warnings(main.cpp)
    # Next to the game, which it starts to try a map.
    set_target_properties(zegame-editor PROPERTIES
                          RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/game)
endif()
