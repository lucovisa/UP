include(GNUInstallDirs)

# Настройка RPATH для запуска бинарника UP рядом с папкой lib
set_target_properties(UP PROPERTIES
    OUTPUT_NAME "UP"
    INSTALL_RPATH "$ORIGIN/../lib"
    BUILD_WITH_INSTALL_RPATH TRUE
)

# Установка исполняемого файла и desktop ярлыка
install(TARGETS UP
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

set(UP_DESKTOP_FILE "${CMAKE_CURRENT_BINARY_DIR}/io.github.upproxy.desktop")
file(WRITE "${UP_DESKTOP_FILE}"
"[Desktop Entry]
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