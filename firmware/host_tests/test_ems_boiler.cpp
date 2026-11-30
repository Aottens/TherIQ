// SPDX-License-Identifier: GPL-3.0-or-later
//
// TQ-32: decoding the boiler's broadcasts 0x18 (UBAMonitorFast) and 0x19
// (UBAMonitorSlow) into boiler::State.
//
// Every telegram here was captured on Aernout's own boiler (Nefit TopLine
// Compact HRC 25/CW4, GB162), CRC byte included:
// - the three vectors of docs/ketels/nefit-topline-compact-hrc25-cw4.md §8,
//   with the values EMS-ESP showed for them (2026-11-29-values.txt);
// - the first 0x18 with fault 2E (207), low water pressure, and the first one
//   after refilling, from docs/ketels/logs/2026-11-28-txoff.log.gz:
//     gzcat docs/ketels/logs/2026-11-28-txoff.log.gz | grep 'Rx: 08 00 18 ' |
//       awk '/ 32 45 00 CF /{if(!e){print;e=1};next} e{print;exit}'
// (no backslash at the end of a // line: GCC -Wcomment, -Werror)

// assert() is the whole test framework (ADR-016); keep it on in every build.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "ems_boiler.h"
#include "ems_frame.h"

namespace {

using boiler::Availability;
using boiler::State;

constexpr uint32_t kNow = 123456;

// §8, UBAMonitorFast in CV operation: flame on, 85 %, service code "-H" 200.
const std::initializer_list<uint8_t> kFast = {0x08, 0x00, 0x18, 0x00, 0x50, 0x02, 0x8D, 0x55, 0x55, 0x09,
                                              0x01, 0x25, 0x62, 0x02, 0x03, 0x80, 0x00, 0x02, 0x0D, 0x01,
                                              0x70, 0x19, 0x2D, 0x48, 0x00, 0xC8, 0x00, 0x02, 0x00, 0x1B};

// §8, UBAMonitorSlow: outdoor temperature 0x8000, no outdoor sensor.
const std::initializer_list<uint8_t> kSlow = {0x08, 0x00, 0x19, 0x00, 0x80, 0x00, 0x02, 0x74, 0x80, 0x00, 0x00,
                                              0x00, 0x00, 0x5A, 0x02, 0xC3, 0x3E, 0x18, 0x6C, 0xCF, 0x00, 0x00,
                                              0x00, 0x15, 0x99, 0x3B, 0x00, 0xD0, 0x61, 0x00, 0x00, 0xC8};

// §8, UBAMonitorWW: tap water, not in the boiler API.
const std::initializer_list<uint8_t> kTapWater = {0x08, 0x00, 0x34, 0x00, 0x3C, 0x02, 0x03, 0x80, 0x00, 0x21, 0x00,
                                                  0x00, 0x03, 0x00, 0x02, 0xD3, 0x94, 0x01, 0xF2, 0xDD, 0x00, 0xD9};

// Sun 2026-11-29 01:54:57: status C0 (blocking fault + maintenance bit),
// pressure 0.2 bar, service code "2E" 207.
const std::initializer_list<uint8_t> kFault2E = {0x08, 0x00, 0x18, 0x00, 0x07, 0x01, 0xDA, 0x00, 0x00, 0xC0,
                                                 0x00, 0x00, 0x62, 0x01, 0x72, 0x80, 0x00, 0x01, 0xEE, 0x00,
                                                 0x00, 0x02, 0x32, 0x45, 0x00, 0xCF, 0x00, 0x00, 0x00, 0xDF};

// Sun 2026-11-29 08:32:51, just refilled: status 02 (tap water demand, no
// flame), pressure 1.4 bar, service code "0C" 283 (burner start).
const std::initializer_list<uint8_t> kRecovered = {0x08, 0x00, 0x18, 0x00, 0x41, 0x00, 0x9E, 0x8F, 0x00, 0x02,
                                                   0x11, 0x4C, 0x62, 0x00, 0xC2, 0x80, 0x00, 0x00, 0xFD, 0x00,
                                                   0x00, 0x0E, 0x30, 0x43, 0x01, 0x1B, 0x00, 0x03, 0x00, 0xE4};

ems::Frame frame_of(std::initializer_list<uint8_t> telegram)
{
    ems::Frame frame;
    const bool ok = ems::decode(telegram.begin(), telegram.size(), frame);
    assert(ok);  // the captured CRC is right, so this is a real telegram
    return frame;
}

bool near(float a, float b) { return std::fabs(a - b) < 0.001f; }

// Valid, read at kNow, with this value.
bool is(const boiler::Reading<float> &r, float value)
{
    return r.valid() && r.updated_ms == kNow && near(r.value, value);
}

bool is(const boiler::Reading<bool> &r, bool value) { return r.valid() && r.updated_ms == kNow && r.value == value; }

bool is_code(const boiler::Reading<boiler::FaultCode> &r, const char *display, uint16_t number)
{
    return r.valid() && r.updated_ms == kNow && std::strcmp(r.value.display, display) == 0 &&
           r.value.number == number;
}

// Nothing in `s` has been set: every Reading still at its default.
bool untouched(const State &s)
{
    return s.burner_on.availability == Availability::kUnknown &&
           s.heating_active.availability == Availability::kUnknown &&
           s.fault.availability == Availability::kUnknown && s.fault_code.availability == Availability::kUnknown &&
           s.modulation_pct.availability == Availability::kUnknown &&
           s.flow_c.availability == Availability::kUnknown && s.return_c.availability == Availability::kUnknown &&
           s.pressure_bar.availability == Availability::kUnknown &&
           s.outdoor_c.availability == Availability::kUnknown;
}

// §8 vector 1: every 0x18 field the API has, as EMS-ESP showed it.
void test_fast_heating()
{
    State s;
    assert(ems_boiler::apply(frame_of(kFast), kNow, s));
    assert(is(s.flow_c, 65.3f));
    assert(is(s.return_c, 52.5f));
    assert(is(s.modulation_pct, 85.0f));
    assert(is(s.pressure_bar, 2.5f));
    assert(is(s.burner_on, true));
    assert(is(s.heating_active, true));
    assert(is(s.fault, false));  // "-H" is normal CV operation, not a fault
    assert(is_code(s.fault_code, "-H", 200));
    // 0x18 carries no outdoor temperature: left as it was.
    assert(s.outdoor_c.availability == Availability::kUnknown);
}

// §8 vector 2: no outdoor sensor, and nothing else from 0x19 in the API.
void test_slow_no_outdoor_sensor()
{
    State s;
    assert(ems_boiler::apply(frame_of(kSlow), kNow, s));
    assert(s.outdoor_c.availability == Availability::kUnsupported);
    assert(s.outdoor_c.updated_ms == kNow);
    assert(s.flow_c.availability == Availability::kUnknown);
}

// A boiler with an outdoor sensor: signed, 0.1 °C. -2.5 °C = 0xFFE7.
void test_slow_outdoor_negative()
{
    ems::Frame f = frame_of(kSlow);
    f.data[0] = 0xFF;
    f.data[1] = 0xE7;
    State s;
    assert(ems_boiler::apply(f, kNow, s));
    assert(is(s.outdoor_c, -2.5f));
}

// §8 vector 3: tap water is not in the API, State stays as it was.
void test_tap_water_ignored()
{
    State s;
    assert(!ems_boiler::apply(frame_of(kTapWater), kNow, s));
    assert(untouched(s));
}

// The 2E lock-out of Sunday night: fault, with the code from the display.
void test_fault_2e()
{
    State s;
    assert(ems_boiler::apply(frame_of(kFault2E), kNow, s));
    assert(is(s.fault, true));
    assert(is_code(s.fault_code, "2E", 207));
    assert(is(s.pressure_bar, 0.2f));
    assert(is(s.burner_on, false));
    assert(is(s.heating_active, false));
    assert(is(s.flow_c, 47.4f));
    assert(is(s.return_c, 49.4f));
    assert(is(s.modulation_pct, 0.0f));
}

// After refilling at 08:32 the fault clears in the same State.
void test_fault_recovers()
{
    State s;
    assert(ems_boiler::apply(frame_of(kFault2E), kNow - 1000, s));
    assert(s.fault.value);
    assert(ems_boiler::apply(frame_of(kRecovered), kNow, s));
    assert(is(s.fault, false));
    assert(is_code(s.fault_code, "0C", 283));
    assert(is(s.pressure_bar, 1.4f));
    assert(is(s.burner_on, false));
    assert(is(s.heating_active, false));  // status 02: tap water demand only
}

// 0x8000 (16 bit) and 0xFF (pressure) mean "no sensor" (boiler description,
// "Hoe je een telegram leest"): unsupported, not a temperature of -3276.8 °C.
void test_no_sensor_values()
{
    ems::Frame f = frame_of(kFast);
    f.data[13] = 0x80;  // return
    f.data[14] = 0x00;
    f.data[17] = 0xFF;  // pressure
    State s;
    assert(ems_boiler::apply(f, kNow, s));
    assert(s.return_c.availability == Availability::kUnsupported);
    assert(s.pressure_bar.availability == Availability::kUnsupported);
    assert(is(s.flow_c, 65.3f));
}

// Not from the boiler, a read request, a partial telegram, or cut short:
// none of these may change State.
void test_rejected_frames()
{
    for (const auto &telegram : {kFast, kSlow}) {
        const ems::Frame good = frame_of(telegram);

        ems::Frame other_sender = good;
        other_sender.src = 0x17;  // the RC20
        ems::Frame read_request = good;
        read_request.read = true;
        ems::Frame partial = good;
        partial.offset = 1;
        ems::Frame too_short = good;
        too_short.data_length = 1;

        for (const ems::Frame &f : {other_sender, read_request, partial, too_short}) {
            State s;
            assert(!ems_boiler::apply(f, kNow, s));
            assert(untouched(s));
        }
    }
}

// 0x18 needs everything up to the service code number (offset 20..21).
void test_fast_needs_service_code()
{
    ems::Frame f = frame_of(kFast);
    f.data_length = 21;
    State s;
    assert(!ems_boiler::apply(f, kNow, s));
    assert(untouched(s));
    f.data_length = 22;
    assert(ems_boiler::apply(f, kNow, s));
}

}  // namespace

int main()
{
    test_fast_heating();
    test_slow_no_outdoor_sensor();
    test_slow_outdoor_negative();
    test_tap_water_ignored();
    test_fault_2e();
    test_fault_recovers();
    test_no_sensor_values();
    test_rejected_frames();
    test_fast_needs_service_code();
    std::puts("TQ-32 ems_boiler: all tests passed");
    return 0;
}
