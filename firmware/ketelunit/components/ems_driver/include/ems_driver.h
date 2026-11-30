// SPDX-License-Identifier: GPL-3.0-or-later
//
// EMS driver: the boiler::Boiler for an EMS boiler (ADR-003, ADR-020).
// Listen-only for now: writing is TQ-15 (hard rule 2, ADR-022).
//
// Where it sits:
//
//   UART task (ems_uart.cpp, ESP-IDF)    this class (pure, host-tested)
//   ---------------------------------    ------------------------------
//   collects bytes until a break    -->  on_break(): ems::decode(),
//                                        ems_boiler::apply() on its own
//                                        State, then publish()
//
// The UART part is kept out of this file so the logic builds and runs in the
// host tests without an ESP32.

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "boiler_api.h"

namespace ems_driver {

// Bus statistics, for logging and diagnostics.
struct Counters {
    uint32_t telegrams;  // decoded with a good CRC
    uint32_t polls;      // one byte + break: a poll or an ack
    uint32_t errors;     // bad CRC, or a length that is no telegram
};

class EmsBoiler final : public boiler::Boiler {
public:
    // `bytes`: everything the UART received since the previous break,
    // INCLUDING the break, which on the ESP32 family arrives as one trailing
    // 0x00 byte. Called from the UART task only.
    void on_break(const uint8_t *bytes, size_t length, uint32_t now_ms);

    // Safe from any task.
    Counters counters() const;

private:
    // Listen-only: nothing is sent on the bus until writing is built (TQ-15,
    // hard rule 2, ADR-020/022). The base class already refuses while
    // read-only; this refuses even after enable_writes(true).
    boiler::WriteResult do_set_flow_setpoint(float) override { return boiler::WriteResult::kNotSupported; }
    boiler::WriteResult do_set_heating(bool) override { return boiler::WriteResult::kNotSupported; }

    // The driver's own working copy (ADR-020). apply() updates it field by
    // field; publish() then hands it over whole, so a reader never sees a
    // half-applied telegram. Only the UART task touches it, so no lock.
    boiler::State state_;

    // Written by the UART task, read by a logging task. std::atomic makes
    // each increment and read indivisible without a mutex.
    std::atomic<uint32_t> telegrams_{0};
    std::atomic<uint32_t> polls_{0};
    std::atomic<uint32_t> errors_{0};
};

}  // namespace ems_driver
