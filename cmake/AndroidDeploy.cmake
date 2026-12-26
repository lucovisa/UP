if(NOT TARGET UP)
    message(FATAL_ERROR "Цель UP должна быть объявлена до подключения AndroidDeploy.cmake")
endif()

# Keep Android versionCode monotonic across normal semantic-version releases.
math(EXPR UP_ANDROID_VERSION_CODE
    "${PROJECT_VERSION_MAJOR} * 1000000 + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH}"
)

set_target_properties(UP PROPERTIES
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_PACKAGE_NAME "io.github.upproxy"
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE "${UP_ANDROID_VERSION_CODE}"
    QT_ANDROID_MIN_SDK_VERSION 26
    QT_ANDROID_TARGET_SDK_VERSION 35
)
