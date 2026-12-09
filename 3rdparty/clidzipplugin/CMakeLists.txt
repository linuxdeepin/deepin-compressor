cmake_minimum_required(VERSION 3.9.5)

set(LIB_NAME clidzipplugin)
project(${LIB_NAME})

find_package(PkgConfig REQUIRED)
find_package(Qt5 REQUIRED COMPONENTS Widgets)
find_package(KF5Codecs REQUIRED)

include(FindPkgConfig)

include_directories(${PROJECT_SOURCE_DIR})
include_directories(${HFILES_OUTPUT_PATH})

link_directories(${LIBRARY_OUTPUT_PATH})

file(GLOB_RECURSE c_files RELATIVE ${PROJECT_SOURCE_DIR} *.cpp)
file(GLOB_RECURSE h_files RELATIVE ${PROJECT_SOURCE_DIR} *.h)
file(GLOB_RECURSE json_files RELATIVE ${PROJECT_SOURCE_DIR} *.json)

add_library(${LIB_NAME} SHARED ${c_files} ${json_files} ${h_files})

# Qt5.11 自带 C++14 支持；插件内使用了 std::make_unique
set_target_properties(${LIB_NAME} PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
)

target_link_libraries(${LIB_NAME}
    Qt5::Widgets
    KF5::Codecs
    compressor-interface
)
