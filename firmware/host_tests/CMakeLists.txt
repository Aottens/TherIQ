# SPDX-License-Identifier: GPL-3.0-or-later
#
# Host-side unit tests for the pure-logic components (ADR-016).
# Runs on the build machine itself, without ESP-IDF:
#   cmake -S firmware/host_tests -B build/host
#   cmake --build build/host
#   ctest --test-dir build/host --output-on-failure
# The component sources are compiled exactly as the firmware uses them.

cmake_minimum_required(VERSION 3.20)
project(theriq_host_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Werror)

enable_testing()

set(COMPONENTS ${CMAKE_CURRENT_SOURCE_DIR}/../ketelunit/components)

add_library(ems_frame ${COMPONENTS}/ems_frame/ems_frame.cpp)
target_include_directories(ems_frame PUBLIC ${COMPONENTS}/ems_frame/include)

# One executable per task; the TQ id is in the test name.
add_executable(test_ems_crc test_ems_crc.cpp)
target_link_libraries(test_ems_crc ems_frame)
add_test(NAME TQ-03_ems_crc COMMAND test_ems_crc)

add_executable(test_ems_frame test_ems_frame.cpp)
target_link_libraries(test_ems_frame ems_frame)
add_test(NAME TQ-12_ems_frame COMMAND test_ems_frame)

# Header-only: nothing to compile, only the include path.
add_library(boiler_api INTERFACE)
target_include_directories(boiler_api INTERFACE ${COMPONENTS}/boiler_api/include)

add_executable(test_boiler_api test_boiler_api.cpp)
target_link_libraries(test_boiler_api boiler_api)
add_test(NAME TQ-11_boiler_api COMMAND test_boiler_api)

# Room control: on/off with hysteresis (TQ-22) and the week schedule (TQ-23).
# Uses boiler::Reading for the room temperature, not the Boiler class.
add_library(control ${COMPONENTS}/control/control.cpp)
target_include_directories(control PUBLIC ${COMPONENTS}/control/include)
target_link_libraries(control PUBLIC boiler_api)

add_executable(test_onoff_controller test_onoff_controller.cpp)
target_link_libraries(test_onoff_controller control)
add_test(NAME TQ-22_onoff_controller COMMAND test_onoff_controller)

add_executable(test_week_schedule test_week_schedule.cpp)
target_link_libraries(test_week_schedule control)
add_test(NAME TQ-23_week_schedule COMMAND test_week_schedule)

# Boiler broadcasts 0x18 and 0x19 to boiler::State (TQ-32).
add_library(ems_boiler ${COMPONENTS}/ems_boiler/ems_boiler.cpp)
target_include_directories(ems_boiler PUBLIC ${COMPONENTS}/ems_boiler/include)
target_link_libraries(ems_boiler PUBLIC ems_frame boiler_api)

add_executable(test_ems_boiler test_ems_boiler.cpp)
target_link_libraries(test_ems_boiler ems_boiler)
add_test(NAME TQ-32_ems_boiler COMMAND test_ems_boiler)

# EMS driver without the UART (TQ-14): break-delimited bytes to the snapshot.
# Only the pure source; ems_uart.cpp is ESP-IDF and builds in the firmware.
add_library(ems_driver ${COMPONENTS}/ems_driver/ems_driver.cpp)
target_include_directories(ems_driver PUBLIC ${COMPONENTS}/ems_driver/include)
target_link_libraries(ems_driver PUBLIC ems_boiler)

add_executable(test_ems_driver test_ems_driver.cpp)
target_link_libraries(test_ems_driver ems_driver)
add_test(NAME TQ-14_ems_driver COMMAND test_ems_driver)
