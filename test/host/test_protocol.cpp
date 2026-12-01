#include <assert.h>
#include <stdint.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "ble_uart.h"
#include "ble_name.h"
#include "nmea.h"
#include "rtcm.h"

struct ZeroWriter {
  size_t write(const uint8_t*, size_t) { return 0; }
};

struct ShortWriter {
  std::vector<uint8_t> output;
  size_t write(const uint8_t* data, size_t length) {
    const size_t count = std::min<size_t>(length, 3);
    output.insert(output.end(), data, data + count);
    return count;
  }
};

// Fake BLE notifier for one connected peer with a live ATT MTU (23..517).
// Like notifyNmea() in main.cpp, it rejects a chunk that is longer than the live MTU minus 3 bytes.
// Like the real stack, it can also reject any notification.
struct FakeNotifier {
  size_t attMtu = BleUartBatch::kDefaultAttMtu;
  bool accept = true;
  std::string output;
  std::vector<size_t> sizes;
  bool operator()(const uint8_t* data, size_t length) {
    assert(length > 0);
    if (length + 3 > attMtu || !accept) return false;
    output.append(reinterpret_cast<const char*>(data), length);
    sizes.push_back(length);
    return true;
  }
};

// Fake for notifyNmea() with its clock: at most one accepted attempt each 5 ms,
// and the live-MTU check.
struct PacedNotifier {
  size_t attMtu = BleUartBatch::kDefaultAttMtu;
  uint32_t nowMs = 100;
  uint32_t lastNotifyMs = 0;
  std::string output;
  bool operator()(const uint8_t* data, size_t length) {
    assert(length > 0);
    if (nowMs - lastNotifyMs < 5 || length + 3 > attMtu) return false;
    lastNotifyMs = nowMs;
    output.append(reinterpret_cast<const char*>(data), length);
    return true;
  }
};

// One loop() pass from main.cpp: apply the MTU, read UART bytes behind the readyForByte() guard,
// ignore the append() result, and flush a partial batch after 20 ms.
void loopPass(BleUartBatch& batch, PacedNotifier& notifier, const std::string& uart, size_t& next) {
  batch.setAttMtu(static_cast<uint16_t>(notifier.attMtu));
  while (next < uart.size()) {
    if (!batch.readyForByte(notifier)) break;
    batch.append(static_cast<uint8_t>(uart[next++]), notifier);
  }
  if (notifier.nowMs - notifier.lastNotifyMs >= 20) batch.flush(notifier);
}

std::string patternStream(size_t length) {
  std::string stream;
  for (size_t i = 0; i < length; ++i) stream += static_cast<char>('!' + i % 90);
  return stream;
}

size_t firstNotificationSize(uint16_t mtu) {
  BleUartBatch batch;
  batch.setAttMtu(mtu);
  FakeNotifier notifier;
  notifier.attMtu = 517;
  const std::string stream = patternStream(BleUartBatch::kMaxPayloadSize + 1);
  for (char byte : stream) batch.append(static_cast<uint8_t>(byte), notifier);
  assert(!notifier.sizes.empty());
  return notifier.sizes.front();
}

void testNegotiatedMtu() {
  // An LC29H(DA) epoch is approximately 1.8 KB.
  const std::string epoch = patternStream(1800);

  BleUartBatch batch;
  FakeNotifier notifier;
  notifier.attMtu = 185;
  batch.setAttMtu(185);
  for (char byte : epoch) assert(batch.append(static_cast<uint8_t>(byte), notifier));
  assert(batch.flush(notifier));
  assert(notifier.output == epoch);
  assert(notifier.sizes.size() == (epoch.size() + 181) / 182);
  for (size_t i = 0; i + 1 < notifier.sizes.size(); ++i) assert(notifier.sizes[i] == 182);
  assert(notifier.sizes.back() == epoch.size() % 182);

  // Without an MTU exchange, the batch keeps 20-byte notifications.
  BleUartBatch defaultBatch;
  FakeNotifier defaultNotifier;
  for (char byte : epoch) assert(defaultBatch.append(static_cast<uint8_t>(byte), defaultNotifier));
  assert(defaultBatch.flush(defaultNotifier));
  assert(defaultNotifier.output == epoch);
  assert(defaultNotifier.sizes.size() == epoch.size() / BleUartBatch::kDefaultPayloadSize);
  for (size_t size : defaultNotifier.sizes) assert(size == BleUartBatch::kDefaultPayloadSize);

  // The batch and notifyNmea() in main.cpp use the same clamp for a reported MTU.
  const std::vector<std::pair<uint16_t, size_t>> clamps = {
      {0, BleUartBatch::kDefaultPayloadSize},   {3, BleUartBatch::kDefaultPayloadSize},
      {22, BleUartBatch::kDefaultPayloadSize},  {23, BleUartBatch::kDefaultPayloadSize},
      {24, 21},                                 {185, 182},
      {247, BleUartBatch::kMaxPayloadSize},     {256, BleUartBatch::kMaxPayloadSize},
      {517, BleUartBatch::kMaxPayloadSize},     {UINT16_MAX, BleUartBatch::kMaxPayloadSize}};
  for (const auto& clamp : clamps) {
    assert(BleUartBatch::payloadSizeForMtu(clamp.first) == clamp.second);
    assert(firstNotificationSize(clamp.first) == clamp.second);
  }
}

void testRejectedChunkAtNegotiatedMtu() {
  BleUartBatch batch;
  FakeNotifier notifier;
  notifier.attMtu = 247;
  batch.setAttMtu(247);
  const std::string stream = patternStream(BleUartBatch::kMaxPayloadSize + 10);
  notifier.accept = false;
  for (size_t i = 0; i < BleUartBatch::kMaxPayloadSize; ++i) {
    assert(batch.append(static_cast<uint8_t>(stream[i]), notifier));
  }
  assert(batch.full());
  assert(!batch.flush(notifier));
  assert(!batch.append(static_cast<uint8_t>(stream[BleUartBatch::kMaxPayloadSize]), notifier));
  assert(notifier.output.empty());
  notifier.accept = true;
  assert(batch.flush(notifier));
  assert(notifier.sizes == std::vector<size_t>({BleUartBatch::kMaxPayloadSize}));
  for (size_t i = BleUartBatch::kMaxPayloadSize; i < stream.size(); ++i) {
    assert(batch.append(static_cast<uint8_t>(stream[i]), notifier));
  }
  assert(batch.flush(notifier));
  assert(notifier.output == stream);
}

void testPayloadChangeWithPendingBytes() {
  const std::string stream = patternStream(600);
  size_t next = 0;
  auto feed = [&](BleUartBatch& batch, FakeNotifier& notifier, size_t count) {
    for (size_t end = next + count; next < end; ++next) {
      assert(batch.append(static_cast<uint8_t>(stream[next]), notifier));
    }
  };

  // A larger MTU while a rejected 20-byte chunk is pending: the pending bytes go first.
  BleUartBatch batch;
  FakeNotifier notifier;
  notifier.accept = false;
  feed(batch, notifier, BleUartBatch::kDefaultPayloadSize);
  assert(batch.full());
  notifier.attMtu = 185;
  batch.setAttMtu(185);
  assert(!batch.full());
  notifier.accept = true;
  feed(batch, notifier, 200);
  assert(notifier.sizes == std::vector<size_t>({182}));

  // A smaller MTU while more bytes are pending than one notification holds:
  // flush() sends the bytes in order, one notification of the new size each time.
  feed(batch, notifier, 100);
  notifier.attMtu = BleUartBatch::kDefaultAttMtu;
  batch.setAttMtu(BleUartBatch::kDefaultAttMtu);
  assert(batch.full());
  notifier.accept = false;
  assert(!batch.flush(notifier));
  notifier.accept = true;
  while (batch.full()) assert(batch.flush(notifier));
  feed(batch, notifier, 50);
  assert(batch.flush(notifier));
  assert(batch.flush(notifier));
  assert(notifier.output == stream.substr(0, next));
  for (size_t i = 1; i < notifier.sizes.size(); ++i) {
    assert(notifier.sizes[i] <= BleUartBatch::kDefaultPayloadSize);
  }
}

// Regression: after a payload decrease, a successful flush can leave the batch full.
// The loop must not read a UART byte then, because the next send is inside the 5 ms pacing window.
void testPacedLoopAfterPayloadDecrease() {
  const std::string uart = patternStream(400);
  size_t next = 0;
  BleUartBatch batch;
  PacedNotifier notifier;
  notifier.attMtu = 185;

  // One 182-byte chunk sends. The pacing rejects the next one, so 182 bytes wait.
  loopPass(batch, notifier, uart, next);
  assert(notifier.output == uart.substr(0, 182));
  assert(next == 364);
  assert(batch.full());

  // The MTU decreases with more than one payload of bytes pending.
  notifier.attMtu = BleUartBatch::kDefaultAttMtu;
  notifier.nowMs += 5;
  batch.setAttMtu(BleUartBatch::kDefaultAttMtu);
  assert(batch.flush(notifier));
  assert(batch.full());

  // Run loop() once each millisecond. 400 bytes need less than 100 ms at 20 bytes each 5 ms.
  for (int pass = 0; pass < 1000; ++pass) {
    ++notifier.nowMs;
    loopPass(batch, notifier, uart, next);
  }
  assert(next == uart.size());
  assert(notifier.output == uart);
}

// Checks the batch when the sender rejects an oversize chunk after an MTU decrease: the batch
// keeps the chunk and sends the same bytes in order at the smaller size after setAttMtu().
// FakeNotifier models the live-MTU guard in notifyNmea(). That guard in main.cpp has no host test.
void testBatchKeepsRejectedOversizeChunk() {
  const std::string stream = patternStream(182 + 50);
  BleUartBatch batch;
  FakeNotifier notifier;
  notifier.attMtu = 185;
  batch.setAttMtu(185);
  notifier.accept = false;
  for (size_t i = 0; i < 182; ++i) assert(batch.append(static_cast<uint8_t>(stream[i]), notifier));
  assert(batch.full());

  // The live MTU is 23 before the batch gets the new value.
  notifier.attMtu = BleUartBatch::kDefaultAttMtu;
  notifier.accept = true;
  assert(!batch.flush(notifier));
  assert(!batch.append(static_cast<uint8_t>(stream[182]), notifier));
  assert(notifier.output.empty());

  batch.setAttMtu(BleUartBatch::kDefaultAttMtu);
  // While more than one payload waits, append() refuses bytes. The loop flushes first.
  assert(!batch.append(static_cast<uint8_t>(stream[182]), notifier));
  while (batch.full()) assert(batch.flush(notifier));
  for (size_t i = 182; i < stream.size(); ++i) {
    assert(batch.append(static_cast<uint8_t>(stream[i]), notifier));
  }
  assert(batch.flush(notifier));
  assert(notifier.output == stream);
  for (size_t size : notifier.sizes) assert(size <= BleUartBatch::kDefaultPayloadSize);
}

int main() {
  char deviceName[kBleDeviceNameSize];
  const uint8_t mac[] = {0xd8, 0x3b, 0xda, 0xe3, 0xa1, 0xb2};
  formatBleDeviceName(deviceName, sizeof(deviceName), mac);
  assert(std::string(deviceName) == "GNSS-RTK-Rover-A1B2");
  const uint8_t leadingZeros[] = {0xd8, 0x3b, 0xda, 0xe3, 0x00, 0x0a};
  formatBleDeviceName(deviceName, sizeof(deviceName), leadingZeros);
  assert(std::string(deviceName) == "GNSS-RTK-Rover-000A");

  BleUartBatch batch;
  std::string bleOutput;
  std::vector<size_t> notificationSizes;
  auto notify = [&](const uint8_t* data, size_t length) {
    assert(length > 0 && length <= BleUartBatch::kDefaultPayloadSize);
    bleOutput.append(reinterpret_cast<const char*>(data), length);
    notificationSizes.push_back(length);
    return true;
  };
  batch.flush(notify);
  assert(notificationSizes.empty());
  // Put CR and LF on opposite sides of a notification boundary.
  const std::string stream = std::string(19, 'X') + "\r\n$GNRMC,test\r\n";
  for (char byte : stream) batch.append(static_cast<uint8_t>(byte), notify);
  assert(notificationSizes == std::vector<size_t>({20}));
  batch.flush(notify);
  assert(bleOutput == stream);
  assert(notificationSizes == std::vector<size_t>({20, stream.size() - 20}));
  batch.flush(notify);
  assert(notificationSizes.size() == 2);
  for (size_t i = 0; i < 40; ++i) batch.append('A', notify);
  batch.flush(notify);
  assert(notificationSizes == std::vector<size_t>({20, stream.size() - 20, 20, 20}));
  assert(bleOutput == stream + std::string(40, 'A'));
  batch.append('X', notify);
  batch.clear();
  batch.append('Y', notify);
  batch.flush(notify);
  assert(bleOutput == stream + std::string(40, 'A') + 'Y');

  BleUartBatch congested;
  bool ready = false;
  std::string delivered;
  auto retryNotify = [&](const uint8_t* data, size_t length) {
    if (!ready) return false;
    delivered.append(reinterpret_cast<const char*>(data), length);
    return true;
  };
  const std::string gst = "$GNGST,155357.000,3.703,3.644,1.272,86.348,3.637,1.291,6.764*45\r\n";
  for (size_t i = 0; i < BleUartBatch::kDefaultPayloadSize; ++i) {
    assert(congested.append(static_cast<uint8_t>(gst[i]), retryNotify));
  }
  assert(congested.full());
  assert(!congested.flush(retryNotify));
  assert(!congested.append(static_cast<uint8_t>(gst[20]), retryNotify));
  assert(delivered.empty());
  ready = true;
  assert(congested.flush(retryNotify));
  for (size_t i = 20; i < gst.size(); ++i) {
    assert(congested.append(static_cast<uint8_t>(gst[i]), retryNotify));
  }
  ready = false;
  assert(!congested.flush(retryNotify));
  ready = true;
  assert(congested.flush(retryNotify));
  assert(delivered == gst);

  ready = false;
  for (size_t i = 0; i < BleUartBatch::kDefaultPayloadSize; ++i) {
    assert(congested.append('X', retryNotify));
  }
  congested.clear();
  ready = true;
  assert(congested.append('Y', retryNotify));
  assert(congested.flush(retryNotify));
  assert(delivered == gst + 'Y');
  assert(congested.flush(retryNotify));
  assert(delivered == gst + 'Y');

  testNegotiatedMtu();
  testRejectedChunkAtNegotiatedMtu();
  testPayloadChangeWithPendingBytes();
  testPacedLoopAfterPayloadDecrease();
  testBatchKeepsRejectedOversizeChunk();

  const uint8_t binary[] = {0xd3, 0x00, 0x13, 0x00, 0xff, 0x80};
  ShortWriter writer;
  assert(forwardRtcm(binary, sizeof(binary), writer));
  assert(writer.output == std::vector<uint8_t>(binary, binary + sizeof(binary)));
  ZeroWriter zeroWriter;
  assert(!forwardRtcm(binary, sizeof(binary), zeroWriter));

  RtcmBuffer<16> buffer;
  assert(buffer.enqueue(binary, sizeof(binary)));
  const uint8_t tooLarge[17] = {};
  assert(!buffer.enqueue(tooLarge, sizeof(tooLarge)));
  uint8_t drained[4];
  assert(buffer.drain(sizeof(drained), drained) == sizeof(drained));
  assert(std::vector<uint8_t>(drained, drained + sizeof(drained)) ==
         std::vector<uint8_t>(binary, binary + sizeof(drained)));
  uint8_t remaining[16];
  const size_t remainingLength = buffer.drain(sizeof(remaining), remaining);
  assert(remainingLength == sizeof(binary) - sizeof(drained));
  assert(std::vector<uint8_t>(remaining, remaining + remainingLength) ==
         std::vector<uint8_t>(binary + sizeof(drained), binary + sizeof(binary)));
  assert(buffer.drain(sizeof(remaining), remaining) == 0);

  RtcmBuffer<8> wrapped;
  const uint8_t first[] = {0, 1, 2, 3, 4, 5};
  const uint8_t second[] = {6, 7, 8, 9, 10, 11};
  assert(wrapped.enqueue(first, sizeof(first)));
  assert(wrapped.drain(5, remaining) == 5);
  assert(wrapped.enqueue(second, sizeof(second)));
  uint8_t fifo[8];
  const uint8_t expectedFifo[] = {5, 6, 7, 8, 9, 10, 11};
  assert(wrapped.drain(sizeof(fifo), fifo) == sizeof(expectedFifo));
  assert(std::vector<uint8_t>(fifo, fifo + sizeof(expectedFifo)) ==
         std::vector<uint8_t>(expectedFifo, expectedFifo + sizeof(expectedFifo)));

  NmeaStats stats;
  const std::string gga = "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47\r\n";
  for (char byte : gga) consumeNmeaByte(byte, stats);
  assert(stats.sentences == 1);
  assert(stats.ggaSentences == 1);
  assert(stats.fixQuality == 1);
  const std::string nonGga = "$GPRMC,123519,A,,,,,,,230394,,,A*49\n";
  const std::string gngga = "$GNGGA,123519,4807.038,N,01131.000,E,2,08,0.9,545.4,M,46.9,M,,*5A\n";
  for (char byte : gngga) consumeNmeaByte(byte, stats);
  assert(stats.sentences == 2);
  assert(stats.ggaSentences == 2);
  assert(stats.fixQuality == 2);
  for (char byte : nonGga) consumeNmeaByte(byte, stats);
  assert(stats.sentences == 3);
  // 7 prefix chars + 121 X overflow the 127-char limit on the 121st X, so the
  // embedded GGA's '$' arrives right after the overflow point. Discarding keeps
  // the first embedded GGA out (+1 from the second); a lineLength-only reset
  // would parse the first embedded GGA too (+2).
  const std::string oversized = "$GPGGA," + std::string(121, 'X') + gga + gga;
  for (char byte : oversized) consumeNmeaByte(byte, stats);
  assert(stats.ggaSentences == 3);
  assert(stats.sentences == 4);
  const std::string bad = "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*00\n";
  for (char byte : bad) consumeNmeaByte(byte, stats);
  assert(stats.checksumErrors == 1);
}
