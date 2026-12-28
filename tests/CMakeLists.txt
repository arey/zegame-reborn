include(Catch)

add_executable(zegame_tests
    test_assets.cpp
    test_audio.cpp
    test_checklist.cpp
    test_collisions.cpp
    test_combat.cpp
    test_compat.cpp
    test_controls.cpp
    test_editor.cpp
    test_engine.cpp
    test_files.cpp
    test_gameplay.cpp
    test_golden.cpp
    test_levels.cpp
    test_render.cpp
    test_video.cpp
)
target_link_libraries(zegame_tests PRIVATE zegame_editor zegame_engine imgui Catch2::Catch2WithMain)
# The renderer tests look inside the software surfaces.
target_include_directories(zegame_tests PRIVATE ${PROJECT_SOURCE_DIR}/platform/sdl3)
# The tests on the real data are skipped when assets/ is empty: see scripts/fetch-assets.sh.
target_compile_definitions(zegame_tests PRIVATE ZG_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
                                                ZG_RENDER_DIR="${CMAKE_CURRENT_BINARY_DIR}/render")
zg_strict_warnings(test_assets.cpp test_audio.cpp test_checklist.cpp test_collisions.cpp test_combat.cpp test_compat.cpp test_controls.cpp
                   test_editor.cpp test_engine.cpp
                   test_files.cpp test_gameplay.cpp test_golden.cpp test_levels.cpp
                   test_render.cpp test_video.cpp)
catch_discover_tests(zegame_tests)

# The real program, without a display: it loads a level, plays a few frames and quits.
if(EXISTS ${PROJECT_SOURCE_DIR}/assets/ZeGame.ini)
    add_test(NAME zegame_starts
             COMMAND zegame --data ${PROJECT_SOURCE_DIR}/assets --windowed --frames 10
                     --screenshot ${CMAKE_CURRENT_BINARY_DIR}/render/zegame.bmp)
    add_test(NAME zegame_starts_4_3
             COMMAND zegame --data ${PROJECT_SOURCE_DIR}/assets --fullscreen --4-3 --demo --frames 10)
    add_test(NAME zegame_editor_starts
             COMMAND zegame --editor --data ${PROJECT_SOURCE_DIR}/assets
                     ${PROJECT_SOURCE_DIR}/assets/Levels/new.niv --frames 3
                     --screenshot ${CMAKE_CURRENT_BINARY_DIR}/render/editor.png)
    add_test(NAME zegame_starts_on_a_square
             COMMAND zegame --data ${PROJECT_SOURCE_DIR}/assets --windowed --start 20,30 --frames 10)
    set_tests_properties(zegame_starts zegame_starts_4_3 zegame_editor_starts
                         zegame_starts_on_a_square PROPERTIES
                         ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy" TIMEOUT 60)
endif()

foreach(archive PakAnims PakGui PakSound PakTiles PakWorld)
    set(archive_path ${PROJECT_SOURCE_DIR}/assets/${archive}.zgp)
    if(EXISTS ${archive_path})
        add_test(NAME zgpak_list_${archive} COMMAND zgpak list ${archive_path})
        add_test(NAME zgpak_extract_${archive}
                 COMMAND zgpak extract ${archive_path} ${CMAKE_CURRENT_BINARY_DIR}/extracted)
    endif()
endforeach()
