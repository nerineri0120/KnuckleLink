#==============================================================================
# KnuckleLink  CMake ビルド設定
#
#  Linux（サーバー + テスト）:
#    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#    cmake --build build -j
#    ctest --test-dir build --output-on-failure
#    ./build/KnuckleLinkServer
#
#  Windows では Visual Studio で KnuckleLink.sln を開くのが簡単。
#  （このファイルでも、Windows ならクライアントまでビルドできる）
#==============================================================================
cmake_minimum_required(VERSION 3.16)
project(KnuckleLink LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    add_compile_options(/W3 /utf-8 /MP)
else()
    add_compile_options(-Wall -Wextra)
endif()

#------------------------------------------------------------------------------
# Shared：サーバーとクライアントの共通部分（OS に依存しない）
#------------------------------------------------------------------------------
file(GLOB_RECURSE SHARED_SOURCES CONFIGURE_DEPENDS Shared/*.cpp Shared/*.h)
add_library(KnuckleShared STATIC ${SHARED_SOURCES})
target_include_directories(KnuckleShared PUBLIC Shared)
if(WIN32)
    target_link_libraries(KnuckleShared PUBLIC ws2_32)
endif()

#------------------------------------------------------------------------------
# Server：専用サーバー（Linux / Windows）
#------------------------------------------------------------------------------
add_library(KnuckleRoom STATIC Server/Room.cpp Server/Room.h Server/Server.cpp Server/Server.h Server/Log.cpp Server/Log.h)
target_include_directories(KnuckleRoom PUBLIC Server)
target_link_libraries(KnuckleRoom PUBLIC KnuckleShared)

add_executable(KnuckleLinkServer Server/main.cpp)
target_link_libraries(KnuckleLinkServer PRIVATE KnuckleRoom)
if(WIN32)
    target_link_libraries(KnuckleLinkServer PRIVATE winmm)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(KnuckleLinkServer PRIVATE Threads::Threads)
endif()

#------------------------------------------------------------------------------
# Tests：ゲームのルール・同期・通信のテスト
#------------------------------------------------------------------------------
enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS Tests/*.cpp Tests/*.h)
add_executable(KnuckleLinkTests ${TEST_SOURCES})
target_link_libraries(KnuckleLinkTests PRIVATE KnuckleRoom)
if(NOT WIN32)
    target_link_libraries(KnuckleLinkTests PRIVATE Threads::Threads)
endif()
add_test(NAME AllTests COMMAND KnuckleLinkTests)

#------------------------------------------------------------------------------
# Client：Windows + DirectX11 のゲーム本体（Windows のときだけ）
#------------------------------------------------------------------------------
if(WIN32)
    file(GLOB_RECURSE CLIENT_SOURCES CONFIGURE_DEPENDS Client/*.cpp Client/*.h)
    add_executable(KnuckleLinkClient WIN32 ${CLIENT_SOURCES})
    target_include_directories(KnuckleLinkClient PRIVATE Client)
    target_link_libraries(KnuckleLinkClient PRIVATE KnuckleShared
        d3d11 d3dcompiler windowscodecs ole32 imm32 winmm)
    target_compile_definitions(KnuckleLinkClient PRIVATE UNICODE _UNICODE)
endif()
