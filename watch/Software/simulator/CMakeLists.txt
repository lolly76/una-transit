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
    APP_ID "6D103B399525D86E"
    SOURCES ${LIBS_SOURCES}
    INCLUDE_DIRS ${LIBS_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR}
)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(MAKE_DEPARTURES "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/make_departures.py")
    set(CHECK_GLANCE "${CMAKE_CURRENT_SOURCE_DIR}/check_glance.py")

    # Run the glance against a file system root, save a screenshot and check the
    # title and instruction it logged: every EXPECT regex must match, no REJECT may.
    function(add_glance_test name fs_root)
        cmake_parse_arguments(ARG "" "FIXTURE" "EXPECT;REJECT" ${ARGN})
        set(checks "")
        foreach(pattern IN LISTS ARG_EXPECT)
            list(APPEND checks --expect "${pattern}")
        endforeach()
        foreach(pattern IN LISTS ARG_REJECT)
            list(APPEND checks --reject "${pattern}")
        endforeach()
        add_test(NAME UnaTransitGlance_${name}
            COMMAND ${Python3_EXECUTABLE} ${CHECK_GLANCE} ${checks} --
                    $<TARGET_FILE:UnaTransitSimulator> --duration-ms 2500 --fs-root "${fs_root}"
                    --screenshot "${CMAKE_CURRENT_BINARY_DIR}/glance-${name}.bmp")
        set_tests_properties(UnaTransitGlance_${name} PROPERTIES
            ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 15)
        if(ARG_FIXTURE)
            set_tests_properties(UnaTransitGlance_${name} PROPERTIES FIXTURES_REQUIRED ${ARG_FIXTURE})
        endif()
    endfunction()

    # One run per glance state, each against its own file system root. The
    # minutes allow for the second or two the run takes (make_departures.py
    # gives the times of each scenario).
    set(expect_wait    "Advice: Leave in [34] min \\| 1[56] min")
    set(expect_leave   "Advice: Leave now \\| 1[34] min")
    set(expect_toolate "Advice: Next in [12] min \\| [45] min")
    set(expect_variant "Advice: Leave in [34] min \\| 12b 1[89]")
    set(expect_stale   "Advice: [67] min\\? old data")
    set(expect_none    "Advice: No departures")
    set(expect_far     "Advice: Leave in 7h5[34] \\| 8h5[34]")
    foreach(scenario wait leave toolate variant stale none far)
        set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-${scenario}")
        add_test(NAME UnaTransitSeed_${scenario}
            COMMAND ${Python3_EXECUTABLE} ${MAKE_DEPARTURES} --scenario ${scenario} --line-color 3FA435
                    --out "${fs_root}/departures.json")
        set_tests_properties(UnaTransitSeed_${scenario} PROPERTIES FIXTURES_SETUP fs_${scenario})
        add_glance_test(${scenario} "${fs_root}" FIXTURE fs_${scenario}
            EXPECT "Title: 12 Riverside Park" "${expect_${scenario}}")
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
    add_glance_test(settings "${fs_root}" FIXTURE fs_settings
        EXPECT "Settings loaded: walk 2, margin 0" "Advice: Leave in [78] min"
        REJECT "Advice: [^\\n]*\\|")

    # Scheduled departures from a timetable made from a synthetic GTFS feed, with
    # no departures file: 60 days, then 2 days (the glance asks for a new one).
    set(MINI_GTFS "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/tests/mini_gtfs.py")
    set(MAKE_TIMETABLE "${CMAKE_CURRENT_SOURCE_DIR}/../../../tools/make_timetable.py")
    add_test(NAME UnaTransitSeed_gtfs
        COMMAND ${Python3_EXECUTABLE} ${MINI_GTFS} --out "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs")
    set_tests_properties(UnaTransitSeed_gtfs PROPERTIES FIXTURES_SETUP gtfs)
    # In its last days the title alternates between the notice and the direction.
    set(title_60 "Title: T1b? Plage")
    set(title_2  "Title: T1b? Update in 1d" "Title: T1b? Plage")
    set(reject_60 "Ignoring timetable" "Title: [^\\n]*Update")
    set(reject_2  "Ignoring timetable")
    foreach(days 60 2)
        set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-timetable-${days}")
        add_test(NAME UnaTransitSeed_timetable_${days}
            COMMAND ${Python3_EXECUTABLE} ${MAKE_TIMETABLE} "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs"
                    --line T1 --line T1b --from Gare --to Plage --days ${days}
                    --out "${fs_root}/timetable.json")
        # "Today" is the feed's (Europe/Paris), whatever the machine's time zone.
        set_tests_properties(UnaTransitSeed_timetable_${days} PROPERTIES
            FIXTURES_REQUIRED gtfs FIXTURES_SETUP fs_timetable_${days} ENVIRONMENT "TZ=Europe/Paris")
        add_glance_test(timetable_${days} "${fs_root}" FIXTURE fs_timetable_${days}
            EXPECT "Timetable: [0-9]+ bytes" "Departures worked out, kept for [0-9]+ s" ${title_${days}}
                   "Advice: (Leave|Next in)"
            REJECT ${reject_${days}})
    endforeach()

    # A timetable that starts in three days: its first departure with its day,
    # and no request for a new timetable.
    set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-timetable-later")
    add_test(NAME UnaTransitSeed_timetable_later
        COMMAND ${Python3_EXECUTABLE} ${MAKE_TIMETABLE} "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs"
                --line T1 --from Gare --to Plage --start +3 --days 2
                --out "${fs_root}/timetable.json")
    set_tests_properties(UnaTransitSeed_timetable_later PROPERTIES
        FIXTURES_REQUIRED gtfs FIXTURES_SETUP fs_timetable_later ENVIRONMENT "TZ=Europe/Paris")
    add_glance_test(timetable_later "${fs_root}" FIXTURE fs_timetable_later
        EXPECT "Title: T1 Plage" "Advice: Next [A-Z][a-z][a-z] 00:15"
        REJECT "Ignoring timetable" "Title: [^\\n]*Update" "No departures" "Advice: [^\\n]*\\|")

    # Way out and way back. The switch time is midnight, so the way back shows
    # all day; swapped, the way out does.
    foreach(leg back swapped)
        set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-legs-${leg}")
        if(leg STREQUAL "back")
            set(swap false)
            set(file "timetable-return.json")
            set(title "Title: T1b? Gare")
            set(reject "Ignoring timetable")
        else()
            set(swap true)
            set(file "timetable.json")
            set(title "Title: T1b? Plage")
            set(reject "Ignoring timetable" "from timetable-return.json")
        endif()
        file(WRITE "${fs_root}/app_config.json"
             "{\"schema\":1,\"values\":{\"returnFrom\":\"00:00\",\"swapLegs\":${swap}}}\n")
        add_test(NAME UnaTransitSeed_legs_${leg}
            COMMAND ${Python3_EXECUTABLE} ${MAKE_TIMETABLE} "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs"
                    --line T1 --line T1b --from Gare --to Plage --days 30
                    --out "${fs_root}/timetable.json" --return-out "${fs_root}/timetable-return.json")
        set_tests_properties(UnaTransitSeed_legs_${leg} PROPERTIES
            FIXTURES_REQUIRED gtfs FIXTURES_SETUP fs_legs_${leg})
        add_glance_test(legs_${leg} "${fs_root}" FIXTURE fs_legs_${leg}
            EXPECT "Timetable: [0-9]+ bytes from ${file}" "${title}" "Advice: (Leave|Next in)"
            REJECT ${reject})
    endforeach()

    # A way back that cannot be read is never replaced by the way out, and a
    # single broken timetable is not "No data yet".
    set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-legs-broken")
    file(WRITE "${fs_root}/app_config.json" "{\"schema\":1,\"values\":{\"returnFrom\":\"00:00\"}}\n")
    add_test(NAME UnaTransitSeed_legs_broken
        COMMAND ${Python3_EXECUTABLE} ${MAKE_TIMETABLE} "${CMAKE_CURRENT_BINARY_DIR}/mini-gtfs"
                --line T1 --from Gare --to Plage --days 30 --out "${fs_root}/timetable.json")
    add_test(NAME UnaTransitSeed_legs_broken_return
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt"
                "${fs_root}/timetable-return.json")
    set_tests_properties(UnaTransitSeed_legs_broken PROPERTIES FIXTURES_REQUIRED gtfs)
    set_tests_properties(UnaTransitSeed_legs_broken UnaTransitSeed_legs_broken_return
        PROPERTIES FIXTURES_SETUP fs_legs_broken)
    add_glance_test(legs_broken "${fs_root}" FIXTURE fs_legs_broken
        EXPECT "Ignoring timetable-return.json" "Title: UNA Transit" "Advice: Timetable error"
        REJECT "Advice: (Leave|Next in)")

    set(fs_root "${CMAKE_CURRENT_BINARY_DIR}/fs-unreadable")
    file(WRITE "${fs_root}/timetable.json" "{\"schema\":2,\"line\":\"12\"}\n")
    add_glance_test(unreadable "${fs_root}"
        EXPECT "Advice: Timetable error" REJECT "Advice: No data yet")

    # No file at all.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fs-empty")
    add_glance_test(nodata "${CMAKE_CURRENT_BINARY_DIR}/fs-empty"
        EXPECT "Title: UNA Transit" "Advice: No data yet")
endif()
