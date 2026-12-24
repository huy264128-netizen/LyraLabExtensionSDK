cmake_minimum_required(VERSION 3.25)
project(LyraLabExtensionSDK VERSION 1.0.0 LANGUAGES NONE)

add_library(LyraLabCABI INTERFACE)
add_library(LyraLab::CABI ALIAS LyraLabCABI)
set_target_properties(LyraLabCABI PROPERTIES EXPORT_NAME CABI)
target_include_directories(LyraLabCABI INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

add_library(LyraLabExtensionSDK INTERFACE)
add_library(LyraLab::ExtensionSDK ALIAS LyraLabExtensionSDK)
set_target_properties(LyraLabExtensionSDK PROPERTIES EXPORT_NAME ExtensionSDK)
target_link_libraries(LyraLabExtensionSDK INTERFACE LyraLab::CABI)
target_compile_features(LyraLabExtensionSDK INTERFACE cxx_std_17)
include(cmake/LyraLabExtension.cmake)

option(LYRALAB_BUILD_EXTENSION_EXAMPLES "Build the C99 and C++17 extensions" ${PROJECT_IS_TOP_LEVEL})
if(LYRALAB_BUILD_EXTENSION_EXAMPLES)
    enable_language(C)
    enable_language(CXX)
    lyralab_add_extension(text_stats examples/textStats.c MANIFEST examples/textStats.json)
    set_target_properties(text_stats PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    lyralab_add_extension(markdown_quote examples/quote.cpp)
    set_target_properties(markdown_quote PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
endif()

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    if(BUILD_TESTING AND LYRALAB_BUILD_EXTENSION_EXAMPLES)
        add_subdirectory(tests)
    endif()
endif()

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/LyraLabExtensionSDKConfigVersion.cmake"
    COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
set(sdk_cmake_dir lib/cmake/LyraLabExtensionSDK)
set(sdk_component COMPONENT extension-sdk)
if(NOT PROJECT_IS_TOP_LEVEL)
    list(APPEND sdk_component EXCLUDE_FROM_ALL)
endif()
install(TARGETS LyraLabCABI LyraLabExtensionSDK EXPORT LyraLabExtensionSDKTargets ${sdk_component})
install(EXPORT LyraLabExtensionSDKTargets NAMESPACE LyraLab::
    DESTINATION "${sdk_cmake_dir}" ${sdk_component})
install(FILES cmake/LyraLabExtensionSDKConfig.cmake cmake/LyraLabExtension.cmake
    "${CMAKE_CURRENT_BINARY_DIR}/LyraLabExtensionSDKConfigVersion.cmake"
    DESTINATION "${sdk_cmake_dir}" ${sdk_component})
install(FILES include/LyraLab/extension.h include/LyraLab/extension.hpp
    DESTINATION include/LyraLab ${sdk_component})
install(FILES README.md DESTINATION share/LyraLabExtensionSDK ${sdk_component})
install(FILES examples/CMakeLists.txt examples/textStats.c examples/textStats.json examples/quote.cpp
    DESTINATION share/LyraLabExtensionSDK/examples ${sdk_component})
install(FILES schema/manifest-v1.schema.json
    DESTINATION share/LyraLabExtensionSDK/schema ${sdk_component})
