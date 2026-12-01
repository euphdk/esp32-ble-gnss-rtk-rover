#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

class BleUartBatch {
 public:
  // A notification carries the ATT MTU minus the 3-byte ATT header.
  // The ATT MTU is 23 bytes until the central negotiates a larger value.
  static constexpr uint16_t kDefaultAttMtu = 23;
  static constexpr size_t kDefaultPayloadSize = kDefaultAttMtu - 3;
  // 244 bytes, the 3-byte ATT header, and the 4-byte L2CAP header fill one
  // 251-byte LE data PDU (Data Length Extension) and one 255-byte NimBLE ACL buffer.
  static constexpr size_t kMaxPayloadSize = 244;

  // Clamps the notification payload to [kDefaultPayloadSize, kMaxPayloadSize].
  // Pending bytes stay in the batch. flush() sends them in order at the new size.
  void setAttMtu(uint16_t mtu) {
    const size_t payload = mtu > 3 ? mtu - 3U : 0;
    if (payload < kDefaultPayloadSize) {
      payloadSize_ = kDefaultPayloadSize;
    } else if (payload > kMaxPayloadSize) {
      payloadSize_ = kMaxPayloadSize;
    } else {
      payloadSize_ = payload;
    }
  }

  template <typename Sender>
  bool append(uint8_t byte, Sender& send) {
    if (full() && !flush(send)) return false;
    bytes_[size_++] = byte;
    if (full()) flush(send);
    return true;
  }

  // Sends at most one notification of up to the payload size from the start of the batch.
  template <typename Sender>
  bool flush(Sender& send) {
    if (size_ == 0) return true;
    const size_t length = size_ < payloadSize_ ? size_ : payloadSize_;
    if (!send(bytes_, length)) return false;
    size_ -= length;
    memmove(bytes_, bytes_ + length, size_);
    return true;
  }

  bool full() const { return size_ >= payloadSize_; }

  void clear() { size_ = 0; }

 private:
  uint8_t bytes_[kMaxPayloadSize];
  size_t size_ = 0;
  size_t payloadSize_ = kDefaultPayloadSize;
};
