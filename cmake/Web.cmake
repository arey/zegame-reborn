# Browser build (Emscripten): a page, the game and its data, without threads so that any static
# host can serve them.
option(ZG_WEB_SINGLE_FILE "Put the game and its data in one HTML file that opens without a server" OFF)

if(NOT EXISTS ${PROJECT_SOURCE_DIR}/assets/Levels)
    message(FATAL_ERROR "The web build contains the game data: run scripts/fetch-assets.sh first.")
endif()

set(ZG_WEB_PAGE ${PROJECT_SOURCE_DIR}/web/index.html)
set_target_properties(zegame PROPERTIES OUTPUT_NAME index SUFFIX .html LINK_DEPENDS ${ZG_WEB_PAGE})
target_link_options(zegame PRIVATE
    -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=1MB
    -sEXPORTED_RUNTIME_METHODS=callMain,ccall
    -lidbfs.js
    "SHELL:--shell-file ${ZG_WEB_PAGE}")
# The style, script, manifest, icon, pictures and fonts of the page go next to it.
add_custom_target(web_page ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/style.css $<TARGET_FILE_DIR:zegame>/style.css
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/touch.js $<TARGET_FILE_DIR:zegame>/touch.js
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/manifest.webmanifest $<TARGET_FILE_DIR:zegame>/manifest.webmanifest
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/web/favicon.ico $<TARGET_FILE_DIR:zegame>/favicon.ico
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/web/images $<TARGET_FILE_DIR:zegame>/images
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/web/fonts $<TARGET_FILE_DIR:zegame>/fonts
    VERBATIM)
if(ZG_WEB_SINGLE_FILE)
    target_link_options(zegame PRIVATE -sSINGLE_FILE=1
        "SHELL:--embed-file ${PROJECT_SOURCE_DIR}/assets@/assets")
else()
    target_link_options(zegame PRIVATE "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/assets@/assets")
endif()
