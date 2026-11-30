// SPDX-License-Identifier: GPL-3.0-or-later
//
// EMS boiler decoding: turns the two telegrams the boiler broadcasts on its
// own, 0x18 UBAMonitorFast (every 10 s) and 0x19 UBAMonitorSlow (every
// minute), into the fields of boiler::State. Pure logic, no ESP-IDF.
//
// The EMS driver (TQ-14) calls apply() for every telegram it has decoded with
// ems::decode(), on its own State, and then publish()es that State as the new
// snapshot. Which byte means what is in docs/ketels/nefit-topline-compact-
// hrc25-cw4.md §3.
//
// Protocol knowledge from EMS-ESP (GPL-3.0), see ems_boiler.cpp and NOTICE.

#pragma once

#include <cstdint>

#include "boiler_api.h"
#include "ems_frame.h"

namespace ems_boiler {

// Updates `state` from `frame` if it is a full 0x18 or 0x19 broadcast from
// the boiler (address 0x08), and stamps every field it sets with `now_ms`.
// Returns true if it changed `state`. Any other telegram (another sender, a
// read request, a partial or short telegram, another type) returns false and
// leaves `state` exactly as it was.
bool apply(const ems::Frame &frame, uint32_t now_ms, boiler::State &state);

}  // namespace ems_boiler
