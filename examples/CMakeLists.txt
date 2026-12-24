cmake_minimum_required(VERSION 3.25)
project(LyraLabExamples LANGUAGES C CXX)

find_package(LyraLabExtensionSDK 1 CONFIG REQUIRED)
lyralab_add_extension(text_stats textStats.c MANIFEST textStats.json)
target_compile_features(text_stats PRIVATE c_std_99)
lyralab_add_extension(markdown_quote quote.cpp)
