cmake_minimum_required(VERSION 3.25)

project(
    UP
    VERSION 0.1.0
    DESCRIPTION "Кроссплатформенный прокси клиент UP на базе Qt 6"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")

option(UP_BUILD_TESTS "Сборка модульных тестов" ON)
option(UP_ENABLE_STRICT_PRIVACY "Отключение любой телеметрии" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickDialogs2
    Network
    Concurrent
)

set(UP_CORE_SOURCES
    src/app/ModeTypes.hpp
    src/core/ConfigValidator.hpp
    src/core/ConfigValidator.cpp
    src/core/Sha256Verifier.hpp
    src/core/Sha256Verifier.cpp
    src/core/CoreManager.hpp
    src/core/CoreManager.cpp
    src/subscriptions/SchemaV3Document.hpp
    src/subscriptions/SchemaV3Document.cpp
    src/subscriptions/SubscriptionParser.hpp
    src/subscriptions/SubscriptionParser.cpp
    src/subscriptions/GeoUpdater.hpp
    src/subscriptions/GeoUpdater.cpp
    src/network/PingService.hpp
    src/network/PingService.cpp
    src/network/KillSwitchController.hpp
    src/network/KillSwitchController.cpp
    src/security/SecretStore.hpp
)

if(ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS CorePrivate)
    list(APPEND UP_CORE_SOURCES src/security/SecretStoreAndroid.cpp)
elseif(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBSECRET REQUIRED libsecret-1)
    list(APPEND UP_CORE_SOURCES src/security/SecretStoreLinux.cpp)
    set_source_files_properties(src/security/SecretStoreLinux.cpp
        PROPERTIES COMPILE_DEFINITIONS QT_NO_KEYWORDS
    )
else()
    message(FATAL_ERROR "Поддерживаются только платформы Linux и Android")
endif()

add_library(up_core STATIC ${UP_CORE_SOURCES})
target_include_directories(up_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(up_core PUBLIC
    Qt6::Core
    Qt6::Network
    Qt6::Concurrent
)

if(UP_ENABLE_STRICT_PRIVACY)
    target_compile_definitions(up_core PUBLIC UP_ZERO_TELEMETRY=1)
endif()

if(UNIX AND NOT ANDROID AND NOT APPLE)
    target_include_directories(up_core PRIVATE ${LIBSECRET_INCLUDE_DIRS})
    target_link_libraries(up_core PRIVATE ${LIBSECRET_LIBRARIES})
    target_compile_definitions(up_core PUBLIC UP_PLATFORM_LINUX=1)
endif()

if(ANDROID)
    target_compile_definitions(up_core PUBLIC UP_PLATFORM_ANDROID=1)
endif()

set(UP_UI_SOURCES
    src/app/ApplicationController.hpp
    src/app/ApplicationController.cpp
    src/ui/ServerListModel.hpp
    src/ui/ServerListModel.cpp
)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

if(ANDROID)
    qt_add_library(UP SHARED src/main.cpp ${UP_UI_SOURCES})
    target_link_libraries(UP PRIVATE log android)
else()
    qt_add_executable(UP src/main.cpp ${UP_UI_SOURCES})
endif()

# Не задаём кастомный OUTPUT_DIRECTORY, чтобы Qt 6.8 корректно собрал backing-ресурсы и qmldir модуля UP
qt_add_qml_module(UP
    URI UP
    VERSION 1.0
    QML_FILES
        src/ui/qml/Main.qml
        src/ui/qml/MainAndroid.qml
        src/ui/qml/NavRail.qml
        src/ui/qml/ModeSelector.qml
        src/ui/qml/ServerCard.qml
        src/ui/qml/ServersPage.qml
        src/ui/qml/RoutingPage.qml
        src/ui/qml/LogsPage.qml
        src/ui/qml/SettingsPage.qml
        src/ui/qml/Translations.js
    NO_RESOURCE_TARGET_PATH
)

if(ANDROID)
    set(UP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/android/res/mipmap-xxxhdpi/ic_launcher.png")
else()
    find_program(RSVG_CONVERT_EXECUTABLE NAMES rsvg-convert REQUIRED)
    set(UP_ICON_FILE "${CMAKE_CURRENT_BINARY_DIR}/generated/up.png")
    add_custom_command(
        OUTPUT "${UP_ICON_FILE}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND "${RSVG_CONVERT_EXECUTABLE}" -w 256 -h 256
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.svg" -o "${UP_ICON_FILE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/up.svg"
        VERBATIM
    )
endif()
set_source_files_properties("${UP_ICON_FILE}" PROPERTIES QT_RESOURCE_ALIAS "up.png")
qt_add_resources(UP up_assets
    PREFIX "/"
    FILES "${UP_ICON_FILE}"
)

qt_add_resources(UP ui_icons
    PREFIX "/icons"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons"
    FILES
        assets/icons/connect.svg
        assets/icons/plus.svg
        assets/icons/globe.svg
        assets/icons/activity.svg
        assets/icons/settings.svg
        assets/icons/server.svg
        assets/icons/home.svg
        assets/icons/info.svg
        assets/icons/refresh.svg
)

target_link_libraries(UP PRIVATE
    up_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    Qt6::Network
)

if(ANDROID)
    include(AndroidDeploy)
else()
    include(LinuxPackaging)
endif()

if(UP_BUILD_TESTS AND NOT ANDROID)
    find_package(Qt6 6.8 QUIET COMPONENTS Test)
    if(TARGET Qt6::Test)
        enable_testing()
        add_subdirectory(tests)
    else()
        message(STATUS "Модуль Qt6Test не найден сборка тестов пропущена")
    endif()
endif()
