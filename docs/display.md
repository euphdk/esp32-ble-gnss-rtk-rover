# I2C OLED

[Back to README](../README.md)

The default hardware target uses the `xiao-esp32-c6-lc29h-da-oled` environment.
OLED support is disabled in the original environments. Append `-oled` to an environment name to enable it:

```sh
make build ENV=esp32-c3-lc29h-da-oled
make build ENV=esp32-s3-lc29h-da-oled
make build ENV=esp32-c3-oled
make build ENV=esp32-s3-oled
make build ENV=xiao-esp32-c6-lc29h-da-oled
make build ENV=xiao-esp32-c6-oled
make build ENV=esp32-c3-042-lc29h-da-oled
```

Use the same environment for upload and monitor. These environments add the Adafruit SSD1306 and GFX libraries.
`esp32-c3-042-lc29h-da-oled` uses the [built-in 72×40 panel](#built-in-7240-panel). All other OLED environments use a 128×64 panel.

The 128×64 environments use an SSD1306 at I2C address `0x3C`, internal charge pump, and no separate reset wire.
They use the library's default controller initialization and column/page addressing, without a module-specific offset.
The 128×64 configuration does not cover panels with other dimensions or controllers, such as SH1106.
`OLED_PANEL` in `platformio.ini` selects the panel. An unsupported value stops the compilation.

## Wiring

Disconnect power before connection. Use a module that supports 3.3 V power and 3.3 V I2C signals.
Check the module's pin labels and pull-up voltage. Do not use pull-ups to 5 V.

| OLED | ESP32-C3 SuperMini | ESP32-S3 |
| --- | --- | --- |
| VCC | 3V3 | 3V3 |
| GND | GND | GND |
| SDA | GPIO6 | GPIO8 |
| SCL | GPIO7 | GPIO9 |

These pins avoid the configured GNSS UART pins, USB pins, and boot strapping pins on each target.
They assume the board exposes these GPIOs without other peripherals attached. Check your board before connection.
Pin flags are in `platformio.ini`. The I2C address is `kOledAddress` in `include/config.h`.

For the XIAO ESP32-C6, use the Grove Base's labeled I2C port.
Connect SCL to D5/GPIO23, SDA to D4/GPIO22, VCC to the port's 3.3 V supply, and GND to ground.
See the [Grove contact table](hardware.md#xiao-esp32-c6-with-grove-base) before making a cable.

## Built-in 72×40 panel

The [ESP32-C3 board with a 0.42-inch OLED](hardware.md#esp32-c3-with-built-in-042-inch-oled) connects its panel to GPIO5 (SDA) and GPIO6 (SCL), at address `0x3C`.
The panel uses columns 28–99 and pages 0–4 of the controller memory.
The Adafruit library does not support this panel size: it sends each frame from column 0 and uses a different COM pin configuration.
Thus, the firmware uses the library to draw, then sends its own commands and frames. See `include/oled_panel.h`.
The offset and the command values come from the [U8g2 driver for this panel](https://github.com/olikraus/u8g2/blob/master/csrc/u8x8_d_ssd1306_72x40.c).

The panel has space for four rows:

| Row | Contents |
| --- | --- |
| 1 | Fix label in double-size text |
| 2 | `ΔH` accuracy |
| 3 | `ΔV` accuracy |
| 4 | UTC time as `hh:mm:ssZ`, without the date |

Double-size text has space for six characters. Thus, this panel uses shorter labels:

| 128×64 label | 72×40 label |
| --- | --- |
| `RTK FIX` | `FIX` |
| `RTK FIX (!)` | `FIX (!)` |
| `RTK FLOAT` | `FLOAT` |
| `GGA STALE` | `STALE` |
| `OTHER FIX` | `OTHER` |

`FIX` always means GGA quality 4. All other labels, meanings, units, and timeouts are the same as on the 128×64 panel.
`BLE UP` and `BLE DOWN` replace the two accuracy rows for five seconds.

Some boards of this type have a controller that is compatible with SH1106. Zephyr uses column 30 and a display offset of 12 rows for such a board.
The firmware does not support these offsets. A picture that is cut off or moved by some pixels is a sign of this controller.
The user confirmed complete, correctly positioned text on one board of this type with the SSD1306 values.

## Status labels

The display updates about once per second. There is no title row.
This section describes the 128×64 layout.

- Top: GGA fix quality in double-size text, with a smaller stale-correction warning when applicable.
- Middle: receiver UTC date and time in small text, formatted as `yyyy/mm/dd hh:mm:ssZ`.
- Bottom: `ΔH` and `ΔV` together on one line in small text, with adaptive units.

The full date and time fit within the 128-pixel display width. `Z` means UTC, not local time.
The clock uses checksum-valid RMC sentences with valid date and time fields. It also works when RMC reports an invalid position.
Missing time, or no valid RMC date/time update for five seconds, shows `TIME N/A` instead of an old clock value.
RMC's two-digit year maps to 1980–2079. The firmware does not change the receiver's date or apply a local time zone.

Values below one meter use centimeters: one decimal below 10 cm, otherwise whole centimeters.
Values of one meter or more use meters with one decimal. Examples: `92cm`, `2.0cm`, and `1.3m`.
Horizontal accuracy is `sqrt(latitude deviation² + longitude deviation²)` from GST. Vertical accuracy is the GST altitude deviation.
Missing GST, or no valid GST update for five seconds, shows `ΔH N/A` and `ΔV N/A`.

When the observed BLE state changes, a double-size `BLE UP` or `BLE DOWN` replaces the accuracy row for five seconds.
The clock remains visible. The accuracy row then returns. A new state change restarts the five-second overlay.
Booting without a BLE connection does not trigger an overlay.

| Display | Meaning |
| --- | --- |
| `NO GGA` | No checksum-valid GGA with a valid quality field received since boot |
| `GGA STALE` | No valid GGA quality update for at least five seconds |
| `NO FIX` | GGA quality 0 |
| `GNSS` | GGA quality 1 |
| `DGPS` | GGA quality 2 |
| `RTK FIX` | GGA quality 4 |
| `RTK FIX (!)` | GGA quality 4, but no correction payload accepted over BLE within the configured timeout |
| `RTK FLOAT` | GGA quality 5 |
| `OTHER FIX` | Another single-digit GGA quality, not interpreted as RTK |
| `BLE UP` / `BLE DOWN` | Five-second connection/disconnection overlay, not notification subscription or correction reception |

Checksum failures, malformed quality fields, and other NMEA messages do not refresh GGA status.
Freshness tracking does not depend on serial diagnostics. A new valid GGA replaces the stale indication.
The OLED does not confirm correction delivery or position accuracy. It adds no data to the BLE stream.
Only checksum-valid GST sentences with finite, nonnegative latitude, longitude, and altitude deviations update the accuracy values.
Malformed GST does not replace the last valid values or refresh their age.

### Stale correction warning

`config::kCorrectionStaleMs` in `include/config.h` sets the correction timeout in milliseconds. The default is `10000` (10 seconds).
When GGA still reports RTK FIX after this timeout, the display appends a smaller `(!)` on the same line.
Other fix labels remain unchanged. Missing or stale GGA takes priority over this warning.

Each non-empty BLE RX payload accepted into the correction buffer restarts the timer. Empty or rejected writes do not refresh it.
Before any correction payload arrives, the timer runs from ESP32 boot. New data clears the warning on the next display update.
This measures incoming data activity, not the age of the correction content or successful use by the receiver.

## Failure behavior and checks

The firmware probes the display at startup. If it is absent, the firmware skips display updates and continues GNSS/BLE operation.
I2C operations use a five-millisecond driver timeout. Display transfers are synchronous and add loop latency, not a separate task.
If a transfer fails during a frame on the 72×40 panel, the firmware stops that frame and sends a full frame at the next update.
If a later probe fails, updates stop until the ESP32 restarts. Hot-plug recovery is not supported.
The user confirmed clean, readable output on the 128×64 SSD1306 after correcting the earlier 64×48 configuration.
Sustained forwarding throughput with the display still requires hardware checks.
