# Host unit tests for the UNA Transit watch app, built with the PC's own compiler.
#
#   cmake -S watch/Tests -B build/watch-tests -DCMAKE_BUILD_TYPE=Debug
#   cmake --build build/watch-tests
#   ctest --test-dir build/watch-tests --output-on-failure
#
# Needs UNA_SDK set. GoogleTest is downloaded on the first configure.
cmake_minimum_required(VERSION 3.21)
project(una-transit-tests CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if("$ENV{UNA_SDK}" STREQUAL "")
    message(FATAL_ERROR "UNA_SDK environment variable is not set. Point it at the SDK root.")
endif()
file(TO_CMAKE_PATH "$ENV{UNA_SDK}" UNA_SDK)

set(APP_LIBS "${CMAKE_CURRENT_LIST_DIR}/../Software/Libs")

include("${UNA_SDK}/Tests/Host/cmake/FetchGoogleTest.cmake")

set(COREJSON_DIR "${UNA_SDK}/ThirdParty/coreJSON/source")
add_library(una_test_support STATIC
    "${UNA_SDK}/Tests/Host/support/KernelTestDoubles.cpp"
    "${UNA_SDK}/Libs/Source/UnaLogger/Logger.cpp"
    "${UNA_SDK}/Libs/Source/JSON/JsonStreamReader.cpp"
    "${COREJSON_DIR}/core_json.c"
)
target_include_directories(una_test_support PUBLIC
    "${UNA_SDK}/Tests/Host/support"
    "${UNA_SDK}/Libs/Header"
    "${COREJSON_DIR}/include"
)

add_executable(una-transit-tests
    Departures_test.cpp
    AsciiFold_test.cpp
    LineBadge_test.cpp
    Settings_test.cpp
    Timetable_test.cpp
    "${APP_LIBS}/Source/Departures.cpp"
    "${APP_LIBS}/Source/AsciiFold.cpp"
    "${APP_LIBS}/Source/LineBadge.cpp"
    "${APP_LIBS}/Source/Settings.cpp"
    "${APP_LIBS}/Source/Timetable.cpp"
)
target_include_directories(una-transit-tests PRIVATE "${APP_LIBS}/Header")

if(MSVC)
    target_compile_options(una-transit-tests PRIVATE /W3 /utf-8)
else()
    target_compile_options(una-transit-tests PRIVATE -Wall -Wextra)
endif()

find_package(Threads REQUIRED)
target_link_libraries(una-transit-tests PRIVATE
    una_test_support
    GTest::gtest_main
    Threads::Threads
)

enable_testing()
include(GoogleTest)
gtest_discover_tests(una-transit-tests)
