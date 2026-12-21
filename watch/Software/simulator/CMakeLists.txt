# Desktop simulator for the UNA Transit glance. Needs UNA_SDK and SDL2.
#
#   cmake -S watch/Software/simulator -B build/watch-sim
#   cmake --build build/watch-sim
#   ctest --test-dir build/watch-sim --output-on-failure
cmake_minimum_required(VERSION 3.21)
project(UnaTransitSimulator C CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
include($ENV{UNA_SDK}/cmake/una-glance-simulator.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/../Libs/libs.cmake)

una_add_glance_simulator(UnaTransitSimulator
    APP_ID "29F6F60C87A97779"
    SOURCES ${LIBS_SOURCES}
    INCLUDE_DIRS ${LIBS_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}
)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(MAKE_DEPARTURES "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/make_departures.py")

    # One run per glance state, each against its own file system root.
    foreach(scenario wait leave variant stale none)
        set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-${scenario}")
        add_test(NAME UnaTransitSeed_${scenario}
            COMMAND ${Python3_EXECUTABLE} ${MAKE_DEPARTURES} --scenario ${scenario} --line-color 3FA435
                    --out "${fs_root}/departures.json")
        set_tests_properties(UnaTransitSeed_${scenario} PROPERTIES FIXTURES_SETUP fs_${scenario})
        add_test(NAME UnaTransitGlance_${scenario}
            COMMAND UnaTransitSimulator --duration-ms 2500 --fs-root "${fs_root}"
                    --screenshot "${CMAKE_CURRENT_BINARY_DIR}/glance-${scenario}.bmp")
        set_tests_properties(UnaTransitGlance_${scenario} PROPERTIES
            FIXTURES_REQUIRED fs_${scenario}
            ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 15)
    endforeach()

    # No file at all.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fs-empty")
    add_test(NAME UnaTransitGlance_nodata
        COMMAND UnaTransitSimulator --duration-ms 2500 --fs-root "${CMAKE_CURRENT_BINARY_DIR}/fs-empty"
                --screenshot "${CMAKE_CURRENT_BINARY_DIR}/glance-nodata.bmp")
    set_tests_properties(UnaTransitGlance_nodata PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 15)
endif()
