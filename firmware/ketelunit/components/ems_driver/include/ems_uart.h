// SPDX-License-Identifier: GPL-3.0-or-later
//
// EMS driver, the ESP-IDF part: the UART that listens to the EMS bus (TQ-14).
// Listen-only: nothing is ever sent on the bus (hard rule 2, ADR-022).
//
// The problem: an EMS telegram has no length byte and no start marker. The
// only thing that says "this telegram is complete" is a break: the line is
// held low for longer than one byte takes. So the receiver must collect bytes
// and know exactly when the break came.
//
// The solution: the ESP32 UART detects a break in hardware. It reports it as
// an interrupt and puts one extra 0x00 byte in the receive FIFO. IDF's UART
// driver turns those interrupts into events (UART_DATA, UART_BREAK, ...) on a
// FreeRTOS queue. Our task blocks on that queue, so it uses no CPU while the
// bus is quiet, and wakes up for each event. With the "rx full" threshold at
// 1 byte, every received byte produces its own UART_DATA event, so the byte
// count is complete before the UART_BREAK event arrives. On the break the task
// reads exactly that many bytes (the telegram plus the 0x00 of the break) and
// hands them to EmsBoiler::on_break().
//
// This file is not part of the host tests: it needs ESP-IDF.

#pragma once

#include "ems_driver.h"

namespace ems_driver {

// Configures UART1 for the EMS bus (9600 baud, 8N1, break detection) on
// `rx_gpio`, holds `tx_gpio` high, and starts the receive task, which feeds
// `boiler`. Call once at start-up; `boiler` must live for the rest of the
// program. Aborts (ESP_ERROR_CHECK) if the UART cannot be set up: that is a
// programming or configuration error, not something to run on without.
void start_uart(EmsBoiler &boiler, int rx_gpio, int tx_gpio);

}  // namespace ems_driver
