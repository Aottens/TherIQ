// SPDX-License-Identifier: GPL-3.0-or-later
//
// EMS driver, the ESP-IDF part: UART1 receive task, listen-only (TQ-14).
// See ems_uart.h for how breaks and events fit together.
//
// Receive path derived from EMS-ESP (GPL-3.0-or-later),
// https://github.com/emsesp/EMS-ESP32, tag v3.9.1, file
// src/uart/emsuart_esp32.cpp: EMSuart::start() and EMSuart::uart_event_task().
// Copyright 2020-2026 emsesp.org. Changed: the transmit side is left out
// entirely (TX is held high as a plain GPIO), and the task runs at a lower
// priority, see below.

#include "ems_uart.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_err.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

namespace ems_driver {

namespace {

const char *TAG = "ems";

constexpr uart_port_t kUart = UART_NUM_1;
constexpr int kBaud = 9600;

// The receive ring buffer must be larger than the hardware FIFO (the driver
// refuses otherwise). FIFO + 1 = 129 bytes on the C6: at 9600 baud a byte
// takes ~1.04 ms, so that is over 100 ms of bus traffic, and an EMS telegram
// is at most 33 bytes including the break.
constexpr int kRxBufferSize = UART_HW_FIFO_LEN(kUart) + 1;
// Room for the events one telegram can cause: a UART_DATA per byte, the
// break, and an overflow.
constexpr int kEventQueueLength = UART_HW_FIFO_LEN(kUart) + 3;

// Priority 10 of configMAX_PRIORITIES (25): above this application's other
// tasks, well below Wi-Fi. EMS-ESP runs its UART task at
// configMAX_PRIORITIES - 1, above everything. We do not need that: the ring
// buffer above holds over 100 ms of bus, so the task may be kept waiting by
// Wi-Fi or the network stack for a while without losing a byte, and they in
// turn are never held up by a burst of EMS traffic.
constexpr UBaseType_t kTaskPriority = 10;
constexpr uint32_t kTaskStack = 3072;

// If the event count and the bytes in the buffer ever disagree, the read must
// not wait forever for bytes that will not come.
constexpr TickType_t kReadTimeout = pdMS_TO_TICKS(10);

QueueHandle_t s_queue = nullptr;

void uart_task(void *arg)
{
    EmsBoiler &boiler = *static_cast<EmsBoiler *>(arg);
    // Static: off the task stack, and only this task uses it.
    static uint8_t buf[kRxBufferSize];
    size_t length = 0;  // bytes received since the previous break

    uart_event_t event;
    for (;;) {
        // Sleeps until the UART driver posts an event; no CPU while waiting.
        if (xQueueReceive(s_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        switch (event.type) {
        case UART_DATA:
            length += event.size;
            break;
        case UART_BREAK: {
            const int n = uart_read_bytes(kUart, buf, std::min(length, sizeof buf), kReadTimeout);
            if (n > 0) {
                const auto now_ms = static_cast<uint32_t>(esp_timer_get_time() / 1000);
                boiler.on_break(buf, static_cast<size_t>(n), now_ms);
            }
            length = 0;
            break;
        }
        case UART_BUFFER_FULL:
        case UART_FIFO_OVF:
            // Bytes were lost, so the bytes in the buffer no longer form a
            // telegram: drop them and start over at the next break.
            ESP_LOGW(TAG, "UART %s, input flushed", event.type == UART_FIFO_OVF ? "FIFO overflow" : "buffer full");
            uart_flush_input(kUart);
            length = 0;
            break;
        default:
            break;
        }
    }
}

}  // namespace

void start_uart(EmsBoiler &boiler, int rx_gpio, int tx_gpio)
{
    const auto rx = static_cast<gpio_num_t>(rx_gpio);
    const auto tx = static_cast<gpio_num_t>(tx_gpio);

    uart_config_t config = {};
    config.baud_rate = kBaud;
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    config.rx_flow_ctrl_thresh = 0;
    config.source_clk = UART_SCLK_DEFAULT;
    ESP_ERROR_CHECK(uart_param_config(kUart, &config));

    // Since IDF 5, uart_set_pin() no longer switches the RX pad to its GPIO
    // function; resetting the pin first does (as EMS-ESP does).
    ESP_ERROR_CHECK(gpio_reset_pin(rx));
    // TX: UART_PIN_NO_CHANGE, so the UART's transmitter is not connected to
    // any pin. Only RX is routed to the UART.
    ESP_ERROR_CHECK(uart_set_pin(kUart, UART_PIN_NO_CHANGE, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    // Keeps RX high (= idle) when the interface board is not connected.
    ESP_ERROR_CHECK(gpio_pullup_en(rx));

    // Listen-only TX. The interface board's TX input drives the bus: low is a
    // 0 bit or a break. Left floating it could pick up noise and pull the bus
    // low; driven by the UART, a wrong call could send. So TX is a plain GPIO
    // output, held high, which is the UART idle level: the board sees "nothing
    // to send", and no code path in this file can change that. The level is
    // set before the pin becomes an output, so it never starts low.
    ESP_ERROR_CHECK(gpio_reset_pin(tx));
    ESP_ERROR_CHECK(gpio_set_level(tx, 1));
    ESP_ERROR_CHECK(gpio_set_direction(tx, GPIO_MODE_OUTPUT));

    // tx_buffer_size 0: no transmit buffer; nothing here ever calls a
    // uart_write function.
    ESP_ERROR_CHECK(uart_driver_install(kUart, kRxBufferSize, 0, kEventQueueLength, &s_queue, 0));
    // A UART_DATA event per byte, so the count is complete before the break.
    ESP_ERROR_CHECK(uart_set_rx_full_threshold(kUart, 1));
    // No receive timeout: a telegram ends at the break, not after a pause.
    ESP_ERROR_CHECK(uart_set_rx_timeout(kUart, 0));

    ESP_LOGI(TAG, "EMS listen-only on UART1, RX GPIO%d, TX GPIO%d held high", rx_gpio, tx_gpio);

    // xTaskCreate returns pdPASS, not an esp_err_t; out of memory at boot is
    // as fatal as a failed UART setup.
    if (xTaskCreate(uart_task, "ems_uart", kTaskStack, &boiler, kTaskPriority, nullptr) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create the EMS UART task");
        abort();
    }
}

}  // namespace ems_driver
