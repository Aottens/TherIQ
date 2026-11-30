// SPDX-License-Identifier: GPL-3.0-or-later
//
// EMS driver, the pure part: from break-delimited bytes to boiler::State.
//
// Length rule and the trailing break byte derived from EMS-ESP
// (GPL-3.0-or-later), https://github.com/emsesp/EMS-ESP32, tag v3.9.1, file
// src/uart/emsuart_esp32.cpp: EMSuart::uart_event_task(). Copyright 2020-2026
// emsesp.org. On the ESP32 the UART reports a break as one extra 0x00 byte
// after the telegram; EMS-ESP takes length 2 as a poll/ack and 6..33
// (EMS_MAXBUFFERSIZE) as a telegram, and drops everything else.

#include "ems_driver.h"

#include "ems_boiler.h"
#include "ems_frame.h"

namespace ems_driver {

namespace {

// One byte plus the break: a poll from the master, or a device's ack.
constexpr size_t kPollLength = 2;
// Shortest telegram (src, dest, type, offset, CRC) plus the break.
constexpr size_t kMinTelegramChunk = 6;
// EMS-ESP's EMS_MAXBUFFERSIZE: 32-byte telegram plus the break.
constexpr size_t kMaxBufferSize = 33;

}  // namespace

void EmsBoiler::on_break(const uint8_t *bytes, size_t length, uint32_t now_ms)
{
    if (length == kPollLength) {
        polls_++;
        return;
    }
    if (length < kMinTelegramChunk || length > kMaxBufferSize) {
        errors_++;
        return;
    }

    // length - 1: the break byte is not part of the telegram. Without it the
    // CRC would be computed over one byte too many and always fail.
    ems::Frame frame;
    if (!ems::decode(bytes, length - 1, frame)) {
        errors_++;
        return;
    }
    telegrams_++;

    if (ems_boiler::apply(frame, now_ms, state_)) {
        publish(state_);
    }
}

Counters EmsBoiler::counters() const
{
    // Three separate loads: the set may be off by one telegram between them,
    // which is fine for statistics.
    return Counters{telegrams_.load(), polls_.load(), errors_.load()};
}

}  // namespace ems_driver
