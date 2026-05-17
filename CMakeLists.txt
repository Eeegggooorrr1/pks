cmake_minimum_required(VERSION 3.10)

project(SecureChat VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Catch2 3 REQUIRED)

add_library(chat_common
    src/common/Encoding.cpp
    src/common/Logger.cpp
    src/common/Protocol.cpp
    src/crypto/CryptoService.cpp
    src/crypto/SymmetricEncryptionStrategy.cpp
    src/crypto/AsymmetricEncryptionStrategy.cpp
    src/network/TcpClient.cpp
    src/network/TcpServer.cpp
    src/storage/SqliteUserRepository.cpp
    src/storage/SqliteContactRepository.cpp
    src/storage/SqliteMessageRepository.cpp
    src/storage/FileMessageRepository.cpp
    src/server/ConnectionManager.cpp
    src/server/ServerApp.cpp
    src/client/ClientApp.cpp
)

target_include_directories(chat_common
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(chat_common
    PUBLIC
        Threads::Threads
)

target_link_libraries(chat_common PUBLIC OpenSSL::SSL OpenSSL::Crypto SQLite::SQLite3)

if(WIN32)
    target_link_libraries(chat_common PUBLIC ws2_32)
endif()

add_executable(client_app
    src/client_main.cpp
)

target_link_libraries(client_app PRIVATE chat_common)

add_executable(server_app
    src/server_main.cpp
)

target_link_libraries(server_app PRIVATE chat_common)

enable_testing()

add_executable(chat_tests
    tests/unit/common_tests.cpp
    tests/unit/crypto_tests.cpp
    tests/unit/storage_tests.cpp
    tests/unit/network_tests.cpp
    tests/unit/server_tests.cpp
    tests/unit/client_app_tests.cpp
)

target_include_directories(chat_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(chat_tests PRIVATE chat_common Catch2::Catch2WithMain)
set_target_properties(chat_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME chat_tests COMMAND chat_tests)

set(SCENARIO_TARGETS
    scenario_registration_login
    scenario_contact_management
    scenario_symmetric_message
    scenario_asymmetric_key_exchange
    scenario_history_export
)

add_executable(scenario_registration_login tests/scenarios/scenario_registration_login.cpp)
add_executable(scenario_contact_management tests/scenarios/scenario_contact_management.cpp)
add_executable(scenario_symmetric_message tests/scenarios/scenario_symmetric_message.cpp)
add_executable(scenario_asymmetric_key_exchange tests/scenarios/scenario_asymmetric_key_exchange.cpp)
add_executable(scenario_history_export tests/scenarios/scenario_history_export.cpp)

foreach(target ${SCENARIO_TARGETS})
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR})
    target_link_libraries(${target} PRIVATE chat_common)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/scenarios
    )
    add_test(NAME ${target} COMMAND ${target})
endforeach()
