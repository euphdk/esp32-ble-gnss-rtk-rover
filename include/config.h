#pragma once

#include <stddef.h>
#include <stdint.h>

#include "gnss_receiver.h"

// UART1 pins come from the PlatformIO environment build flags
// (S3: GPIO16/17, C3: GPIO4/5, C3 0.42 OLED: GPIO20/21, XIAO C6: GPIO17/16).
// Defaults keep the S3 wiring.
#ifndef GNSS_RX_PIN
#define GNSS_RX_PIN 16
#endif

#ifndef GNSS_TX_PIN
#define GNSS_TX_PIN 17
#endif

#define OLED_PANEL_128X64 0
#define OLED_PANEL_72X40 1

#ifndef OLED_PANEL
#define OLED_PANEL OLED_PANEL_128X64
#endif

#if OLED_PANEL != OLED_PANEL_128X64 && OLED_PANEL != OLED_PANEL_72X40
#error "Unsupported OLED_PANEL"
#endif

namespace config {
constexpr int kGnssRxPin = GNSS_RX_PIN;
constexpr int kGnssTxPin = GNSS_TX_PIN;
constexpr uint32_t kConsoleBaud = 115200;
constexpr bool kSerialDebug = true;
constexpr char kDeviceName[] = "GNSS-RTK-Rover";
constexpr char kServiceUuid[] = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
constexpr char kUartRxUuid[] = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
constexpr char kUartTxUuid[] = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";
constexpr size_t kRtcmChunkSize = 200;
constexpr size_t kRtcmBufferSize = 2048;
constexpr uint32_t kCorrectionStaleMs = 10000;
#ifdef ENABLE_OLED
constexpr int kOledSdaPin = OLED_SDA_PIN;
constexpr int kOledSclPin = OLED_SCL_PIN;
constexpr uint8_t kOledAddress = 0x3c;
constexpr bool kOled72x40 = OLED_PANEL == OLED_PANEL_72X40;
static_assert(kOledSdaPin != kGnssRxPin && kOledSdaPin != kGnssTxPin &&
              kOledSclPin != kGnssRxPin && kOledSclPin != kGnssTxPin &&
              kOledSdaPin != kOledSclPin, "OLED and GNSS pins must be separate");
#endif
}
