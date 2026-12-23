#pragma once

#include <stddef.h>
#include <stdint.h>

// 0.42 inch 72x40 panel. It uses columns 28-99 and pages 0-4 of a 128-column SSD1306.
// Source of the offset and the init values: U8g2, csrc/u8x8_d_ssd1306_72x40.c.
namespace panel72x40 {
constexpr uint8_t kWidth = 72;
constexpr uint8_t kHeight = 40;
constexpr uint8_t kPages = kHeight / 8;
constexpr uint8_t kColumnOffset = 28;
// At 100 kHz, the transfer of one page takes longer than the 5 ms driver timeout.
constexpr uint32_t kI2cClockHz = 400000;

// Send after the Adafruit init sequence, which does not support this panel.
constexpr uint8_t kInitCommands[] = {
    0xae,        // Display off
    0x20, 0x02,  // Page addressing mode
    0xad, 0x30,  // Internal current reference
    0xda, 0x12,  // COM pin configuration
    0x81, 0xaf,  // Contrast
    0xd9, 0x22,  // Pre-charge period
    0xdb, 0x20,  // VCOMH deselect level
    0xaf,        // Display on
};

// Sends one frame in SSD1306 page format. Stops at the first failed transfer.
// The next update sends a full frame again.
template <typename Bus>
void sendFrame(Bus& bus, uint8_t address, const uint8_t* frame) {
  for (uint8_t page = 0; page < kPages; ++page) {
    const uint8_t position[] = {
        0x00,  // Command bytes follow
        static_cast<uint8_t>(0xb0 | page),
        static_cast<uint8_t>(0x10 | (kColumnOffset >> 4)),
        static_cast<uint8_t>(kColumnOffset & 0x0f),
    };
    bus.beginTransmission(address);
    const size_t positionLength = bus.write(position, sizeof(position));
    if (bus.endTransmission() != 0 || positionLength != sizeof(position)) return;

    bus.beginTransmission(address);
    const size_t controlLength = bus.write(0x40);  // Display data follows
    const size_t dataLength = bus.write(frame + page * kWidth, kWidth);
    if (bus.endTransmission() != 0 || controlLength != 1 || dataLength != kWidth) return;
  }
}
}
