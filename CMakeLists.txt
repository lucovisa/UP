cmake_minimum_required(VERSION 3.25)

project(
    UP
    DESCRIPTION "Кроссплатформенный прокси клиент UP на базе Qt 6"
    LANGUAGES C CXX
)

include(cmake/Version.cmake)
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

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fstack-protector-strong)
    add_link_options("LINKER:-z,relro" "LINKER:-z,now" "LINKER:-z,noexecstack")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    Network
    Concurrent
)

set(UP_CORE_SOURCES
    src/app/ModeTypes.hpp
    src/core/Sha256Verifier.hpp
    src/core/Sha256Verifier.cpp
    src/subscriptions/SchemaV3Document.hpp
    src/subscriptions/SchemaV3Document.cpp
    src/subscriptions/ProfilePolicy.hpp
    src/subscriptions/SubscriptionParser.hpp
    src/subscriptions/SubscriptionParser.cpp
    src/subscriptions/Amnezia.cpp
    src/subscriptions/Amnezia.hpp
)

add_library(up_qr STATIC
    third_party/quirc/decode.c
    third_party/quirc/identify.c
    third_party/quirc/quirc.c
    third_party/quirc/version_db.c
)
target_include_directories(up_qr PUBLIC third_party/quirc)
set_target_properties(up_qr PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(up_core STATIC ${UP_CORE_SOURCES})
target_include_directories(up_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(up_core PUBLIC
    z
    Qt6::Core
    Qt6::Network
    Qt6::Concurrent
)

if(UP_ENABLE_STRICT_PRIVACY)
    target_compile_definitions(up_core PUBLIC UP_ZERO_TELEMETRY=1)
endif()

if(UNIX AND NOT ANDROID AND NOT APPLE)
    target_compile_definitions(up_core PUBLIC UP_PLATFORM_LINUX=1)
endif()

if(ANDROID)
    target_compile_definitions(up_core PUBLIC UP_PLATFORM_ANDROID=1)
endif()

set(UP_UI_SOURCES
    src/app/ApplicationController.hpp
    src/app/ApplicationController.cpp
    src/app/ProfileIO.cpp
    src/ui/ServerListModel.hpp
    src/ui/ServerListModel.cpp
)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

if(ANDROID)
    qt_add_executable(UP src/main.cpp ${UP_UI_SOURCES})
    add_library(xray SHARED IMPORTED)
    set_target_properties(xray PROPERTIES IMPORTED_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/libxray.so")
    set_property(TARGET UP APPEND PROPERTY QT_ANDROID_EXTRA_LIBS "${CMAKE_CURRENT_BINARY_DIR}/libxray.so")
    target_link_libraries(UP PRIVATE log android xray)
else()
    find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)
    list(APPEND UP_UI_SOURCES src/app/ModLoader.cpp src/app/ModLoader.hpp src/app/FeedVault.cpp src/app/FeedVault.hpp)
    qt_add_executable(UP src/main.cpp ${UP_UI_SOURCES})
endif()

# Не задаём кастомный OUTPUT_DIRECTORY, чтобы Qt 6.8 корректно собрал backing-ресурсы и qmldir модуля UP
qt_add_qml_module(UP
    URI UP
    VERSION 1.0
    QML_FILES
        src/ui/qml/Main.qml
        src/ui/qml/MainAndroid.qml
        src/ui/qml/Shell.qml
        src/ui/qml/ConnectionPane.qml
        src/ui/qml/ServerPane.qml
        src/ui/qml/ModeMenu.qml
        src/ui/qml/PreferencesPane.qml
        src/ui/qml/Word.qml
        src/ui/qml/UpButton.qml
        src/ui/qml/UpSwitch.qml
        src/ui/qml/NavIcon.qml
        src/ui/qml/SideBar.qml
        src/ui/qml/SubscriptionForm.qml
        src/ui/qml/VaultFields.qml
        src/ui/qml/ActivityPage.qml
        src/ui/qml/ServerMark.qml
        src/ui/qml/OptionRow.qml
    RESOURCE_PREFIX "/"
    NO_RESOURCE_TARGET_PATH
)

include(Brand)
if(ANDROID)
    find_program(RSVG_CONVERT_EXECUTABLE NAMES rsvg-convert REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    set(ANDROID_PACKAGE "${CMAKE_CURRENT_BINARY_DIR}/android-package")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/android/" DESTINATION "${ANDROID_PACKAGE}")
    set(densities mdpi hdpi xhdpi xxhdpi xxxhdpi)
    set(sizes 48 72 96 144 192)
    foreach(density size IN ZIP_LISTS densities sizes)
        set(folder "${ANDROID_PACKAGE}/res/mipmap-${density}")
        file(MAKE_DIRECTORY "${folder}")
        set(UP_ICON_FILE "${folder}/ic_launcher.png")
        execute_process(COMMAND "${RSVG_CONVERT_EXECUTABLE}" -w "${size}" -h "${size}"
                        "${UP_SOURCE_LOGO}" -o "${UP_ICON_FILE}"
                        COMMAND_ERROR_IS_FATAL ANY)
    endforeach()
else()
    find_program(RSVG_CONVERT_EXECUTABLE NAMES rsvg-convert REQUIRED)
    set(UP_ICON_FILE "${CMAKE_CURRENT_BINARY_DIR}/generated/up.png")
    add_custom_command(
        OUTPUT "${UP_ICON_FILE}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND "${RSVG_CONVERT_EXECUTABLE}" -w 256 -h 256
                "${UP_SOURCE_LOGO}" -o "${UP_ICON_FILE}"
        DEPENDS "${UP_SOURCE_LOGO}"
        VERBATIM
    )
endif()
set_source_files_properties("${UP_ICON_FILE}" PROPERTIES QT_RESOURCE_ALIAS "up.png")
qt_add_resources(UP up_assets
    PREFIX "/"
    FILES "${UP_ICON_FILE}"
)

set_source_files_properties("${CMAKE_BINARY_DIR}/version.txt" PROPERTIES QT_RESOURCE_ALIAS "version.txt")
qt_add_resources(UP release_version PREFIX "/" FILES "${CMAKE_BINARY_DIR}/version.txt")
qt_add_resources(UP notices PREFIX "/" FILES LICENSES/Xray-core-MPL-2.0.txt third_party/quirc/LICENSE)

set(EMOJI_FONT "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf")
set(EMOJI_LICENSE "/usr/share/doc/fonts-noto-color-emoji/copyright")
if(NOT ANDROID AND EXISTS "${EMOJI_FONT}" AND EXISTS "${EMOJI_LICENSE}")
    set_source_files_properties("${EMOJI_FONT}" PROPERTIES QT_RESOURCE_ALIAS "NotoColorEmoji.ttf")
    set_source_files_properties("${EMOJI_LICENSE}" PROPERTIES QT_RESOURCE_ALIAS "emoji-license.txt")
    qt_add_resources(UP emoji PREFIX "/" FILES "${EMOJI_FONT}" "${EMOJI_LICENSE}")
endif()

qt_add_resources(UP languages PREFIX "/" FILES
    languages/en.json languages/ru.json languages/de.json languages/fr.json languages/es.json
)

target_link_libraries(UP PRIVATE
    up_core
    up_qr
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
)

if(ANDROID)
    include(AndroidDeploy)
else()
    target_link_libraries(UP PRIVATE OpenSSL::Crypto)
    include(LinuxPackaging)
endif()

if(UP_BUILD_TESTS AND NOT ANDROID)
    find_package(Qt6 6.8 QUIET COMPONENTS Test)
    enable_testing()
    add_subdirectory(tests)
endif()
