# dzip - 高性能并行 ZIP 压缩工具
# 安全说明：仅构建 dzip（压缩），不构建 dunzip（解压）。
# dunzip 的解压路径存在符号链接竞态（symlink race）安全漏洞（PMS BUG-382553），
# 已从 master 分支构建目标中移除，本移植保持一致——dzip 为 write-only 工具。
cmake_minimum_required(VERSION 3.9.5)

set(DZIP_NAME dzip-tool)
project(${DZIP_NAME})

set(CMAKE_AUTOMOC OFF)
set(CMAKE_AUTORCC OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

find_package(OpenSSL REQUIRED)

include_directories(${PROJECT_SOURCE_DIR}/include)
include_directories(${ZLIB_INCLUDE_DIRS})

set(DZIP_SOURCES
    src/archiver.cpp
    src/file_task.cpp
    src/zip_writer.cpp
    src/zip_reader.cpp
    src/fast_deflate.cpp
    src/utils.cpp
    src/worker_pool.cpp
    src/crypto/aes_encryptor.cpp
    src/crypto/winzip_aes_extra.cpp
)

add_library(dzip_core_lib STATIC ${DZIP_SOURCES})
target_include_directories(dzip_core_lib PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(dzip_core_lib
    ${ZLIB_LIBRARIES}
    Threads::Threads
    OpenSSL::Crypto
)

target_compile_features(dzip_core_lib PUBLIC cxx_std_17)

# GCC 8（UOS 20 / release-eagle 工具链）的 std::filesystem 需要显式链接 libstdc++fs
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    target_link_libraries(dzip_core_lib stdc++fs)
endif()

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    target_compile_options(dzip_core_lib PRIVATE -O3 -funroll-loops -march=armv8-a+crc)
else()
    target_compile_options(dzip_core_lib PRIVATE -O3 -mtune=generic -funroll-loops)
endif()

add_executable(dzip-bin cmd/dzip_main.cpp)
target_link_libraries(dzip-bin dzip_core_lib)
set_target_properties(dzip-bin PROPERTIES OUTPUT_NAME "dzip")

install(TARGETS dzip-bin
    RUNTIME DESTINATION lib/deepin-compressor
)

