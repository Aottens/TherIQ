// SPDX-License-Identifier: GPL-3.0-or-later
//
// EMS boiler decoding.
//
// Derived from EMS-ESP (GPL-3.0-or-later), https://github.com/emsesp/EMS-ESP32,
// tag v3.9.1, file src/devices/boiler.cpp: Boiler::process_UBAMonitorFast(),
// Boiler::process_UBAMonitorSlow() and Boiler::check_active() (heating active
// = (boilerState & 0x09) == 0x09). Copyright 2020-2026 emsesp.org.
// Only the fields boiler::State has; offsets checked against the boiler
// description (docs/ketels/nefit-topline-compact-hrc25-cw4.md §3 and the
// captured vectors of §8).
//
// Left out on purpose: EMS-ESP's quirk "burnGas on with power 0 -> flame on,
// 100 %", for boilers that only report burnGas. This boiler reports its power.
// Also left out: 0x34 (tap water) and 0x1C (maintenance); not in the API.

#include "ems_boiler.h"

namespace ems_boiler {

namespace {

constexpr uint8_t kBoilerAddress = 0x08;
constexpr uint16_t kTypeMonitorFast = 0x18;
constexpr uint16_t kTypeMonitorSlow = 0x19;

// 0x18 is read up to the service code number at offset 20..21.
constexpr uint8_t kFastMinLength = 22;
// 0x19: only the outdoor temperature at offset 0..1.
constexpr uint8_t kSlowMinLength = 2;

// EMS sends a missing 16-bit sensor as 0x8000, the most negative s16. Read as
// a temperature it would be -3276.8 °C; it means "this boiler has no sensor".
constexpr uint16_t kNoSensor16 = 0x8000;
// Same for the 8-bit water pressure.
constexpr uint8_t kNoSensor8 = 0xFF;

// boilerState (0x18 offset 5).
constexpr uint8_t kStateHeatingDemand = 0x01;  // bit 0
constexpr uint8_t kStateFlame = 0x08;          // bit 3
// Bit 5 locking, bit 6 blocking fault. Bit 7 ("maintenance" in EMS-ESP) is
// not a fault: on this boiler it is the H07 warning, low water pressure, while
// the boiler still heats.
constexpr uint8_t kStateFaultMask = 0x60;

uint16_t u16_at(const ems::Frame &f, uint8_t offset)
{
    return static_cast<uint16_t>((f.data[offset] << 8) | f.data[offset + 1]);
}

template <typename T>
void set(boiler::Reading<T> &r, T value, uint32_t now_ms)
{
    r.availability = boiler::Availability::kValid;
    r.value = value;
    r.updated_ms = now_ms;
}

void set_unsupported(boiler::Reading<float> &r, uint32_t now_ms)
{
    r.availability = boiler::Availability::kUnsupported;
    r.updated_ms = now_ms;
}

// A temperature in 0.1 °C, signed 16 bit, big-endian (the 0x19 outdoor
// temperature can be below zero; the 0x18 ones never are, so reading them as
// signed changes nothing).
void set_temperature(boiler::Reading<float> &r, const ems::Frame &f, uint8_t offset, uint32_t now_ms)
{
    const uint16_t raw = u16_at(f, offset);
    if (raw == kNoSensor16) {
        set_unsupported(r, now_ms);
        return;
    }
    set(r, static_cast<int16_t>(raw) * 0.1f, now_ms);
}

void apply_fast(const ems::Frame &f, uint32_t now_ms, boiler::State &s)
{
    set_temperature(s.flow_c, f, 1, now_ms);
    set_temperature(s.return_c, f, 13, now_ms);
    set(s.modulation_pct, static_cast<float>(f.data[4]), now_ms);

    if (f.data[17] == kNoSensor8) {
        set_unsupported(s.pressure_bar, now_ms);
    } else {
        set(s.pressure_bar, f.data[17] * 0.1f, now_ms);
    }

    const uint8_t status = f.data[5];
    const uint8_t heating = kStateHeatingDemand | kStateFlame;
    set(s.burner_on, (status & kStateFlame) != 0, now_ms);
    set(s.heating_active, (status & heating) == heating, now_ms);
    set(s.fault, (status & kStateFaultMask) != 0, now_ms);

    // Always reported, also in normal operation ("-H" 200): a code alone is
    // not a fault, `fault` above says whether it is one (ADR-020).
    boiler::FaultCode code;
    code.display[0] = static_cast<char>(f.data[18]);
    code.display[1] = static_cast<char>(f.data[19]);
    code.number = u16_at(f, 20);
    set(s.fault_code, code, now_ms);
}

}  // namespace

bool apply(const ems::Frame &frame, uint32_t now_ms, boiler::State &state)
{
    // ponytail: partial telegrams (offset != 0) are skipped. EMS-ESP merges
    // them field by field, but both logs (24 h + 1 h 21 min, 12630 + 1527
    // telegrams of 0x18/0x19) show only offset 0 and full length from this
    // boiler. If another boiler sends partial ones: per-field offset checks
    // like EMS-ESP's has_update().
    if (frame.src != kBoilerAddress || frame.read || frame.offset != 0) {
        return false;
    }
    // All checks before the first write, so a rejected telegram never leaves
    // half a State behind.
    if (frame.type == kTypeMonitorFast && frame.data_length >= kFastMinLength) {
        apply_fast(frame, now_ms, state);
        return true;
    }
    if (frame.type == kTypeMonitorSlow && frame.data_length >= kSlowMinLength) {
        set_temperature(state.outdoor_c, frame, 0, now_ms);
        return true;
    }
    return false;
}

}  // namespace ems_boiler
