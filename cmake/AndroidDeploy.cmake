# Настройки сборки и упаковки библиотеки UP для Android
set_target_properties(UP PROPERTIES
    OUTPUT_NAME "UP"
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_MIN_SDK_VERSION 24
    QT_ANDROID_TARGET_SDK_VERSION 34
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE 1
)

# Список ABI для кроссплатформенной сборки APK и AAB
if(NOT DEFINED QT_ANDROID_ABIS)
    set(QT_ANDROID_ABIS "arm64-v8a;armeabi-v7a;x86_64")
endif()

set_property(TARGET UP PROPERTY QT_ANDROID_ABIS ${QT_ANDROID_ABIS})

# Запрет облачного бэкапа и сторонних метаданных в сборке Android
target_compile_definitions(UP PRIVATE UP_ANDROID_NO_BACKUP=1)