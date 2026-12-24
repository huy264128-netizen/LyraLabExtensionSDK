add_executable(sdk_test sdk.cpp)
target_link_libraries(sdk_test PRIVATE LyraLab::ExtensionSDK ${CMAKE_DL_LIBS})
set_target_properties(sdk_test PROPERTIES CXX_STANDARD 17 CXX_EXTENSIONS OFF)
add_dependencies(sdk_test text_stats markdown_quote)

add_test(NAME sdk_adapter COMMAND sdk_test)
foreach(example IN ITEMS text_stats markdown_quote)
    add_test(NAME sdk_${example}
        COMMAND sdk_test ${example} ./$<TARGET_FILE_NAME:${example}>
        WORKING_DIRECTORY "$<TARGET_FILE_DIR:${example}>")
endforeach()

if(NOT CMAKE_CROSSCOMPILING)
    # Consume the installed, relocatable package without the source tree on
    # the include path. Keep all files inside this test's build directory.
    set(prefix "${CMAKE_CURRENT_BINARY_DIR}/test package")
    add_test(NAME sdk_install COMMAND "${CMAKE_COMMAND}" --install "${PROJECT_BINARY_DIR}"
        --config "$<CONFIG>" --component extension-sdk --prefix "${prefix}")
    set_tests_properties(sdk_install PROPERTIES FIXTURES_SETUP installed_sdk)
    add_test(NAME sdk_consumer COMMAND "${CMAKE_CTEST_COMMAND}" --build-and-test
        "${prefix}/share/LyraLabExtensionSDK/examples" "${CMAKE_CURRENT_BINARY_DIR}/consumer"
        --build-generator "${CMAKE_GENERATOR}" --build-config "$<CONFIG>"
        --build-options "-DCMAKE_PREFIX_PATH=${prefix}"
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}")
    set_tests_properties(sdk_consumer PROPERTIES FIXTURES_REQUIRED installed_sdk)
endif()
