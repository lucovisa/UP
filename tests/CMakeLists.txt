# тест хеширования sha256
add_executable(test_sha256 test_sha256.cpp)
target_link_libraries(test_sha256 PRIVATE up_core Qt6::Test)
add_test(NAME test_sha256 COMMAND test_sha256)

# тест схемы конфигурации версии 3
add_executable(test_schema_v3 test_schema_v3.cpp)
target_link_libraries(test_schema_v3 PRIVATE up_core Qt6::Test)
add_test(NAME test_schema_v3 COMMAND test_schema_v3)

add_executable(test_subscriptions test_subscriptions.cpp)
target_link_libraries(test_subscriptions PRIVATE up_core Qt6::Test)
add_test(NAME test_subscriptions COMMAND test_subscriptions)
