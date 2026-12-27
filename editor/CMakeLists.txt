# The map editor. For now its core only, without a window: the tests are what builds it.
add_library(zegame_editor STATIC EXCLUDE_FROM_ALL
    LevelLibrary.cpp
    MapDocument.cpp
    MapFile.cpp
    TileCatalog.cpp
)
target_include_directories(zegame_editor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zegame_editor PUBLIC zegame_engine)
zg_strict_warnings(LevelLibrary.cpp MapDocument.cpp MapFile.cpp TileCatalog.cpp)
