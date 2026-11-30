# SPDX-License-Identifier: GPL-3.0-or-later
#
# ems_driver: the EMS boiler driver (TQ-14), listen-only. ems_driver.cpp turns
# the bytes between two breaks into boiler::State. It is pure C++17 without
# ESP-IDF includes, so the same source also builds in the host tests
# (firmware/host_tests, ADR-016). ems_uart.cpp is the ESP-IDF part (UART1
# receive task) and is not in the host tests.
idf_component_register(SRCS "ems_driver.cpp" "ems_uart.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES ems_frame ems_boiler boiler_api
                       PRIV_REQUIRES esp_driver_uart esp_driver_gpio esp_timer)
