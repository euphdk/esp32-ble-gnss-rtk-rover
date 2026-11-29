# Tilt sensor (research)

[Back to README](../README.md) · [BLE protocol](ble-protocol.md) · [Hardware and wiring](hardware.md)

> **Status: research only. Not implemented.**
> The firmware has no tilt sensor support. This document records research findings from 2026-11-29.
> Nothing in this document describes current behavior. No hardware test was done.
> The decisions at the end are open.

## Labels

- **[n]** The claim is verified from source n in the [source list](#sources).
- **[Inf]** The claim is an inference. No source states it directly.
- **[Obs]** The claim comes from a calculation, a scratch build, or a read of source code.

## Purpose

A tilt sensor can do two different jobs on a pole-mounted rover:

| Purpose | Sensors | Heading | Realistic result |
| --- | --- | --- | --- |
| (a) Level indication. Warn when the pole is not vertical. | Accelerometer only | Not necessary | About 0.2–0.5° after zero calibration, with a rigid mount [Inf] |
| (b) Tilt compensation. Move the position from the antenna to the pole tip. | IMU with GNSS/INS fusion | Necessary | 1–3 cm to 30° tilt with dedicated receivers [19, 22] |

The horizontal error is `L × sin(θ)`. `L` is the pole length and `θ` is the tilt [Obs].

| Tilt | Horizontal error, L = 1.8 m | Horizontal error, L = 2.0 m |
| --- | --- | --- |
| 0.5° | 1.6 cm | 1.7 cm |
| 1° | 3.1 cm | 3.5 cm |
| 2° | 6.3 cm | 7.0 cm |
| 5° | 15.7 cm | 17.4 cm |

A typical uncalibrated accelerometer offset is ±20 to ±40 mg [24, 25]. This is 1.1–2.3° of tilt [Inf].
A zero calibration on a plumb pole removes the offset and the mount angle.
Temperature drift remains after calibration.

The LC29H(DA) has no IMU. It cannot do tilt compensation [16, 17].
DIY tilt compensation with a hobby 9-axis sensor is not recommended.
The BNO085 heading is typically accurate to 5°, and its static tilt error is 1.5° [23].
At 2 m and 15° tilt, these errors give about 5–10 cm [Inf].
If the firmware does the compensation, it changes the receiver position data. The Stream Integrity rule in `AGENTS.md` permits this as a documented feature.

## Sensor candidates

All candidates use 3.3 V I2C. No candidate uses the SSD1306 addresses 0x3C or 0x3D.

| Part | Axes | I2C address | Accel offset / drift (typical) | Notes |
| --- | --- | --- | --- | --- |
| LSM6DSO / LSM6DSOX | 6 | 0x6A/0x6B | ±20 mg / ±0.1 mg/°C [24] | Best drift values. The Adafruit Qwiic board was out of stock on 2026-11-29 [31]. |
| Grove LIS3DHTR | 3 | 0x19/0x18 | ±40 mg / ±0.5 mg/°C max [25, 29] | About $4.50. Grove connector [30]. |
| ICM-42688-P | 6 | 0x68/0x69 | ±20 mg / ±0.15 mg/°C [28] | Good drift value. |
| BMI270 | 6 | 0x68/0x69 | ±20 mg / ±0.25 mg/K [26] | Needs a configuration upload at start [Inf]. |
| BNO055, BNO085 | 9, on-chip fusion | 0x28, 0x4A | ±80 mg (BNO055) [27] | Do not share the I2C bus with the OLED without a test. Adafruit reports that their I2C does not follow the protocol in some conditions [32]. |

The Grove Base I2C ports share one bus. The sensor must attach rigidly to the pole.
A sensor that hangs on a Grove cable gives a meaningless reading [Inf].

A scratch build added the Adafruit LIS3DH library and a minimal angle calculation [Obs]:

| Environment | Flash change | RAM change |
| --- | --- | --- |
| `xiao-esp32-c6-lc29h-da-oled` | +13,604 B (67.5 % → 68.5 %) | +64 B |
| `esp32-c3-lc29h-da-oled` | +13,606 B (61.6 % → 62.7 %) | +64 B |

Filters and stored calibration add more code. The ESP32-S3 was not measured.

## Receivers with tilt compensation

| Receiver | IMU | Pole-tip compensation | Output |
| --- | --- | --- | --- |
| LC29H(DA), current | No | No | NMEA [16, 17] |
| LC29H(BA/CA) | Yes | No. Vehicle dead reckoning only. | `$PQTMINS`, `$PQTMIMU` [16] |
| u-blox ZED-F9R | Yes | No. Dead reckoning only. | UBX, NMEA [18] |
| LG290P or UM980 with a Feyman IM19 | External IM19 | Yes. Host firmware rewrites the NMEA position. | GGA, RMC, and others [20, 21] |
| Unicore UM981 / UM981S | Yes | Yes | `#SLANTAPA`, `#SLANTSTATUSA` [22] |

The IM19 needs position data at 5 Hz or faster and a PPS signal [19].
The LC29H(DA) gives 1 Hz [17]. Thus, the IM19 does not work with the current receiver [Inf].

## SW Maps

SW Maps for Android 3.0.0 added tilt correction for the SW Maps GNSS Surveyor T1 receiver [14].
The T1 uses a UM981 [15].
No source shows that SW Maps accepts pitch, roll, or pole length from another device.
For other devices, the device must send a position that it has already compensated [20].

## Signal tilt to apps

No standard defines a "pole level" or "measurement valid" flag.
This includes NMEA 0183, NMEA 2000, Bluetooth SIG GATT, and the Android and iOS location APIs [1, 4, 5, 6, 7].
The device must send pitch and roll. The app must decide if a measurement is valid.

### Recommended format: `XDR`

`XDR` is the NMEA 0183 transducer measurement sentence [1].
It contains groups of four fields: type, value, unit, and name.

```text
$YXXDR,A,1.24,D,PTCH,A,-0.37,D,ROLL*73
```

| Field | Value | Meaning |
| --- | --- | --- |
| `YX` | Talker | Transducer [1] |
| `A` | Type | Angular displacement [1] |
| `1.24` | Value | Pitch in degrees. Positive when the forward side is up [8]. |
| `D` | Unit | Degrees [1] |
| `PTCH` | Name | Pitch [8] |
| `-0.37` | Value | Roll in degrees. Positive when the right side is down, seen facing forward [8]. |
| `ROLL` | Name | Roll [8] |

The names and the sign convention come from the Airmar PB200 [8].
gpsd and OpenCPN read `PTCH` and `ROLL` [9, 10].
NMEA 0183 4.11 possibly defines the names `Pitch` and `Roll` in mixed case [3].
The only available copy of that table also shows a different type letter. Confirm it in the official text before use.
gpsd matches names case-sensitively and ignores `Pitch` and `Roll` [9].

When no value is available, send empty fields:

```text
$YXXDR,A,,D,PTCH,A,,D,ROLL*5D
```

A sensor fault, no zero calibration, or too much motion makes the value unavailable.

### App contract

1. Mark the forward direction on the enclosure.
2. Send angles relative to plumb after zero calibration.
3. Send `XDR` at a fixed rate, for example 5 Hz. `XDR` has no time field [1].
4. In the app, treat a missing, empty, or old value as invalid.
5. In the app, compute the total tilt as `acos(cos(pitch) × cos(roll))`.
6. In the app, check all samples in the GNSS epoch interval. The LC29H(DA) epoch is 1 s.
7. In the app, match the names without regard to case.
8. Keep the tilt limit in the app, not in the firmware.

### Alternative format: `$PASHR`

`$PASHR` has a time field and accuracy fields [11, 12, 13].
It is a proprietary sentence of another company.
NovAtel, Trimble, and SBG give the status flags different meanings [11, 12, 13].
gpsd does not report attitude from `$PASHR` [9].

### Other rules for device sentences

- An NMEA 0183 sentence has a maximum of 82 characters, including `$` and CR LF [1].
- The checksum is the XOR of all characters between `$` and `*` [1].
- A proprietary sentence needs a manufacturer code from NMEA [1].
- NMEA issues these codes only to companies [2]. Do not invent a `$Pxxx` sentence.

### BLE transport

| Item | Main BLE UART stream | Separate BLE characteristic |
| --- | --- | --- |
| Generic NMEA apps | Receive the tilt | Do not receive the tilt [Inf] |
| SW Maps | Effect of unknown `XDR` not tested | No effect expected [Inf] |
| Raw NMEA logs | Contain tilt and positions | Do not contain tilt |
| Firmware work | Insert `XDR` only between complete receiver sentences. Binary ZED-F9P output makes this harder. | Receiver stream stays the same |

Both options are permitted by the Stream Integrity rule in `AGENTS.md`.
The main stream gives the most standard behavior. Test SW Maps with the extra `XDR` sentences first.
A separate characteristic with the same `XDR` text is the safer choice when only a custom app uses the tilt.

## Open decisions

1. Choose the purpose: (a) level indication or (b) tilt compensation.
2. For (a), choose the sensor: LSM6DSOX or Grove LIS3DHTR.
3. Choose how to start the zero calibration. The only button is BOOT, which is a strapping pin.
4. Choose the BLE transport: a separate characteristic or the main stream.
5. Choose how the sensor attaches rigidly to the pole.
6. For (b), choose a budget and a replacement receiver.

## Limits

- No sensor, OLED timing, BLE throughput, or SW Maps test was done.
- The official NMEA 0183 4.11 and 4.30 texts were not available. The `XDR` structure comes from a third-party copy of version 3.01.
- The Airmar manual is a third-party copy.
- Prices and stock come from 2026-11-29 and can change.

## Sources

1. [NMEA 0183 v3.01 (third-party copy)](https://www.plaisance-pratique.com/IMG/pdf/NMEA0183-2.pdf)
2. [NMEA 0183 official page](https://www.nmea.org/nmea-0183.html)
3. [Yacht Devices, NMEA 0183 4.11 news](https://www.yachtd.com/news/new_nmea0183_standard_411.html)
4. [NMEA 2000 PGN descriptions](https://web.nmea.org/External/WCPages/WCWebContent/webcontentpage.aspx?ContentID=189)
5. [Bluetooth Assigned Numbers](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Assigned_Numbers/out/en/Assigned_Numbers.pdf)
6. [Android `Location`](https://developer.android.com/reference/android/location/Location)
7. [Apple `CLLocation`](https://developer.apple.com/documentation/corelocation/cllocation)
8. [Airmar PB200 user manual (third-party copy)](https://www.andysifferman.com/wp-content/uploads/2024/01/pb200usermanual.pdf)
9. [gpsd source](https://gitlab.com/gpsd/gpsd) (`drivers/driver_nmea0183.c`)
10. [OpenCPN `dashboard_pi.cpp`](https://github.com/OpenCPN/OpenCPN/blob/master/plugins/dashboard_pi/src/dashboard_pi.cpp)
11. [NovAtel `PASHR`](https://docs.novatel.com/oem7/Content/SPAN_Logs/PASHR.htm)
12. [Trimble `PASHR`](https://help.fieldsystems.trimble.com/r10/nmea0183-messages-pashr.htm)
13. [SBG NMEA messages](https://developer.sbg-systems.com/sbgECom/5.1/nmea_msg.html)
14. [SW Maps Android changelog](https://aviyaantech.com/swmaps/changelog-android.html)
15. [SW Maps GNSS Surveyor T1 specifications](https://aviyaantech.com/gnss/docs/SWGNSS_T1.pdf)
16. [Quectel LC29H BA/CA/DA DR&RTK note v1.0](https://files.waveshare.com/wiki/LC29H(XX)-GPS-RTK-HAT/Quectel_LC29H(BA%2CCA%2CDA)_DR%26RTK_Application_Note_V1.0.pdf)
17. [Quectel LC29H hardware design](https://download.mikroe.com/documents/datasheets/LC29HEA_datasheet.pdf)
18. [u-blox ZED-F9R interface description](https://cdn.sparkfun.com/assets/learn_tutorials/1/1/7/2/ZED-F9R_Interfacedescription__UBX-19056845_.pdf)
19. [Feyman IM19 integration guide](https://raw.githubusercontent.com/sparkfun/SparkFun_RTK_Torch/main/Datasheets/IM19_IMU_Tilt_Sensor_IntegrationGuide_v1_3_7.pdf)
20. [SparkFun tilt compensation menu](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/menu_tilt/)
21. [SparkFun GNSS Flex modules](https://docs.sparkfun.com/SparkFun_GNSS_Flex_System/modules/)
22. [Unicore UM981 tilt instructions](https://www.ardusimple.com/wp-content/uploads/2024/10/UM981_Instructions-for-Tilt-Compensation_EN_R1.0.pdf)
23. [CEVA BNO08x datasheet](https://www.ceva-ip.com/wp-content/uploads/BNO080_085-Datasheet.pdf)
24. [ST LSM6DSO datasheet](https://www.pololu.com/file/0J1899/lsm6dso.pdf)
25. [ST LIS3DH datasheet](https://files.seeedstudio.com/products/114020121/document/lis3dh.pdf)
26. [Bosch BMI270 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf)
27. [Bosch BNO055 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bno055-ds000.pdf)
28. [TDK ICM-42688-P datasheet (third-party copy)](https://www.scribd.com/document/660370198/DS-000347-ICM-42688-P-v1-7)
29. [Seeed Grove LIS3DHTR wiki](https://wiki.seeedstudio.com/Grove-3-Axis-Digital-Accelerometer-LIS3DHTR/)
30. [Seeed Grove LIS3DHTR product](https://www.seeedstudio.com/Grove-3-Axis-Digital-Accelerometer-LIS3DHTR-p-4533.html)
31. [Adafruit LSM6DSOX](https://www.adafruit.com/product/4438)
32. [Adafruit forum, BNO055 I2C](https://forums.adafruit.com/viewtopic.php?t=205215)
