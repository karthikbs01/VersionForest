cmake_minimum_required(VERSION 3.16)
project(VersionForest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(VersionForestCore STATIC
    src/FileScanner.cpp
    src/DuplicateDetector.cpp
    src/FilenameNormalization.cpp
    src/FilenameTrie.cpp
    src/Similarity.cpp
    src/VersionForest.cpp
    src/VersionAnalysis.cpp
    src/NewFile.cpp
    src/Benchmark.cpp
)
target_include_directories(VersionForestCore PUBLIC include)

add_executable(VersionForest src/main.cpp src/AnalysisDisplay.cpp)
target_link_libraries(VersionForest PRIVATE VersionForestCore)

include(CTest)
if(BUILD_TESTING)
    add_executable(VersionForestTests tests/Phase2Tests.cpp)
    target_link_libraries(VersionForestTests PRIVATE VersionForestCore)
    add_test(NAME VersionForestCore COMMAND VersionForestTests)
    add_executable(VersionForestFinalTests tests/Phase3Tests.cpp)
    target_link_libraries(VersionForestFinalTests PRIVATE VersionForestCore)
    add_test(NAME VersionForestRecoveryAndBenchmark COMMAND VersionForestFinalTests)
    add_test(NAME VersionForestCLI
        COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:VersionForest> -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/Phase3CliTests.cmake)
endif()
