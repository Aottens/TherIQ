# SPDX-License-Identifier: GPL-3.0-or-later
#
# ems_boiler: the boiler's broadcasts 0x18 and 0x19 to boiler::State (TQ-32).
# Pure C++17 without ESP-IDF includes, so the same source also builds in the
# host tests (firmware/host_tests, ADR-016).
idf_component_register(SRCS "ems_boiler.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES ems_frame boiler_api)
