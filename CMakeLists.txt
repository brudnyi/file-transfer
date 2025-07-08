cmake_minimum_required(VERSION 3.10)
project(file_transfer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include_directories(include)

add_executable(file_transfer
    src/main.cpp
    src/protocol.cpp
    src/server.cpp
    src/client.cpp
    src/file_handler.cpp
    src/common.cpp
)

target_link_libraries(file_transfer pthread)

if(APPLE)
    target_compile_definitions(file_transfer PRIVATE OS_MACOS)
elseif(UNIX AND NOT APPLE)
    target_compile_definitions(file_transfer PRIVATE OS_LINUX)
elseif(WIN32)
    target_compile_definitions(file_transfer PRIVATE OS_WINDOWS)
    target_link_libraries(file_transfer wsock32 ws2_32)
endif()
