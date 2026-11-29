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
| LG290P or UM980 with a Feyman IM19 | External IM19 | Yes. Host firmware writes the IM19 result into the NMEA position. | IM19: `$GPFMI` or binary `NAVI` [37]. Host: GGA, RMC, and others [20, 21, 38] |
| Unicore UM981 / UM981S | Yes | Yes | `#SLANTAPA`, `#SLANTSTATUSA` [22] |

The IM19 needs position data at 5 Hz or faster and a PPS signal [19].
The LC29H(DA) gives 1 Hz [17]. Thus, the IM19 does not work with the current receiver [Inf].

## SW Maps

SW Maps for Android 3.0.0 added tilt correction for the SW Maps GNSS Surveyor T1 receiver [14].
The T1 uses a UM981 [15].
No source shows that SW Maps accepts pitch, roll, or pole length from another device.
For other devices, the device must send a position that it has already compensated [20].

The instrument height in SW Maps depends on the altitude that the device sends:

| Device altitude | SW Maps instrument height |
| --- | --- |
| Pole tip height (SparkFun "tip altitude" on) | 0 [54] |
| Altitude as if the pole were vertical (SparkFun default) | The normal pole height [38, Inf] |
| ArduSimple Smart Antenna | Pole length + 81 mm [36] |

Do a test with a plumb pole and a tilted pole on one mark to confirm the height convention.

## Tilt compensation options

This section answers two questions: how the ArduSimple IM19 plug-in works, and whether a cheaper design can do the same work.

### ArduSimple IM19 plug-in

- The product is the "Tilt Compensation plugin for RTK Smart Antenna". It costs 276 € (list price 299 €) [33].
- It plugs into the `IMU` socket of the ArduSimple RTK Smart Antenna [34]. The complete unit costs about 1,035–1,042 € [33, 35, Inf].
- The vendor states 1 cm to 30° tilt and 2 cm to 60° tilt [33].
- The user enters the pole length in the web UI. The unit adds its own antenna offset [36].
- The processor in the Smart Antenna writes the compensated position into the NMEA stream [36].

The field procedure at each start [36]:

1. Hold the pole approximately vertical and still for 10 s.
2. Apply corrections and wait for RTK Fix.
3. Keep the pole tip fixed. Rock the pole forward and back about ±30° for 5 s.
4. Rock the pole left and right about ±30° for 5 s.
5. If the initialization fails, walk 5 m and do steps 3 and 4 again.

### How the IM19 works

The IM19 is a GNSS/INS module. Kalman filters combine its IMU data with the receiver position and Doppler velocity [37].
The filter estimates the attitude and moves the result to the pole tip.
When the user rocks the pole, the antenna moves sideways. This movement makes the heading observable without a compass [Inf].
SparkFun also uses the IM19 magnetometer mode to make the initialization faster [38].

| Need | Value [37] |
| --- | --- |
| Receiver input | `GPGGA`, `GPRMC`, and `GPGST` for a generic receiver |
| Rate | 5 Hz or faster |
| PPS | Necessary |
| RTK | Fixed solution to initialize |
| Serial | 115200 baud default |
| Power | 3.0–3.6 V, 120–140 mA |

The IM19 does not output a standard GGA. It outputs `$GPFMI` (ASCII) and `NAVI` (binary) with position and attitude [37].
A host processor must write that position into the NMEA sentences.
The `HRMS` field in `$GPFMI` describes the receiver solution, not the pole tip [37].
The configuration uses `AT+` commands, for example `AT+CLUB_VECTOR` for the pole vector and `AT+LEVER_ARM` for the antenna offset [19, 37].
No command was tested on this hardware.

### Fit with the current receiver

- The LC29H(DA) gives RTK at 1 Hz only [39, 57]. The IM19 needs 5 Hz. Thus, the IM19 does not work with the LC29H(DA).
- The LC29H carrier photo shows a `PPS` LED and a header pin `P`. `P` is probably PPS [Obs, Inf]. Measure it before use.
- The LC29H(EA) gives 1–10 Hz [57]. A 2024 report says that it gave no GST [40]. The current behavior is not verified.
- The LG290P is a better known partner. SparkFun feeds the IM19 with GGA, RMC, and GST from an LG290P with firmware 1.4 or later [38].

### Option comparison

Prices come from single shop listings on 2026-11-29. Currency and tax differ.

| Option | Price | Output | ESP32 work | SW Maps |
| --- | --- | --- | --- | --- |
| ArduSimple Smart Antenna with IM19 | About 1,035–1,042 € [33, 35] | Compensated NMEA [36] | None. It replaces this rover. | Connection documented [36] |
| UM981S board | 229.99–244.99 € plus an antenna [42] | `#SLANTAPA` [41]. Compensated GGA not verified. | Commands only, or NMEA conversion | Not tested |
| UM981S rover (gnss.store) | 484.99–609.99 € [43] | NMEA [43] | None | Tilt in SW Maps not stated [43] |
| ArduSimple simpleRTK3B Fusion (UM981) | 299 € plus an antenna [44] | Unicore logs [41] | As the UM981S board [Inf] | Not verified |
| LG290P board with IM19 breakout | About $105 + $200 [45, 46] | `$GPFMI` or `NAVI` [37] | Rewrite NMEA | Works in the SparkFun design [20, 38] |
| SparkPNT LG290P+IM19 module | $249.95, needs a carrier board [47] | As above | Rewrite NMEA | As SparkFun [Inf] |
| Level warning only (Grove LIS3DHTR) | About $4.50 [30] | Tilt value | Small | No compensation |

Only the UM981**S** variant states tilt support [42]. Ask the vendor before a purchase:

1. Does the receiver compensate the standard GGA and RMC?
2. Is the `#SLANTAPA` height ellipsoidal or above sea level?
3. What is the maximum `#SLANTAPA` rate?
4. Is the board the S variant?

The UM981 configuration commands are `CONFIG INS SLANTMEAS`, `CONFIG ANTENNADELTAHEN <pole length>`, `CONFIG IMUTOANT OFFSET ...`, `SLANTSTATUSA 1`, and `SLANTAPA ONCHANGED` [22, 41].
The antenna and the board must attach rigidly to each other.

### DIY fusion with a low-cost IMU

DIY GNSS/INS fusion on the ESP32 is possible as a research project. It is not recommended for survey points [Inf].

- It needs GNSS position and velocity at 5 Hz or faster, PPS time sync, an IMU at 100–200 Hz, a measured lever arm, and heading alignment from motion [37, 51, 52, Inf].
- Open-source starting points exist, for example KF-GINS [49], INSLIB [50], and `rjl11/GNSS-survey-pole` [48]. None is validated on a survey pole. KF-GINS and INSLIB use GPL and AGPL licenses.
- INSLIB gives 19 mm horizontal accuracy with a consumer IMU and RTK in a car [50]. Pole use is different.
- Commercial tilt receivers give 18–32 mm position uncertainty, with larger errors above 30° tilt [53].
- The ESP32-C6 and ESP32-C3 have no FPU. The ESP32-S3 has one [Obs]. A full filter at 200 Hz is probably too slow without an FPU [Inf].
- The effort is several person-months [Inf]. The main risk is a wrong point that SW Maps shows as RTK Fix.

### Integration designs

| Design | Effort [Inf] | Main risk |
| --- | --- | --- |
| A. UM981S sends compensated GGA. The ESP32 forwards it. | Days | Receiver behavior not verified |
| B. UM981S. The ESP32 builds NMEA from `#SLANTAPA`. | About 1–2 weeks | Height reference not stated |
| C. LG290P with IM19. The ESP32 rewrites NMEA. | About 3–6 weeks plus wiring | Timing, GST, invalid states, PPS |
| D. Copy of SparkFun `Tilt.ino` behavior | Less than C | Wrong accuracy and old positions |
| E. DIY fusion on the ESP32 | Several person-months | Plausible wrong points |
| F. ArduSimple Smart Antenna | None in this firmware | Cost. This rover is not used. |

The Stream Integrity rule in `AGENTS.md` permits the NMEA changes in designs B, C, and D.

Do not copy SparkFun `Tilt.ino` without changes [38, Obs]:

- It does not change GST. Thus, the accuracy describes the antenna, not the pole tip.
- It inserts the newest IM19 values without a time match to the receiver epoch.
- It checks the compensation state once per second. Old values can continue for about 1 s [Inf].

Designs B and C need these parts:

1. Framing: collect complete NMEA lines in a fixed buffer. Forward binary messages complete.
2. Epoch match: hold each epoch until the tilt result for the same time arrives, with a timeout. Convert GPS time from `#SLANTAPA` to UTC.
3. Rewrite: replace the position in GGA, GNS, GLL, and RMC. Calculate new checksums.
4. GST: for B, use the `#SLANTAPA` standard deviations. For C, calculate a conservative value from the receiver accuracy and the tilt. That formula is a proposal and needs a test [Inf].
5. Altitude: send the altitude as if the pole were vertical. Then the SW Maps instrument height does not change when tilt mode changes [38, Inf].
6. Invalid result: do not send an antenna position as a valid tip position. Lower the fix quality and increase GST [55, Inf].
7. Visibility: show the tilt state on the OLED.
8. Tests: put framing, matching, and rewrite logic in `include/` with host tests. Use no heap in the data path.

| Item | A and B (UM981S) | C (LG290P with IM19) |
| --- | --- | --- |
| ESP32 UARTs | One | Two. The C3 and C6 have no spare high-speed UART [Obs]. The S3 has three. |
| PPS | Not used by the ESP32 [Inf] | Into the IM19 [37] |

The XIAO ESP32-C6 has unused pins `D0`–`D3` and `D8`–`D10` [Obs]. The Grove Base has one UART port [56].

Hardware acceptance checks for designs A, B, and C:

1. Measure one mark with a plumb pole.
2. Measure the same mark at about 20° tilt in four directions, and at the tilt limit.
3. Make sure that the positions and heights agree.
4. Interrupt RTK, motion, and tilt validity during a recording. Make sure that no old or antenna position shows as a valid point.
5. Compare the GST values with the measured scatter.
6. Make sure that all checksums are correct over a long recording.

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
6. For (b), choose a budget and a replacement receiver. The LC29H(DA) cannot do tilt compensation.
7. For (b), choose UM981S (designs A or B) or LG290P with IM19 (design C).
8. For (b), choose what the firmware sends when tilt mode is on but the result is not valid.
9. For (b), choose how the user turns tilt mode on and off and sets the pole length.

## Limits

- No sensor, OLED timing, BLE throughput, receiver, IM19, or SW Maps test was done.
- Effort values and DIY accuracy are estimates.
- UM981S GGA behavior and LC29H(EA) suitability are not verified.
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
33. [ArduSimple tilt compensation plug-in](https://www.ardusimple.com/product/tilt-compensation-plugin-for-rtk-smart-antenna/)
34. [ArduSimple plug-in user guide](https://www.ardusimple.com/user-guide-tilt-compensation-plugin-for-rtk-smart-antenna/)
35. [ArduSimple RTK Smart Antenna Configurable](https://www.ardusimple.com/product/rtk-smart-antenna-configurable/)
36. [ArduSimple RTK Smart Antenna user guide](https://www.ardusimple.com/user-guide-rtk-smart-antenna/)
37. [Feyman IM19 datasheet 1.4.1](https://docs.sparkfun.com/SparkFun_GNSS_Flex_System/assets/component_documentation/IM19EI_v1.4.1.pdf)
38. [SparkFun RTK Everywhere firmware](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/tree/main/Firmware/RTK_Everywhere) (`Tilt.ino`, `GNSS_LG290P.ino`, commit 3438897)
39. [Quectel forum, LC29H(DA) rate](https://forums.quectel.com/t/lc29h-da-position-update-rate-configuration-1-hz-limit-pair050-pqtmcfgfixrate/59533) (search excerpt only)
40. [rtklibexplorer, LC29H(EA)](https://rtklibexplorer.wordpress.com/2024/05/06/configuring-the-quectel-lc29hea-receiver-for-real-time-rtk-solutions/)
41. [UM981 slant command manual](https://www.ardusimple.com/wp-content/uploads/2024/09/UM981-Slant_Reference-Commands-Manual_EN_R1.0.pdf). Also [UM981S user manual](https://en.unicore.com/uploads/file/UM981S_User%20Manual_EN_R1.1.pdf).
42. [gnss.store UM981 board](https://gnss.store/products/elt0263)
43. [gnss.store UM981S rover](https://gnss.store/products/elt0284)
44. [ArduSimple simpleRTK3B Fusion](https://www.ardusimple.com/product/simplertk3b-fusion/)
45. [OpenELAB, Waveshare LG290P](https://openelab.com/products/waveshare-33000)
46. [SparkFun IM19 breakout](https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html) (price from a search excerpt)
47. [SparkPNT LG290P+IM19 module](https://www.sparkfun.com/sparkpnt-gnss-flex-module-lg290p-im19-imu.html) (price from a search excerpt)
48. [`rjl11/GNSS-survey-pole`](https://github.com/rjl11/GNSS-survey-pole)
49. [KF-GINS](https://github.com/i2Nav-WHU/KF-GINS)
50. [INSLIB](https://github.com/jnz/INSLIB)
51. [rtklibexplorer, GNSS/IMU fusion benchmark](https://rtklibexplorer.wordpress.com/2026/11/04/loosely-coupled-sensor-fusion-part-iii-benchmarking-gnss_imu-inslib-and-kf-gins/)
52. [All-in-one MEMS-INS initialization, IEEE TIM 2026](https://doi.org/10.1109/tim.2026.3677987)
53. [Tilt compensation limits, Remote Sensing 2024](https://doi.org/10.3390/rs16081327)
54. [SparkFun forum, Torch and SW Maps instrument height](https://community.sparkfun.com/t/torch-altitude-sw-maps-instrument-height/64201)
55. [SW Maps site and FAQ](https://aviyaantech.com/swmaps/)
56. [Seeed Grove Base for XIAO](https://wiki.seeedstudio.com/Grove-Shield-for-Seeeduino-XIAO-embedded-battery-management-chip/)
57. [Quectel LC29H DR&RTK application note 1.1](https://5ghub.us/wp-content/uploads/2024/07/Quectel_LC29HBACADAEA_DRRTK_Application_Note_V1.1.pdf)
