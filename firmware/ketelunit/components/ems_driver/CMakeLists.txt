# SPDX-License-Identifier: GPL-3.0-or-later
#
# ems_driver: the EMS boiler driver (TQ-14), listen-only. ems_driver.cpp turns
# the bytes between two breaks into boiler::State. Pure C++17 without ESP-IDF
# includes, so the same source also builds in the host tests
# (firmware/host_tests, ADR-016).
idf_component_register(SRCS "ems_driver.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES ems_frame ems_boiler boiler_api)
