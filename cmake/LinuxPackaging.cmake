include(GNUInstallDirs)

if(NOT TARGET UP)
    message(FATAL_ERROR "Цель UP должна быть объявлена до подключения LinuxPackaging.cmake")
endif()

set_target_properties(UP PROPERTIES
    OUTPUT_NAME "UP"
    INSTALL_RPATH "$ORIGIN/../lib"
    BUILD_WITH_INSTALL_RPATH TRUE
)

install(TARGETS UP
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

set(UP_DESKTOP_FILE "${CMAKE_CURRENT_BINARY_DIR}/io.github.upproxy.desktop")
file(WRITE "${UP_DESKTOP_FILE}" "[Desktop Entry]
Type=Application
Name=UP
Exec=UP
Icon=up
Categories=Network;
Terminal=false
")

install(FILES "${UP_DESKTOP_FILE}"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.svg"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME up.svg
)
