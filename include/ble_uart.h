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
  // 244 bytes, the 3-byte ATT header, and the 4-byte L2CAP header fit one 255-byte NimBLE ACL
  // buffer. They fill one 251-byte LE data PDU when the link negotiates Data Length Extension.
  static constexpr size_t kMaxPayloadSize = 244;

  // Returns the notification payload for an ATT MTU, clamped to [kDefaultPayloadSize, kMaxPayloadSize].
  static size_t payloadSizeForMtu(uint16_t mtu) {
    const size_t payload = mtu > 3 ? mtu - 3U : 0;
    if (payload < kDefaultPayloadSize) return kDefaultPayloadSize;
    if (payload > kMaxPayloadSize) return kMaxPayloadSize;
    return payload;
  }

  // Pending bytes stay in the batch. flush() sends them in order at the new size.
  void setAttMtu(uint16_t mtu) { payloadSize_ = payloadSizeForMtu(mtu); }

  // Returns true when the batch can take one more byte. A full batch tries one flush first.
  // After a payload decrease, the batch can stay full after a successful flush.
  template <typename Sender>
  bool readyForByte(Sender& send) {
    if (!full()) return true;
    return flush(send) && !full();
  }

  template <typename Sender>
  bool append(uint8_t byte, Sender& send) {
    if (!readyForByte(send)) return false;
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
