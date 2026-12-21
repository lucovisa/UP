include(GNUInstallDirs)

install(TARGETS up_client
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/up.desktop.in"
    "${CMAKE_CURRENT_BINARY_DIR}/io.github.upproxy.desktop"
    @ONLY
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/io.github.upproxy.desktop"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

set(UP_ICON_FILE "")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.svg")
    set(UP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.svg")
    set(UP_ICON_NAME "up.svg")
    set(UP_ICON_HICOLOR_DIR "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.png")
    set(UP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.png")
    set(UP_ICON_NAME "up.png")
    set(UP_ICON_HICOLOR_DIR "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps")
endif()

if(UP_ICON_FILE)
    install(FILES "${UP_ICON_FILE}"
        DESTINATION "${UP_ICON_HICOLOR_DIR}"
        RENAME "${UP_ICON_NAME}"
    )
    install(FILES "${UP_ICON_FILE}"
        DESTINATION "."
        RENAME "${UP_ICON_NAME}"
    )
endif()

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/io.github.upproxy.desktop"
    DESTINATION "."
)

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/AppRun"
"#!/usr/bin/env sh
HERE=\"$(dirname \"$(readlink -f \"$0\")\")\"
export PATH=\"$HERE/usr/bin:$PATH\"
export LD_LIBRARY_PATH=\"$HERE/usr/lib:$LD_LIBRARY_PATH\"
export QT_PLUGIN_PATH=\"$HERE/usr/plugins\"
export QML2_IMPORT_PATH=\"$HERE/usr/qml\"
exec \"$HERE/usr/bin/up_client\" \"$@\"
")

# права на запуск AppRun
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/AppRun"
    DESTINATION "."
    PERMISSIONS
        OWNER_READ OWNER_WRITE OWNER_EXECUTE
        GROUP_READ GROUP_EXECUTE
        WORLD_READ WORLD_EXECUTE
)
