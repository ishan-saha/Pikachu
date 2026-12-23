# Pikachu

Non AI Bot that checks NVD for cve

A Wi-Fi desktop companion for the Seeed Studio XIAO ESP32-C3. It shows animated expressions on a 128 x 32 OLED, reacts to touch, keeps time, runs Pomodoros and reminders, and alerts you to new Critical and High CVEs for technologies you choose. Everything is configured from a dashboard served by the device itself. There is no AI, chatbot or cloud service.

The design is in [documentation/SDD.md](documentation/SDD.md).

## Before you power it

Read [documentation/Hardware.md](documentation/Hardware.md). Check the battery polarity and the charging current first: the 300 mAh cell may not tolerate the board's charge current.

## Build and flash

Install [PlatformIO](https://platformio.org/install), connect the board by USB, then:

```sh
cd firmware
pio run -t upload      # firmware
pio run -t uploadfs    # dashboard files
pio device monitor     # optional log
```

Both uploads are needed. Setup works without the second one, but the dashboard does not.

Run the logic tests on your computer with `pio test -e native`.

## Prebuilt firmware

Each [release](https://github.com/ishan-saha/Pikachu/releases) has ready-to-flash files and the commands to install them, so you do not need PlatformIO.

To publish a new one, change `FIRMWARE_VERSION` in `firmware/include/HardwareConfig.h`, commit, then push a matching tag such as `v1.0.1`. GitHub Actions builds the files and creates the release.

## First start

1. The display shows the network `PIKACHU-SETUP` and a password that is unique to your device.
2. Join it from a phone or laptop and open `http://192.168.4.1`.
3. Enter your Wi-Fi details and choose a dashboard password.
4. The display shows the device's address. Rejoin your own Wi-Fi and open that address, or `http://pikachu.local`.

The clock defaults to India Standard Time. Change it under Clock.

## Touch

| Gesture | Action |
|---|---|
| Tap | Clock |
| Double tap | New expression |
| Triple tap | Battery |
| Hold 2 s, release | Menu (tap = next, hold 2 s = select) |
| Hold 5 s | Sleep |
| 5 taps | Celebration |
| 7 taps | Surprise |
| 3 taps, then hold | Super happy |
| 2 taps, pause, 2 taps | Wink |
| Hold 2 s, then double tap | Mischievous |
| 4 taps, then hold | Diagnostics |
| Touch during wake-up | Special greeting |

When a notification is showing: tap = acknowledge, double tap = snooze, triple tap = complete, hold 2 s = dismiss.

Forgotten the dashboard password? Choose **New password** in the menu. **Wi-Fi setup** reopens the setup network.

## CVE monitoring

Every 6 hours the device asks the NVD API 2.0 for Critical and High records modified since its last check, and keeps those that match the watchlist. Product (CPE) matches are preferred. Keyword matches are labelled, because they do not prove that a product you use is affected. CVEs published more than 30 days ago are ignored when they are merely edited.

An [NVD API key](https://nvd.nist.gov/developers/request-an-api-key) is optional and makes checks faster.

This product uses the NVD API but is not endorsed or certified by the NVD.

## Status

The code compiles against the ESP32-C3 Arduino core and the logic tests pass. It has not yet been run on hardware. Still to do on the assembled device: the hardware checks in Hardware.md, battery-life measurement and a long-running test.

## Known limits

- **Battery level** is off until you add a voltage divider. The board has no built-in path for measuring it.
- **Dashboard traffic is plain HTTP.** Use it only on a network you trust.
- **Stored secrets** (Wi-Fi password, NVD key) are never shown by the dashboard, but someone with physical access could read them from flash unless you enable ESP32 flash encryption.
- **Deep sleep** turns off the dashboard and CVE checks until the device wakes.
