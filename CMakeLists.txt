cmake_minimum_required(VERSION 3.10)

project(SecureChat VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(OpenSSL QUIET)
find_package(SQLite3 QUIET)

add_library(chat_common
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
)

target_include_directories(chat_common
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(chat_common
    PUBLIC
        Threads::Threads
)

if(OpenSSL_FOUND)
    target_link_libraries(chat_common PUBLIC OpenSSL::SSL OpenSSL::Crypto)
    target_compile_definitions(chat_common PUBLIC CHAT_HAVE_OPENSSL=1)
endif()

if(SQLite3_FOUND)
    target_link_libraries(chat_common PUBLIC SQLite::SQLite3)
    target_compile_definitions(chat_common PUBLIC CHAT_HAVE_SQLITE3=1)
endif()

add_executable(client_app
    src/client_main.cpp
    src/client/ClientApp.cpp
)

target_link_libraries(client_app PRIVATE chat_common)

add_executable(server_app
    src/server_main.cpp
    src/server/ServerApp.cpp
)

target_link_libraries(server_app PRIVATE chat_common)
