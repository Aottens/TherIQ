// SPDX-License-Identifier: GPL-3.0-or-later
//
// TQ-14: the EMS driver, without the UART. ems_driver::EmsBoiler gets the
// bytes the UART received up to and including a break, exactly as the UART
// task hands them over, and must end up with the right boiler::State.
//
// On the ESP32 family a break arrives as one extra 0x00 byte after the
// telegram (EMS-ESP v3.9.1, src/uart/emsuart_esp32.cpp). So every chunk here
// is a captured telegram, CRC included, followed by 0x00. The telegrams are
// the vectors of docs/ketels/nefit-topline-compact-hrc25-cw4.md §8 and the
// fault 2E of Sunday 2026-11-29 01:54:57, the same bytes as in
// test_ems_boiler.cpp (TQ-32).

// assert() is the whole test framework (ADR-016); keep it on in every build.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "ems_driver.h"

namespace {

using boiler::Availability;
using boiler::WriteResult;

constexpr uint32_t kNow = 654321;

// §8, UBAMonitorFast in CV operation, then the break byte.
const std::vector<uint8_t> kFast = {0x08, 0x00, 0x18, 0x00, 0x50, 0x02, 0x8D, 0x55, 0x55, 0x09, 0x01,
                                    0x25, 0x62, 0x02, 0x03, 0x80, 0x00, 0x02, 0x0D, 0x01, 0x70, 0x19,
                                    0x2D, 0x48, 0x00, 0xC8, 0x00, 0x02, 0x00, 0x1B, 0x00};

// §8, UBAMonitorSlow: no outdoor sensor. The longest telegram on this bus.
const std::vector<uint8_t> kSlow = {0x08, 0x00, 0x19, 0x00, 0x80, 0x00, 0x02, 0x74, 0x80, 0x00, 0x00,
                                    0x00, 0x00, 0x5A, 0x02, 0xC3, 0x3E, 0x18, 0x6C, 0xCF, 0x00, 0x00,
                                    0x00, 0x15, 0x99, 0x3B, 0x00, 0xD0, 0x61, 0x00, 0x00, 0xC8, 0x00};

// §8, UBAMonitorWW: a good telegram, but tap water is not in the API.
const std::vector<uint8_t> kTapWater = {0x08, 0x00, 0x34, 0x00, 0x3C, 0x02, 0x03, 0x80, 0x00, 0x21, 0x00, 0x00,
                                        0x03, 0x00, 0x02, 0xD3, 0x94, 0x01, 0xF2, 0xDD, 0x00, 0xD9, 0x00};

// Fault 2E (207), low water pressure: status C0, 0.2 bar.
const std::vector<uint8_t> kFault2E = {0x08, 0x00, 0x18, 0x00, 0x07, 0x01, 0xDA, 0x00, 0x00, 0xC0, 0x00,
                                       0x00, 0x62, 0x01, 0x72, 0x80, 0x00, 0x01, 0xEE, 0x00, 0x00, 0x02,
                                       0x32, 0x45, 0x00, 0xCF, 0x00, 0x00, 0x00, 0xDF, 0x00};

// The boiler polls address 0x17 (the RC20): one byte, then the break.
const std::vector<uint8_t> kPoll = {0x97, 0x00};

bool near(float a, float b) { return std::fabs(a - b) < 0.001f; }

bool is(const boiler::Reading<float> &r, float value)
{
    return r.valid() && r.updated_ms == kNow && near(r.value, value);
}

bool is(const boiler::Reading<bool> &r, bool value) { return r.valid() && r.updated_ms == kNow && r.value == value; }

void feed(ems_driver::EmsBoiler &b, const std::vector<uint8_t> &chunk, uint32_t now_ms = kNow)
{
    b.on_break(chunk.data(), chunk.size(), now_ms);
}

// The done criterion of TQ-14: flow, return and modulation of the own boiler
// reach the snapshot the control loop reads, via the break-delimited bytes.
void test_fast_reaches_snapshot()
{
    ems_driver::EmsBoiler b;
    feed(b, kFast);
    const boiler::State s = b.state();
    assert(is(s.flow_c, 65.3f));
    assert(is(s.return_c, 52.5f));
    assert(is(s.modulation_pct, 85.0f));
    assert(is(s.pressure_bar, 2.5f));
    assert(is(s.burner_on, true));
    assert(is(s.heating_active, true));
    assert(is(s.fault, false));
    assert(s.fault_code.valid() && std::strcmp(s.fault_code.value.display, "-H") == 0 &&
           s.fault_code.value.number == 200);

    const ems_driver::Counters c = b.counters();
    assert(c.telegrams == 1 && c.polls == 0 && c.errors == 0);
}

// 0x19 after 0x18: one State, both kept (the driver does not start over).
void test_slow_adds_to_state()
{
    ems_driver::EmsBoiler b;
    feed(b, kFast);
    feed(b, kSlow);
    const boiler::State s = b.state();
    assert(is(s.flow_c, 65.3f));
    assert(s.outdoor_c.availability == Availability::kUnsupported);
    assert(b.counters().telegrams == 2);
}

// A good telegram the API has no field for: counted, State unchanged.
void test_tap_water_counted_not_applied()
{
    ems_driver::EmsBoiler b;
    feed(b, kTapWater);
    assert(b.state().flow_c.availability == Availability::kUnknown);
    const ems_driver::Counters c = b.counters();
    assert(c.telegrams == 1 && c.errors == 0);
}

// The 2E lock-out shows as a fault with the display code.
void test_fault_2e()
{
    ems_driver::EmsBoiler b;
    feed(b, kFault2E);
    const boiler::State s = b.state();
    assert(is(s.fault, true));
    assert(std::strcmp(s.fault_code.value.display, "2E") == 0 && s.fault_code.value.number == 207);
    assert(is(s.pressure_bar, 0.2f));
    assert(is(s.modulation_pct, 0.0f));
}

// A poll (one byte + break) is normal bus traffic: counted apart, not an error.
void test_poll_counted()
{
    ems_driver::EmsBoiler b;
    feed(b, kPoll);
    const ems_driver::Counters c = b.counters();
    assert(c.polls == 1 && c.telegrams == 0 && c.errors == 0);
    assert(b.state().flow_c.availability == Availability::kUnknown);
}

// Noise, a bad CRC, or a chunk without its break byte: counted as an error,
// State untouched. Lengths follow EMS-ESP: 2, or 6..33 (5-byte telegram up to
// 32, plus the break); anything else is not a telegram.
void test_errors_leave_state_alone()
{
    ems_driver::EmsBoiler b;

    std::vector<uint8_t> bad_crc = kFast;
    bad_crc[bad_crc.size() - 2] ^= 0x01;  // the CRC byte, just before the break
    feed(b, bad_crc);

    // Without the break byte the CRC lands where the break should be.
    const std::vector<uint8_t> no_break(kFast.begin(), kFast.end() - 1);
    feed(b, no_break);

    feed(b, {0x00});                          // a break alone
    feed(b, {0x08, 0x00, 0x18, 0x00});        // 3 bytes + break: too short
    feed(b, std::vector<uint8_t>(34, 0x55));  // longer than any telegram

    assert(b.state().flow_c.availability == Availability::kUnknown);
    const ems_driver::Counters c = b.counters();
    assert(c.errors == 5 && c.telegrams == 0 && c.polls == 0);

    // The next good telegram still gets through.
    feed(b, kFast);
    assert(is(b.state().flow_c, 65.3f));
}

// Read-only (hard rule 2, ADR-020, ADR-022): writes are refused while
// read-only, and even with writes enabled this driver sends nothing yet
// (writing is TQ-15).
void test_never_writes()
{
    ems_driver::EmsBoiler b;
    assert(b.set_flow_setpoint(50.0f) == WriteResult::kWritesDisabled);
    assert(b.set_heating(true) == WriteResult::kWritesDisabled);
    b.enable_writes(true);
    assert(b.set_flow_setpoint(50.0f) == WriteResult::kNotSupported);
    assert(b.set_heating(true) == WriteResult::kNotSupported);
}

}  // namespace

int main()
{
    test_fast_reaches_snapshot();
    test_slow_adds_to_state();
    test_tap_water_counted_not_applied();
    test_fault_2e();
    test_poll_counted();
    test_errors_leave_state_alone();
    test_never_writes();
    std::puts("TQ-14 ems_driver: all tests passed");
    return 0;
}
