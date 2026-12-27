# Packages for the players (.dmg, .zip, AppImage): the game, its map editor, its data and the
# licenses. platform/sdl3/Programs.cpp knows the names of the two programs.
# Usage: cmake --workflow --preset package-macos (or package-windows, package-linux).
if(NOT EXISTS ${PROJECT_SOURCE_DIR}/assets/Levels)
    message(FATAL_ERROR "The packages contain the game data: run scripts/fetch-assets.sh first.")
endif()

set(ZG_APP_ID com.javaetmoi.zegame)
set(CPACK_PACKAGE_NAME ZeGame)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DIRECTORY ${CMAKE_BINARY_DIR}/packages)
set(CPACK_STRIP_FILES ON)

# The web page finds the download of each system by "mac", "win" or "linux" in its name.
if(APPLE)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_PACKAGE_FILE_NAME ZeGame-${PROJECT_VERSION}-macos)
    set(program_dir .)
    set(editor_dir ZeGame.app/Contents/MacOS)
    set(data_dir ZeGame.app/Contents/Resources)
    set(doc_dir ZeGame.app/Contents/Resources)

    set(icon ${PROJECT_SOURCE_DIR}/game/icons/App.icns)
    target_sources(zegame PRIVATE ${icon})
    set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(zegame PROPERTIES
        OUTPUT_NAME ZeGame
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/game/package/Info.plist.in)
    set_target_properties(zegame-editor PROPERTIES OUTPUT_NAME ZeGame-Editeur)
elseif(WIN32)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_FILE_NAME ZeGame-${PROJECT_VERSION}-windows-x64)
    set(program_dir .)
    set(editor_dir .)
    set(data_dir .)
    set(doc_dir .)
    # No console window behind the game.
    set_target_properties(zegame PROPERTIES OUTPUT_NAME ZeGame WIN32_EXECUTABLE ON)
    set_target_properties(zegame-editor PROPERTIES OUTPUT_NAME ZeGame-Editeur WIN32_EXECUTABLE ON)
else()
    # CPack only knows AppImage since CMake 4.2: AppImage.cmake calls appimagetool instead.
    set(CPACK_GENERATOR External)
    set(CPACK_EXTERNAL_ENABLE_STAGING ON)
    set(CPACK_EXTERNAL_PACKAGE_SCRIPT ${PROJECT_SOURCE_DIR}/cmake/AppImage.cmake)
    set(CPACK_PACKAGE_FILE_NAME ZeGame-${PROJECT_VERSION}-linux-x86_64)
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(program_dir bin)
    set(editor_dir bin)
    set(data_dir bin)
    set(doc_dir share/doc/zegame)
    # The only library of the game that a Linux system may lack, or have in an older version.
    target_link_options(zegame PRIVATE -static-libstdc++ -static-libgcc)
    target_link_options(zegame-editor PRIVATE -static-libstdc++ -static-libgcc)

    install(FILES game/package/${ZG_APP_ID}.desktop DESTINATION share/applications)
    install(FILES game/icons/App.png DESTINATION share/icons/hicolor/256x256/apps
            RENAME ${ZG_APP_ID}.png)
endif()

install(TARGETS zegame BUNDLE DESTINATION ${program_dir} RUNTIME DESTINATION ${program_dir})
install(TARGETS zegame-editor RUNTIME DESTINATION ${editor_dir})
install(DIRECTORY assets DESTINATION ${data_dir} PATTERN ".*" EXCLUDE)
install(FILES LICENSE NOTICE.md DESTINATION ${doc_dir})
install(FILES ${SDL3_SOURCE_DIR}/LICENSE.txt DESTINATION ${doc_dir}/licenses RENAME SDL3.txt)
install(FILES ${imgui_SOURCE_DIR}/LICENSE.txt DESTINATION ${doc_dir}/licenses RENAME imgui.txt)
install(FILES ${miniaudio_SOURCE_DIR}/LICENSE DESTINATION ${doc_dir}/licenses RENAME miniaudio.txt)

if(APPLE)
    # Ad hoc signature, over the whole bundle: a program without any does not start on Apple Silicon.
    install(CODE [[
        set(app "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/ZeGame.app")
        foreach(signed "${app}/Contents/MacOS/ZeGame-Editeur" "${app}") # the bundle last
            execute_process(COMMAND codesign --force --sign - "${signed}"
                            COMMAND_ERROR_IS_FATAL ANY)
        endforeach()]])
endif()

include(CPack)
