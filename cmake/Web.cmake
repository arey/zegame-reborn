# Browser build (Emscripten): two pages, the game and the map editor, with their data. Without
# threads, so that any static host can serve them.
option(ZG_WEB_SINGLE_FILE "Put the game and its data in one HTML file that opens without a server" OFF)

set(ZG_ASSETS ${PROJECT_SOURCE_DIR}/assets)
if(NOT EXISTS ${ZG_ASSETS}/Levels)
    message(FATAL_ERROR "The web build contains the game data: run scripts/fetch-assets.sh first.")
endif()

# zg_web_page(<target> <page of web/, without .html> <data files, relative to assets/>...)
function(zg_web_page target page)
    set(shell ${PROJECT_SOURCE_DIR}/web/${page}.html)
    set(maps ${PROJECT_SOURCE_DIR}/web/maps.js)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME ${page} SUFFIX .html
                          LINK_DEPENDS "${shell};${maps}")
    target_link_options(${target} PRIVATE
        -sALLOW_MEMORY_GROWTH=1
        -sSTACK_SIZE=1MB
        -sEXPORTED_RUNTIME_METHODS=callMain,ccall
        -lidbfs.js
        "SHELL:--pre-js ${maps}"
        "SHELL:--shell-file ${shell}")
    if(ZG_WEB_SINGLE_FILE)
        target_link_options(${target} PRIVATE -sSINGLE_FILE=1)
        set(option --embed-file)
    else()
        set(option --preload-file)
    endif()
    foreach(file IN LISTS ARGN)
        target_link_options(${target} PRIVATE "SHELL:${option} ${ZG_ASSETS}/${file}@/assets/${file}")
    endforeach()
endfunction()

zg_web_page(zegame index .)
# Neither music nor sounds: a third of the download.
zg_web_page(zegame-editor editeur Levels PakAnims.zgp PakTiles.zgp PakWorld.zgp ZeGame.ini)

# The style, script, manifest, icon, pictures and fonts of the pages go next to them.
add_custom_target(web_page ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/style.css $<TARGET_FILE_DIR:zegame>/style.css
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/touch.js $<TARGET_FILE_DIR:zegame>/touch.js
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/zip.js $<TARGET_FILE_DIR:zegame>/zip.js
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/manifest.webmanifest $<TARGET_FILE_DIR:zegame>/manifest.webmanifest
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/favicon.ico $<TARGET_FILE_DIR:zegame>/favicon.ico
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/web/images $<TARGET_FILE_DIR:zegame>/images
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/web/fonts $<TARGET_FILE_DIR:zegame>/fonts
    VERBATIM)
