add_subdirectory(ChardetDetector)

add_subdirectory(interface)

add_subdirectory(cli7zplugin)

add_subdirectory(clirarplugin)

add_subdirectory(libarchive)

add_subdirectory(libpigzplugin)

add_subdirectory(libsinglefileplugin)

add_subdirectory(libzipplugin)

add_subdirectory(libminizipplugin)

# clidzipplugin（仅 ARM64 启用，依赖 src/dzip）
# dzip 高性能并行压缩插件，通过调用 dzip CLI 实现多线程并行压缩。
# 按产品口径仅 ARM64 生效，x86 及其他架构保持原有 7z/libzip 链路不变。
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    message(STATUS "ARM64 环境，启用 dzip 高性能压缩插件")
    add_subdirectory(clidzipplugin)
else()
    message(STATUS "非 ARM64 环境，使用默认 ZIP 压缩插件")
endif()

##add_subdirectory(cliunarchiverplugin) #不可用

##add_subdirectory(clizipplugin) #不可用







