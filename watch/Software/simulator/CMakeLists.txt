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

    # Rider settings from the UNA app: 2 min walk, red badge, no next departure.
    set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-settings")
    add_test(NAME UnaTransitSeed_settings
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/../../samples/app_config.json"
                "${fs_root}/app_config.json")
    add_test(NAME UnaTransitSeed_settings_departures
        COMMAND ${Python3_EXECUTABLE} ${MAKE_DEPARTURES} --scenario variant --line-color 3FA435
                --out "${fs_root}/departures.json")
    set_tests_properties(UnaTransitSeed_settings UnaTransitSeed_settings_departures
        PROPERTIES FIXTURES_SETUP fs_settings)
    add_test(NAME UnaTransitGlance_settings
        COMMAND UnaTransitSimulator --duration-ms 2500 --fs-root "${fs_root}"
                --screenshot "${CMAKE_CURRENT_BINARY_DIR}/glance-settings.bmp")
    set_tests_properties(UnaTransitGlance_settings PROPERTIES
        FIXTURES_REQUIRED fs_settings
        PASS_REGULAR_EXPRESSION "Settings loaded: walk 2, margin 0"
        ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 15)

    # Scheduled departures from a timetable made from a synthetic GTFS feed, with
    # no departures file: 60 days, then 2 days (the glance asks for a new one).
    set(MINI_GTFS "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/tests/mini_gtfs.py")
    set(MAKE_TIMETABLE "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/make_timetable.py")
    add_test(NAME UnaTransitSeed_gtfs
        COMMAND ${Python3_EXECUTABLE} ${MINI_GTFS} --out "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs")
    set_tests_properties(UnaTransitSeed_gtfs PROPERTIES FIXTURES_SETUP gtfs)
    foreach(days 60 2)
        set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-timetable-${days}")
        add_test(NAME UnaTransitSeed_timetable_${days}
            COMMAND ${Python3_EXECUTABLE} ${MAKE_TIMETABLE} "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs"
                    --line T1 --line T1b --from Gare --to Plage --days ${days}
                    --out "${fs_root}/timetable.json")
        set_tests_properties(UnaTransitSeed_timetable_${days} PROPERTIES
            FIXTURES_REQUIRED gtfs FIXTURES_SETUP fs_timetable_${days})
        add_test(NAME UnaTransitGlance_timetable_${days}
            COMMAND UnaTransitSimulator --duration-ms 2500 --fs-root "${fs_root}"
                    --screenshot "${CMAKE_CURRENT_BINARY_DIR}/glance-timetable-${days}.bmp")
        set_tests_properties(UnaTransitGlance_timetable_${days} PROPERTIES
            FIXTURES_REQUIRED fs_timetable_${days}
            PASS_REGULAR_EXPRESSION "Timetable: [0-9]+ bytes"
            FAIL_REGULAR_EXPRESSION "Ignoring timetable"
            ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 15)
    endforeach()

    # Way out and way back. The switch time is midnight, so the way back shows
    # all day; swapped, the way out does.
    foreach(leg back swapped)
        set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-legs-${leg}")
        if(leg STREQUAL "back")
            set(swap false)
            set(pass "Timetable: [0-9]+ bytes from timetable-return.json")
            set(fail "Ignoring timetable")
        else()
            set(swap true)
            set(pass "Timetable: [0-9]+ bytes from timetable.json")
            set(fail "Ignoring timetable|from timetable-return.json")
        endif()
        file(WRITE "${fs_root}/app_config.json"
             "{\"schema\":1,\"values\":{\"returnFrom\":\"00:00\",\"swapLegs\":${swap}}}\n")
        add_test(NAME UnaTransitSeed_legs_${leg}
            COMMAND ${Python3_EXECUTABLE} ${MAKE_TIMETABLE} "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs"
                    --line T1 --line T1b --from Gare --to Plage --days 30
                    --out "${fs_root}/timetable.json" --return-out "${fs_root}/timetable-return.json")
        set_tests_properties(UnaTransitSeed_legs_${leg} PROPERTIES
            FIXTURES_REQUIRED gtfs FIXTURES_SETUP fs_legs_${leg})
        add_test(NAME UnaTransitGlance_legs_${leg}
            COMMAND UnaTransitSimulator --duration-ms 2500 --fs-root "${fs_root}"
                    --screenshot "${CMAKE_CURRENT_BINARY_DIR}/glance-legs-${leg}.bmp")
        set_tests_properties(UnaTransitGlance_legs_${leg} PROPERTIES
            FIXTURES_REQUIRED fs_legs_${leg}
            PASS_REGULAR_EXPRESSION "${pass}"
            FAIL_REGULAR_EXPRESSION "${fail}"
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
