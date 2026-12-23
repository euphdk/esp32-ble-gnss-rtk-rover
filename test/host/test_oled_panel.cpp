#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <vector>

#include "oled_panel.h"

namespace {
constexpr uint8_t kAddress = 0x3c;

// Models an SSD1306 in page addressing mode behind the ESP32 TwoWire transmit buffer.
class FakeBus {
 public:
  explicit FakeBus(size_t capacity = 128, size_t rejectedTransfer = SIZE_MAX)
      : capacity_(capacity), rejectedTransfer_(rejectedTransfer) {}

  void beginTransmission(uint8_t address) {
    assert(address == kAddress);
    transfer_.clear();
  }

  size_t write(uint8_t byte) {
    if (transfer_.size() >= capacity_) return 0;
    transfer_.push_back(byte);
    return 1;
  }

  size_t write(const uint8_t* data, size_t length) {
    size_t written = 0;
    while (written < length && write(data[written]) == 1) ++written;
    return written;
  }

  uint8_t endTransmission() {
    if (attempts++ == rejectedTransfer_) return 2;
    assert(!transfer_.empty());
    if (transfer_[0] == 0x00) {
      for (size_t i = 1; i < transfer_.size(); ++i) command(transfer_[i]);
    } else {
      assert(transfer_[0] == 0x40);
      for (size_t i = 1; i < transfer_.size(); ++i) {
        assert(column_ < 128);
        ram[page_][column_++] = transfer_[i];
      }
    }
    return 0;
  }

  uint8_t ram[8][128] = {};
  size_t attempts = 0;

 private:
  void command(uint8_t value) {
    if (value >= 0xb0 && value <= 0xb7) {
      page_ = value & 0x07;
    } else if (value <= 0x0f) {
      column_ = (column_ & 0xf0) | value;
    } else {
      assert(value <= 0x17);
      column_ = static_cast<size_t>((value & 0x07) << 4) | (column_ & 0x0f);
    }
  }

  size_t capacity_;
  size_t rejectedTransfer_;
  std::vector<uint8_t> transfer_;
  size_t page_ = 7;
  size_t column_ = 127;
};
}

int main() {
  uint8_t frame[panel72x40::kWidth * panel72x40::kPages];
  for (size_t i = 0; i < sizeof(frame); ++i) frame[i] = static_cast<uint8_t>(i % 255 + 1);

  // Each frame byte reaches the visible window, and no byte lands outside it.
  FakeBus bus;
  for (int repeat = 0; repeat < 2; ++repeat) {
    panel72x40::sendFrame(bus, kAddress, frame);
    for (size_t page = 0; page < 8; ++page) {
      for (size_t column = 0; column < 128; ++column) {
        const bool visible = page < 5 && column >= 28 && column < 100;
        const uint8_t expected = visible ? frame[page * 72 + column - 28] : 0;
        assert(bus.ram[page][column] == expected);
      }
    }
  }

  // One rejected transfer stops the frame at once. The next frame is complete.
  for (size_t rejected = 0; rejected < 10; ++rejected) {
    FakeBus rejecting(128, rejected);
    panel72x40::sendFrame(rejecting, kAddress, frame);
    assert(rejecting.attempts == rejected + 1);
    panel72x40::sendFrame(rejecting, kAddress, frame);
    assert(rejecting.attempts == rejected + 11);
    assert(memcmp(rejecting.ram, bus.ram, sizeof(bus.ram)) == 0);
  }

  // A transmit buffer that is one byte too small makes a short write, which stops the frame.
  FakeBus exact(panel72x40::kWidth + 1);
  panel72x40::sendFrame(exact, kAddress, frame);
  assert(exact.attempts == 10);
  FakeBus small(panel72x40::kWidth);
  panel72x40::sendFrame(small, kAddress, frame);
  assert(small.attempts == 2);
}
