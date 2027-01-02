if(TARGET Qt6::Test)
    # тест хеширования sha256
    add_executable(test_sha256 test_sha256.cpp)
    target_link_libraries(test_sha256 PRIVATE up_core Qt6::Test)
    add_test(NAME test_sha256 COMMAND test_sha256)

    # тест схемы конфигурации версии 3
    add_executable(test_schema_v3 test_schema_v3.cpp)
    target_link_libraries(test_schema_v3 PRIVATE up_core Qt6::Test)
    add_test(NAME test_schema_v3 COMMAND test_schema_v3)
endif()

add_executable(test_subscriptions test_subscriptions.cpp)
set_target_properties(test_subscriptions PROPERTIES AUTOMOC OFF)
target_link_libraries(test_subscriptions PRIVATE up_core)
add_test(NAME test_subscriptions COMMAND test_subscriptions)


add_executable(test_import test_import.cpp
    ../src/app/ApplicationController.cpp
    ../src/app/ApplicationController.hpp
    ../src/app/ProfileIO.cpp
    ../src/ui/ServerListModel.cpp
    ../src/ui/ServerListModel.hpp
)
target_link_libraries(test_import PRIVATE up_core up_qr Qt6::Gui)
add_test(NAME test_import COMMAND test_import)

if(NOT ANDROID)
    add_executable(test_mods test_mods.cpp ../src/app/ModLoader.cpp ../src/app/ModLoader.hpp)
    target_link_libraries(test_mods PRIVATE Qt6::Core)
    add_test(NAME test_mods COMMAND test_mods "${PROJECT_SOURCE_DIR}/examples/ocean/mod.json")
    set_tests_properties(test_mods PROPERTIES TIMEOUT 35)
endif()

if(NOT ANDROID)
    add_executable(test_vault test_vault.cpp ../src/app/FeedVault.hpp ../src/app/FeedVault.cpp)
    target_link_libraries(test_vault PRIVATE Qt6::Core OpenSSL::Crypto)
    add_test(NAME test_vault COMMAND test_vault)
endif()
