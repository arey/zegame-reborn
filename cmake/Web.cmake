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
    -sEXPORTED_RUNTIME_METHODS=callMain
    -lidbfs.js
    "SHELL:--shell-file ${ZG_WEB_PAGE}")
if(ZG_WEB_SINGLE_FILE)
    target_link_options(zegame PRIVATE -sSINGLE_FILE=1
        "SHELL:--embed-file ${PROJECT_SOURCE_DIR}/assets@/assets")
else()
    target_link_options(zegame PRIVATE "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/assets@/assets")
endif()
