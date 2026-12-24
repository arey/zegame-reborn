include(Catch)

add_executable(zegame_tests
    test_assets.cpp
    test_audio.cpp
    test_compat.cpp
    test_engine.cpp
    test_files.cpp
    test_render.cpp
)
target_link_libraries(zegame_tests PRIVATE zegame_engine Catch2::Catch2WithMain)
# The renderer tests look inside the software surfaces.
target_include_directories(zegame_tests PRIVATE ${PROJECT_SOURCE_DIR}/platform/sdl3)
# The tests on the real data are skipped when assets/ is empty: see scripts/fetch-assets.sh.
target_compile_definitions(zegame_tests PRIVATE ZG_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
                                                ZG_RENDER_DIR="${CMAKE_CURRENT_BINARY_DIR}/render")
zg_strict_warnings(test_assets.cpp test_audio.cpp test_compat.cpp test_engine.cpp test_files.cpp
                   test_render.cpp)
catch_discover_tests(zegame_tests)

add_test(NAME zegame_starts COMMAND zegame)

foreach(archive PakAnims PakGui PakSound PakTiles PakWorld)
    set(archive_path ${PROJECT_SOURCE_DIR}/assets/${archive}.zgp)
    if(EXISTS ${archive_path})
        add_test(NAME zgpak_list_${archive} COMMAND zgpak list ${archive_path})
        add_test(NAME zgpak_extract_${archive}
                 COMMAND zgpak extract ${archive_path} ${CMAKE_CURRENT_BINARY_DIR}/extracted)
    endif()
endforeach()
