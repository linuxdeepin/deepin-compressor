# dzip - 高性能并行 ZIP 压缩工具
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
    src/extractor.cpp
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

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm")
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

