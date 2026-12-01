# BLE GATT protocol

[Back to README](../README.md)

The firmware provides a bidirectional UART bridge over BLE, without Bluetooth Classic.
The BLE RX characteristic accepts correction bytes for the receiver. The BLE TX characteristic provides only receiver UART bytes.
Status output uses the serial console and [OLED](display.md).

The device name is `GNSS-RTK-Rover-XXXX`, using the last four uppercase hex digits of the Bluetooth MAC address.
The suffix is stable across restarts. It distinguishes nearby rovers, but four hex digits do not guarantee global uniqueness.

## Service and characteristics

Service UUID: `6e400001-b5a3-f393-e0a9-e50e24dcca9e` (Nordic-UART-style UUIDs).

| Characteristic | UUID | Properties |
| --- | --- | --- |
| RX, client to receiver | `6e400002-b5a3-f393-e0a9-e50e24dcca9e` | Write, write without response |
| TX, receiver to client | `6e400003-b5a3-f393-e0a9-e50e24dcca9e` | Notifications, read |

Each RX write payload is forwarded unchanged to GNSS UART.
Payloads are opaque binary, not UTF-8 or NMEA. The firmware does not validate RTCM framing.

## Notification stream

Receiver UART bytes use chunks of up to the ATT MTU minus 3 bytes for the ATT header.
The ATT MTU is 23 bytes until the central does an MTU exchange, so the default chunk is 20 bytes.
The NimBLE stack offers an MTU of 256 bytes (`CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU`). The negotiated MTU is the lower value of the two devices.
iOS usually negotiates 185 bytes or more.

The firmware limits a chunk to 20–244 bytes.
A 244-byte chunk with its ATT and L2CAP headers fits in one NimBLE ACL buffer.
It fills one 251-byte LE data packet only when the link negotiates LE Data Length Extension.
Without it, the link layer sends the chunk in more than one packet.
The NimBLE host task reports the negotiated MTU after the exchange. The main loop then uses the new chunk size.

A disconnect sets the MTU back to 23 bytes. A smaller MTU report also decreases the chunk size.
Before each notification, the bridge compares the chunk with the latest reported MTU.
If the chunk is too long, the bridge does not send it, because NimBLE would truncate it.
This check prevents truncation after a disconnect or a smaller MTU report, with the limit below.
The bridge then sends the waiting bytes in order, in chunks of the new size.
It reads no UART bytes until less than one chunk of bytes waits.

Known limit: the check and the send are not one atomic operation.
A peer can send a second, smaller MTU exchange between the check and the send. NimBLE then truncates the chunk, and the bytes after the new limit are lost.
The Bluetooth Core Specification allows a client only one MTU exchange request for each connection (Vol 3, Part F, 3.4.2). Thus, only a non-compliant peer can cause this loss.

Full chunks send with at least five milliseconds between notification attempts.
After each UART drain, a partial chunk sends if at least 20 ms have elapsed since the previous notification attempt.

With a negotiated MTU of 185 bytes or more, BLE adds little delay to one receiver epoch.
The expected GGA-to-GST delay on the phone is at most the UART transfer time of the same bytes plus 30 ms.
The UART transfer time is the number of bytes from the start of GGA to the end of GST × 10 bits ÷ 115200 baud.
For one LC29H(DA) epoch, this is approximately 140–155 ms. A shorter delay needs a higher receiver baud rate.
With the default 20-byte chunks, one epoch of approximately 1.8 KB needs 0.5 s or more.

Concatenate notifications to reconstruct the stream, including original CR/LF sentence endings.
A notification can contain part of a sentence or cross a sentence boundary.
Reads return the latest chunk, not a complete sentence or history. No diagnostic status text is inserted into this stream.

If BLE rejects a chunk, the bridge retains it and pauses UART reads until BLE accepts it.
A 4096-byte UART receive buffer absorbs receiver bursts during these pauses.
Sustained congestion can still overflow that buffer. Disconnecting clears the pending BLE chunk.

## Limits

Use the configuration for [LC29H(DA)](receivers.md#lc29hda) or [ZED-F9P](receivers.md#zed-f9p).
The bridge does not filter binary output or change talker IDs.
It does not replay bytes received while disconnected or guarantee notification delivery.
Batching reduces notification overhead. See [validation status](troubleshooting.md#validation-status) for live test results and remaining checks.
