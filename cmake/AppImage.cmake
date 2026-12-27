# Run by CPack: turns the installed files into an AppImage.
set(tools ${CPACK_TOPLEVEL_DIRECTORY}/appimage)
set(app_dir ${CPACK_TEMPORARY_DIRECTORY})
set(image ${CPACK_PACKAGE_DIRECTORY}/${CPACK_PACKAGE_FILE_NAME}.AppImage)

file(DOWNLOAD
    https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
    ${tools}/appimagetool
    EXPECTED_HASH SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0)
file(DOWNLOAD
    https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
    ${tools}/runtime
    EXPECTED_HASH SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d)
file(CHMOD ${tools}/appimagetool PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

# What an AppImage needs at its root: the program, the shortcut and its icon.
set(id com.javaetmoi.zegame)
file(CREATE_LINK usr/bin/zegame ${app_dir}/AppRun SYMBOLIC)
file(CREATE_LINK usr/share/applications/${id}.desktop ${app_dir}/${id}.desktop SYMBOLIC)
file(CREATE_LINK usr/share/icons/hicolor/256x256/apps/${id}.png ${app_dir}/${id}.png SYMBOLIC)

# Extracted rather than mounted: containers have no FUSE.
execute_process(
    COMMAND ${CMAKE_COMMAND} -E env ARCH=x86_64 ${tools}/appimagetool --appimage-extract-and-run
            --no-appstream --runtime-file ${tools}/runtime ${app_dir} ${image}
    WORKING_DIRECTORY ${tools}
    COMMAND_ERROR_IS_FATAL ANY)
set(CPACK_EXTERNAL_BUILT_PACKAGES ${image})
