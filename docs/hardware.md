# Hardware and wiring

[Back to README](../README.md)

The default target is the XIAO ESP32-C6 with an LC29H(DA) receiver and a [128×64 I2C OLED](display.md).
It uses the Seeed Studio Grove Base for XIAO with embedded battery management.
The project also supports an ESP32-C3 SuperMini, an [ESP32-C3 board with a built-in 0.42-inch OLED](#esp32-c3-with-built-in-042-inch-oled), an ESP32-S3 N16R8, and a u-blox ZED-F9P.
All targets use BLE, without Bluetooth Classic. USB serial carries diagnostic output.

## Receiver boards

### LC29H(DA)

The supplied photo shows a carrier with a seven-pin header and a small coaxial connector.

![LC29H(DA) receiver board and header labels](images/71UH+POQd1L._AC_SL1500_.jpg)

The header labels are `V`, `G`, `T1`, `R1`, `R2`, `T2`, and `P`.
The photo alone does not establish their functions, voltage ratings, or UART routing.
Confirm these details with the carrier supplier or schematic before connection.

### ZED-F9P

The supplied photo shows a ZED-F9P-01B-01 module on a board marked `URTK1.2`.

![ZED-F9P receiver board and connector labels](images/IMG_0169.jpg)

Use the white six-pin connector labeled `GND`, `NC`, `NC`, `TX1`, `RX1`, and `5V`.
These labels identify the receiver's UART1 connection. The side header also exposes `TX2` and `RX2` for UART2.
This setup does not use UART2.

## Wiring

Disconnect power before connecting wires. Identify each contact by its board label, not by cable color.
Connect TX to RX in each direction. The firmware uses ESP32 hardware UART1.
ESP32 UART numbering is independent of the receiver's UART numbering.

### XIAO ESP32-C6 with Grove Base

Use the base's labeled **Serial** port for GNSS and either labeled **I2C** port for the OLED.
Both I2C ports share the same bus. XIAO `D` labels are not ESP32 GPIO numbers.

| Grove port | Contact | XIAO label | ESP32-C6 GPIO | Connection |
| --- | --- | --- | --- | --- |
| Serial | 1 (RX) | D7 | GPIO17 | Receiver TX |
| Serial | 2 (TX) | D6 | GPIO16 | Receiver command/RTCM RX |
| Serial | 3 (VCC) | 3V3 | — | LC29H carrier `V` |
| Serial | 4 (GND) | GND | — | Receiver ground |
| I2C | 1 (SCL) | D5 | GPIO23 | OLED SCL |
| I2C | 2 (SDA) | D4 | GPIO22 | OLED SDA |
| I2C | 3 (VCC) | 3V3 | — | OLED VCC |
| I2C | 4 (GND) | GND | — | OLED GND |

Confirm contact numbering against the base schematic and connector labels before making a cable.
Use 3.3 V UART logic and OLED pull-ups to 3.3 V.
The firmware routes hardware UART1 to these pins. USB carries diagnostics and does not use the Serial Grove port.

The user confirmed that the LC29H carrier works from 3.3 V.
The Serial Grove port can therefore carry its power, ground, and both UART signals.
Check the combined XIAO, receiver, antenna, and OLED load against the base's current rating.
For the ZED-F9P carrier, leave the Serial VCC contact disconnected and follow the power checks below.
See [XIAO battery power](battery-power.md#xiao-esp32-c6-with-grove-base).

Use `xiao-esp32-c6-lc29h-da-oled` for the LC29H(DA) and OLED.
The [development guide](development.md) lists the other C6 profiles. Hardware operation still requires validation.

Sources: [XIAO C6 pin map](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#pin-map)
and [Grove Base documentation and schematics](https://wiki.seeedstudio.com/Grove-Shield-for-Seeeduino-XIAO-embedded-battery-management-chip/).

### ESP32-C3 with built-in 0.42-inch OLED

Use `esp32-c3-042-lc29h-da-oled` for this board and the LC29H(DA).
The board is 24.8 × 20.45 mm, with a USB-C connector, 4 MB flash, a 72×40 OLED, and `BO0` and `RST` buttons.

| Board label | ESP32-C3 GPIO | Connection |
| --- | --- | --- |
| `V3` | — | LC29H carrier `V` (3.3 V) |
| `GD` | — | Receiver ground |
| `RX` | GPIO20 | Receiver TX |
| `TX` | GPIO21 | Receiver command/RTCM RX |
| `5` | GPIO5 | Built-in OLED SDA. Do not connect. |
| `6` | GPIO6 | Built-in OLED SCL. Do not connect. |

The OLED needs no wiring.
The seller's pinout shows `I2C SDA` at GPIO8 and `I2C SCL` at GPIO9. These are the default Arduino I2C pins, not the OLED pins.
GPIO8 also controls the blue LED, and GPIO9 is the BOOT button.

The GNSS pins are different from the C3 SuperMini pins (GPIO4 and GPIO5), because the OLED uses GPIO5.
GPIO20 and GPIO21 are also the pins of the ESP32-C3 UART0. The ESP32-C3 boot ROM can send its boot messages on GPIO21 to the receiver.
The XIAO ESP32-C6 target also uses the UART0 pins of its chip for the receiver.
The firmware console uses USB, not UART0.

The current rating of the board's 3.3 V regulator is not known.
Check it against the total load of the ESP32-C3, OLED, receiver, and antenna before you supply the receiver from `V3`.
Upload, the OLED output, the receiver UART in both directions, and RTK FIX with SW Maps corrections are confirmed on this board.
See the [validation status](troubleshooting.md#validation-status).

Sources: the seller's pinout and parameters, and the
[Zephyr board definition for an equivalent board](https://docs.zephyrproject.org/latest/boards/01space/esp32c3_042_oled/doc/index.html) for the OLED pins.

### LC29H(DA)

Confirm which carrier contacts provide receiver TX and receiver RX before connecting them.
The selected receiver UART must accept commands and RTCM and output NMEA at 115200 baud.

| Receiver signal | ESP32-C3 SuperMini | ESP32-S3 |
| --- | --- | --- |
| TX | GPIO4 (GNSS RX) | GPIO16 (GNSS RX) |
| RX | GPIO5 (GNSS TX) | GPIO17 (GNSS TX) |
| G (ground) | GND | GND |

Use 3.3 V UART logic. The carrier header's `V` contact is its power input.
The user confirmed operation from 3.3 V at `V`. The carrier also accepts 5 V.
Its full input voltage range is not confirmed. Do not apply raw cell voltage without checking that range.
Connect a suitable GNSS antenna after confirming the carrier's antenna and active-antenna requirements with the supplier.
The photo does not establish the functions of the other header contacts. Leave them unconnected unless their functions are confirmed.

The ESP32 TX connection must reach the receiver's command RX input, not a different UART input.
Incorrect wiring can allow position output while preventing configuration and corrections from reaching the receiver.
Check any carrier USB/UART switches as well.

### ZED-F9P

| White six-pin connector | ESP32-C3 (`esp32-c3`) | ESP32-S3 (`esp32-s3`) |
| --- | --- | --- |
| TX1 | GPIO4 (GNSS RX) | GPIO16 (GNSS RX) |
| RX1 | GPIO5 (GNSS TX) | GPIO17 (GNSS TX) |
| GND | GND | GND |
| NC, NC | No connection | No connection |

The UART pin pair comes from the selected [PlatformIO environment](development.md).

## ZED-F9P power and antenna

- UART signals must use 3.3 V logic. Never connect 5 V to an ESP32 GPIO or a receiver UART pin.
- The connector's `5V` label refers to board power, not UART voltage. The bare ZED-F9P module requires a regulated supply below 5 V.
- Confirm the carrier board's input rating with the seller before supplying power through its `5V` pin.
- Alternatively, power the receiver board through its USB-C connector with an appropriate USB supply.
- Connect the ESP32 and receiver grounds even when each board has a separate supply.
- Do not connect multiple receiver power inputs together without confirming the board's power-path design.
- Connect a suitable multiband GNSS antenna to the board's antenna input. Confirm active-antenna voltage and current requirements with the board supplier.

The photo shows an SMA antenna connector at the bottom and a small coaxial connector labeled `J4`.
Their routing and antenna-bias circuitry require the carrier schematic. Do not assume both connectors support simultaneous use.

The ZED-F9P carrier has its own 3.3 V regulator. Its input must exceed 3.3 V by enough to account for regulator dropout.
Its exact input voltage range is unknown. Do not connect its power input to an external 3.3 V regulator output.

See the separate [battery power plan](battery-power.md) and [receiver configuration](receivers.md).
