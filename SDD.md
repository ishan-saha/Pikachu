# PIKACHU
## Software Design Document (SDD)

**Version:** 1.2 – Final Baseline  
**Date:** 22 December 2026  
**Platform:** Seeed Studio XIAO ESP32-C3  
**Project:** Self-Hosted Desktop Companion  
**Status:** Approved Functional and Hardware Baseline

---

# 1. Introduction

## 1.1 Purpose

Pikachu is a compact, Wi-Fi-enabled desktop companion built around the Seeed Studio XIAO ESP32-C3 microcontroller.

The device combines animated pixel-art expressions, touch interactions, productivity assistance, reminders, battery monitoring and cybersecurity notifications.

Pikachu is intended to function as an independent physical desktop device with a locally hosted web dashboard for configuration and monitoring.

It shall not depend on AI, LLMs, chatbot services or cloud-based conversational intelligence.

## 1.2 Project Objectives

The system shall:

1. Display randomized personalities and animated expressions.
2. Respond to capacitive touch gestures and secret combinations.
3. Display time, date and productivity information.
4. Support stopwatch, countdown and Pomodoro functionality.
5. Support custom reminders and hydration reminders.
6. Support manual, scheduled and inactivity-estimated sleep modes.
7. Monitor battery status every 30 minutes.
8. Monitor selected technologies for newly published vulnerabilities through the NVD API.
9. Provide Wi-Fi provisioning and a local web dashboard.
10. Operate efficiently within the hardware's memory, storage and power constraints.

## 1.3 Scope Exclusions

The following are outside the current scope:

- AI assistant or chatbot.
- Voice recognition and speech generation.
- Microphone functionality.
- Cloud-based personality intelligence.
- Actual physiological sleep detection.
- Internet-facing dashboard.
- Full NVD database replication.
- Speaker or audio output.

---

# 2. Hardware Architecture

## 2.1 Hardware Bill of Materials

| Component | Specification | Purpose |
|---|---|---|
| Microcontroller | Seeed Studio XIAO ESP32-C3 | Main controller |
| OLED | Robocraze 0.91-inch Blue OLED, Amazon product B084H9HLCS | Main display |
| OLED resolution | 128 × 32 pixels | Pixel-art interface |
| OLED interface | I2C | Display communication |
| Touch sensor | TTP233 capacitive touch module | User interaction |
| Battery | 3.7V, 300mAh Li-Po | Portable power |
| Enclosure | 3D-printed enclosure | Physical housing |

The OLED's intended configuration is a 128 × 32 I2C module. SSD1306-compatible initialization is the initial driver target, subject to verification of the actual controller.

## 2.2 Confirmed Signal Wiring

The following signal connections have been confirmed by the user.

| Peripheral | Signal | XIAO Pin | GPIO |
|---|---|---|---|
| OLED | SDA | D4 | GPIO6 |
| OLED | SCL | D5 | GPIO7 |
| TTP233 | OUT | D2 | GPIO4 |

These assignments shall be treated as the baseline firmware GPIO configuration.

## 2.3 Power Wiring

The intended power connections are:

| Peripheral | Power connection |
|---|---|
| OLED VCC | 3V3 |
| OLED GND | GND |
| TTP233 VCC | 3V3 |
| TTP233 GND | GND |
| Li-Po positive | XIAO BAT+ |
| Li-Po negative | XIAO BAT- |

The power connections and battery polarity must be physically verified before applying power. The signal-pin confirmation does not independently verify the power wiring.

## 2.4 Battery Charging Safety

The device uses a single-cell 3.7V, 300mAh Li-Po battery.

The onboard charging current must be checked against the battery manufacturer's charging-current specification.

The XIAO's nominal onboard charging current must not be assumed safe for this battery without verification.

A series resistor shall not be used as a substitute for a properly configured single-cell Li-Po charging circuit.

The battery shall not be connected directly to the 3V3 pin.

## 2.5 Hardware Pin Definitions

The firmware shall define the hardware pins centrally.

```cpp
#pragma once

// OLED I2C
#define OLED_SDA       6
#define OLED_SCL       7
#define OLED_ADDRESS   0x3C

// Capacitive touch sensor
#define TOUCH_PIN      4

// OLED resolution
#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  32
#define OLED_RESET     -1
```

The I2C address `0x3C` is the expected initial address and shall be verified through an I2C scan.

---

# 3. System Architecture

## 3.1 Architectural Overview

Pikachu shall use a modular, event-driven firmware architecture.

Individual services shall operate independently and communicate through an event manager.

Blocking network operations, long delays and synchronous timers shall not be used in the main application loop.

## 3.2 Main Software Components

1. Pikachu Core.
2. Event Manager.
3. State Manager.
4. Personality Engine.
5. Display Engine.
6. Touch Engine.
7. Clock Engine.
8. Productivity Engine.
9. Reminder Engine.
10. Hydration Engine.
11. Sleep Engine.
12. Battery Monitor.
13. CVE Monitor.
14. Wi-Fi Manager.
15. Local Web Server.
16. Storage Manager.
17. Hardware Abstraction Layer.

## 3.3 Logical Architecture

```text
                    USER
                      |
              OLED / TOUCH INPUT
                      |
                 PIKACHU CORE
                      |
                 EVENT MANAGER
                      |
       +--------------+--------------+
       |              |              |
   Personality     Touch Engine   Display Engine
       |              |              |
       +--------------+--------------+
                      |
               APPLICATION SERVICES
                      |
     +---------+------+------+----------+
     |         |      |      |          |
   Clock   Reminder  Sleep  Battery  Productivity
     |         |      |      |          |
     +---------+------+------+----------+
                      |
                 CVE MONITOR
                      |
                 WIFI MANAGER
                      |
                LOCAL WEB SERVER
                      |
                 NVD API / NTP

                      |
                STORAGE MANAGER
                      |
                   NVS / LittleFS
```

## 3.4 Event Manager

Modules shall generate events instead of directly controlling unrelated services.

| Event | Producer | Consumer |
|---|---|---|
| TOUCH_SINGLE | Touch Engine | Display Engine |
| TOUCH_DOUBLE | Touch Engine | Personality Engine |
| TOUCH_TRIPLE | Touch Engine | Display Engine |
| BATTERY_LOW | Battery Monitor | Display Engine |
| BATTERY_CRITICAL | Battery Monitor | Pikachu Core |
| REMINDER_DUE | Reminder Engine | Display Engine |
| HYDRATION_DUE | Hydration Engine | Display Engine |
| SLEEP_ENTER | Sleep Engine | Pikachu Core |
| WIFI_CONNECTED | Wi-Fi Manager | CVE Monitor / Clock |
| CVE_ALERT | CVE Monitor | Display Engine |
| POMODORO_COMPLETE | Productivity Engine | Celebration Engine |

The event queue shall have bounded capacity and a defined overflow policy. Critical notifications must not silently disappear.

---

# 4. Personality Engine

## 4.1 Purpose

The Personality Engine controls Pikachu's moods, expressions and idle behaviour.

The objective is to make Pikachu feel like an active desktop companion rather than a static clock.

## 4.2 Personality Distribution

Initial weighted distribution:

| Mood | Probability |
|---|---:|
| Happy | 35% |
| Curious | 20% |
| Sleepy | 15% |
| Mischievous | 10% |
| Playful | 10% |
| Grumpy | 10% |

The weights shall be configurable through the dashboard.

## 4.3 Supported Expressions

- Happy.
- Sleepy.
- Mischievous.
- Curious.
- Grumpy.
- Excited.
- Shy.
- Playful.
- Thinking.
- Connecting.
- Alert.
- Celebration.

## 4.4 Behaviour

| Expression | Behaviour |
|---|---|
| Happy | Smiling eyes and occasional bounce |
| Sleepy | Slow blinking and closed eyes |
| Mischievous | Wink and playful movement |
| Curious | Moving eyes and short pauses |
| Grumpy | Narrow eyes and irritated expression |
| Excited | Rapid blinking and bouncing |
| Shy | Briefly hiding eyes |
| Playful | Random expression changes |
| Thinking | Animated waiting expression |
| Connecting | Searching animation |
| Alert | Notification expression |
| Celebration | Excited movement and pixel effects |

## 4.5 Time-Based Personality

Suggested behaviour:

- Morning: energetic and happy.
- Afternoon: curious and playful.
- Evening: relaxed.
- Night: sleepy.

Personality changes shall not override active critical notifications.

---

# 5. Touch Interaction Engine

## 5.1 Purpose

The Touch Engine reads input from the TTP233 module connected to D2/GPIO4.

It shall convert electrical touch events into logical gestures.

## 5.2 Basic Gestures

| Gesture | Action |
|---|---|
| Single tap | Display clock |
| Double tap | Change expression |
| Triple tap | Display battery status |
| Long press, approximately 2 seconds | Open quick menu |
| Long press, approximately 5 seconds | Enter sleep mode |
| Five rapid taps | Celebration mode |
| Seven rapid taps | Surprise animation |

## 5.3 Secret Combinations

| Combination | Action |
|---|---|
| 3 quick taps + long press | Super-happy animation |
| 5 quick taps | Celebration |
| 2 taps, pause, 2 taps | Secret wink |
| Long press + double tap | Mischievous mode |
| 7 quick taps | Surprise animation |
| Touch during wake-up | Special greeting |
| Hidden diagnostic combination | Firmware and device diagnostics |

## 5.4 Gesture Recognition

The Touch Engine shall implement a non-blocking finite-state machine.

It shall support:

- Input debouncing.
- Press and release timestamp tracking.
- Tap counting.
- Gesture sequence recognition.
- Configurable timing thresholds.
- Priority handling for overlapping combinations.

The five-tap celebration gesture shall be resolved before individual taps are interpreted as independent actions.

The system shall not use blocking delays to detect gestures.

---

# 6. OLED Display Engine

## 6.1 Hardware Configuration

The Display Engine shall support the following display:

| Parameter | Configuration |
|---|---|
| Product | Robocraze 0.91-inch Blue OLED |
| Product identifier | B084H9HLCS |
| Resolution | 128 × 32 |
| Interface | I2C |
| Colour | Blue monochrome |
| SDA | D4 / GPIO6 |
| SCL | D5 / GPIO7 |
| Expected address | 0x3C |
| Initial driver target | SSD1306-compatible |

## 6.2 Display Layout

The 128 × 32 display shall use compact layouts.

### Personality Layout

- Eyes occupy the majority of the display.
- Expressions are animated.
- Small status indicators may be shown in a corner.

### Clock Layout

- Time is the primary element.
- Date and weekday appear in a smaller region.
- Battery and Wi-Fi status indicators occupy available space.

### Notification Layout

- Notification title.
- Severity or category.
- Scrolling description where necessary.
- Acknowledgement or dismissal through touch.

## 6.3 Display Modes

1. Personality.
2. Clock.
3. Battery.
4. Reminder.
5. Hydration.
6. Productivity.
7. CVE notification.
8. Sleep.
9. Wi-Fi provisioning.
10. Celebration.
11. Diagnostics.

## 6.4 Rendering Requirements

The Display Engine shall use:

- Shared framebuffer.
- Compact pixel-art assets.
- Procedural eye rendering where practical.
- Frame-based animation.
- Non-blocking animation timing.
- Controlled display refresh.
- Notification priority management.

A 128 × 32 monochrome framebuffer requires 512 bytes.

The firmware shall use a single shared framebuffer where practical.

## 6.5 Display Driver

Initial driver stack:

- Adafruit GFX Library.
- Adafruit SSD1306 Library.
- ESP32 Arduino I2C implementation.

Initial initialization:

```cpp
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &Wire,
    OLED_RESET
);

void setupDisplay() {
    Wire.begin(6, 7);

    if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS
    )) {
        // Raise display initialization failure event.
        return;
    }

    display.clearDisplay();
    display.display();
}
```

The implementation shall be adapted if controller identification or hardware testing indicates a different driver requirement.

---

# 7. Clock Engine

## 7.1 Features

- NTP time synchronization.
- Timezone configuration.
- 12-hour and 24-hour display.
- Current date.
- Day of the week.
- Month and year.

## 7.2 Timekeeping

The ESP32 shall maintain local time after synchronization while powered.

The current hardware baseline does not include an external RTC.

After complete power loss, time may require NTP synchronization again.

An external RTC can be considered in a future hardware revision.

---

# 8. Productivity Engine

## 8.1 Features

- Stopwatch.
- Countdown.
- Pomodoro.
- Focus mode.
- Meeting reminders.
- Daily productivity summary.

## 8.2 Default Pomodoro Configuration

| Phase | Duration |
|---|---:|
| Focus | 25 minutes |
| Short break | 5 minutes |
| Long break | 15 minutes |

The user shall be able to configure these durations through the dashboard.

## 8.3 Completion Behaviour

When a Pomodoro phase completes:

1. Generate completion event.
2. Display notification.
3. Trigger celebration mode.
4. Update productivity statistics.
5. Transition to the next phase when automatic progression is enabled.

---

# 9. Reminder Engine

## 9.1 Supported Reminders

- One-time.
- Daily.
- Weekly.
- Custom recurring.
- Meeting reminders.
- Personal reminders.

## 9.2 Reminder Actions

- Acknowledge.
- Dismiss.
- Snooze.
- Mark complete.

## 9.3 Reminder Storage

Each reminder shall contain:

- Unique ID.
- Title.
- Description.
- Scheduled timestamp.
- Recurrence rule.
- Status.
- Snooze timestamp.
- Completion timestamp.

The reminder queue shall support multiple active and upcoming reminders.

Reminder definitions shall persist in LittleFS.

---

# 10. Hydration Engine

## 10.1 Purpose

The Hydration Engine provides periodic hydration reminders.

## 10.2 Configuration

Default interval: 60 minutes.

Supported intervals:

- 30 minutes.
- 45 minutes.
- 60 minutes.
- 90 minutes.
- Custom.

## 10.3 Behaviour

When a hydration reminder becomes due:

1. Display water-drop animation.
2. Show hydration notification.
3. Allow acknowledgement.
4. Allow snoozing.
5. Update reminder history.

Default snooze options:

- 10 minutes.
- 15 minutes.

Hydration reminders shall be paused during sleep mode.

The system records user acknowledgements, not independently verified water consumption.

---

# 11. Sleep Engine

## 11.1 Modes

- Manual sleep.
- Scheduled sleep.
- Inactivity-based sleep estimation.

## 11.2 Configuration

The dashboard shall support:

- Bedtime.
- Wake-up time.
- Active days.
- Critical notification policy.

## 11.3 Sleep Behaviour

During sleep:

- Display sleeping eyes.
- Reduce display refreshes.
- Pause hydration reminders.
- Suppress ordinary notifications.
- Preserve reminder schedules.
- Allow configured critical CVE alerts.
- Trigger wake-up animation.

Inactivity-based sleep shall be described as an estimate, not actual sleep detection.

Deep sleep may disable Wi-Fi and dashboard availability.

---

# 12. Battery Monitor

## 12.1 Purpose

The Battery Monitor tracks battery status and provides periodic notifications.

## 12.2 Monitoring Interval

Battery status shall be checked every 30 minutes.

## 12.3 Battery Display

The display shall support:

- Battery icon.
- Estimated percentage.
- Charging indication where reliably measurable.
- Low-battery warning.
- Critical-battery warning.

## 12.4 Warning Thresholds

| Battery Level | State |
|---|---|
| Above 50% | Normal |
| 20–50% | Normal indicator |
| Below 20% | Low battery |
| Below 10% | Critical battery |

## 12.5 Monitoring Workflow

1. Wait for the configured interval.
2. Read battery voltage through the verified measurement circuit.
3. Filter the measurement.
4. Estimate charge percentage.
5. Compare with configured thresholds.
6. Generate relevant event.
7. Update OLED.
8. Update dashboard.
9. Persist readings according to the retention policy.

## 12.6 Hardware Limitation

The exact battery-voltage measurement circuit must be verified against the selected XIAO board revision.

If a suitable sensing path is unavailable, percentage reporting shall remain disabled until appropriate measurement hardware is provided.

Voltage-based estimation is approximate and shall not be presented as a precise fuel-gauge reading.

---

# 13. CVE Monitoring Engine

## 13.1 Purpose

The CVE Monitor retrieves vulnerability information from the NVD API v2.0.

## 13.2 Monitoring Interval

Default interval: every 6 hours.

## 13.3 Initial Watchlist

| Category | Technologies |
|---|---|
| Operating systems | Windows, Linux, macOS |
| Cloud | AWS, Azure, GCP |
| Web servers | Nginx, Apache |
| Databases | PostgreSQL, MySQL, MongoDB |
| Programming | Python, Node.js, Java |
| Containers | Docker, Kubernetes |
| Security | OpenSSL, OpenSSH |
| Networking | Cisco, Fortinet |

The watchlist shall be editable through the dashboard.

## 13.4 Severity

Initial notification scope:

- Critical.
- High.

## 13.5 Retrieval Workflow

1. Verify internet connectivity.
2. Read configured watchlist.
3. Read the last successful synchronization timestamp.
4. Retrieve filtered NVD records.
5. Parse the response.
6. Evaluate severity.
7. Match against configured technologies.
8. Deduplicate by CVE identifier.
9. Store compact metadata.
10. Generate notifications.
11. Update dashboard history.
12. Save the synchronization timestamp.

## 13.6 Matching

Product and CPE matching shall be preferred when sufficient information is available.

Keyword matching may be used for supplementary discovery.

A keyword match shall not be represented as proof that a specific installed product version is vulnerable.

## 13.7 Stored Information

- CVE ID.
- Description summary.
- Severity.
- CVSS score where available.
- Affected product information where available.
- Publication timestamp.
- Modification timestamp.
- NVD reference URL.
- Acknowledgement status.

## 13.8 Resource Management

The ESP32-C3 shall use filtered API requests rather than storing the complete NVD dataset.

The implementation shall include:

- Bounded response buffers.
- Request throttling.
- Retry and exponential backoff.
- Deduplication.
- Compact record storage.
- Optional NVD API key.
- Offline deferral.

---

# 14. Wi-Fi Manager

## 14.1 Initial Provisioning

At startup:

1. Read saved Wi-Fi credentials.
2. Attempt connection.
3. Initialize dashboard after successful connection.
4. Start provisioning AP if credentials are missing or connection recovery fails.

Provisioning SSID:

**PIKACHU-SETUP**

The AP shall use a password.

## 14.2 Provisioning Workflow

1. Connect phone or laptop to PIKACHU-SETUP.
2. Open `192.168.4.1`.
3. Enter Wi-Fi SSID and password.
4. Validate input.
5. Store credentials securely.
6. Attempt connection.
7. Display local IP after successful connection.

## 14.3 Reconnection

The Wi-Fi Manager shall:

- Detect disconnection.
- Attempt reconnection.
- Use retry delays.
- Avoid blocking other modules.
- Enter provisioning mode when recovery fails.

## 14.4 Network Modes

- Station mode.
- Access Point mode.
- AP+STA mode for reconfiguration.

---

# 15. Local Web Dashboard

## 15.1 Purpose

The dashboard shall be served directly from the ESP32-C3.

It shall provide a local browser interface for configuring Pikachu.

## 15.2 Dashboard Sections

### Overview

- Current time.
- Current mood.
- Battery status.
- Wi-Fi status.
- Last NVD synchronization.
- Active notifications.

### Personality

- Enable randomized personality.
- Configure mood weights.
- Select expression.
- Configure idle animation frequency.

### Touch

- Gesture timing.
- Long-press duration.
- Secret combination settings.

### Clock

- Timezone.
- 12/24-hour format.
- NTP status.

### Productivity

- Pomodoro durations.
- Stopwatch.
- Countdown.
- Focus mode.

### Reminders

- Create reminders.
- Edit reminders.
- Delete reminders.
- Configure recurrence.
- Snooze settings.

### Hydration

- Enable or disable.
- Configure interval.
- Configure snooze.

### Sleep

- Bedtime.
- Wake-up time.
- Active days.
- Manual sleep.
- Critical notification policy.

### Battery

- Latest battery reading.
- Estimated percentage when supported.
- Last measurement timestamp.
- Warning thresholds.

### CVE Monitoring

- Enable or disable.
- Monitoring interval.
- Technology watchlist.
- Alert history.
- Acknowledgement.

### System

- Firmware version.
- Uptime.
- Memory status.
- Wi-Fi signal status.
- Restart.
- Configuration backup/export where supported.

## 15.3 Security

The dashboard shall:

- Require authentication.
- Remain local-network-only by default.
- Protect configuration-changing operations.
- Never expose Wi-Fi passwords.
- Validate all inputs.
- Protect state-changing requests against unauthorized use.
- Use session or token-based authentication with appropriate expiration.

---

# 16. Storage Architecture

## 16.1 NVS

NVS shall store:

- Wi-Fi credentials.
- Device configuration.
- Personality weights.
- Timezone.
- Display settings.
- Battery thresholds.
- NVD monitoring configuration.
- Sleep schedule.
- Dashboard authentication configuration.

## 16.2 LittleFS

LittleFS shall store:

- Reminder definitions.
- Reminder history.
- CVE alert history.
- Productivity statistics.
- Configuration backups.
- Optional diagnostic logs.

## 16.3 Storage Requirements

- Bound history size.
- Apply retention limits.
- Avoid unnecessary flash writes.
- Handle corrupted records gracefully.
- Provide configuration defaults after unrecoverable configuration corruption.

---

# 17. REST API

Suggested local endpoints:

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/api/status` | Device status |
| GET | `/api/battery` | Battery information |
| GET | `/api/personality` | Personality configuration |
| PUT | `/api/personality` | Update personality |
| GET | `/api/reminders` | List reminders |
| POST | `/api/reminders` | Create reminder |
| PUT | `/api/reminders/{id}` | Update reminder |
| DELETE | `/api/reminders/{id}` | Delete reminder |
| GET | `/api/productivity` | Productivity status |
| POST | `/api/productivity/start` | Start session |
| POST | `/api/productivity/stop` | Stop session |
| GET | `/api/cve` | CVE history |
| PUT | `/api/cve/config` | CVE configuration |
| GET | `/api/sleep` | Sleep configuration |
| PUT | `/api/sleep` | Update sleep configuration |
| GET | `/api/system` | System diagnostics |
| POST | `/api/system/restart` | Restart device |

State-changing endpoints shall require authentication.

Request payload sizes and input values shall be validated.

---

# 18. Celebration Engine

## 18.1 Triggers

- Five rapid taps.
- Pomodoro completion.
- Completion of all daily reminders.
- Special dates.
- Manual dashboard activation.
- Secret touch combination.

## 18.2 Animation

- Rapid blinking.
- Bouncing eyes.
- Pixel confetti.
- Excited expressions.
- Short congratulatory messages.

Celebration mode shall be bounded and interruptible.

No sound output is included in the current hardware baseline.

---

# 19. Power Management

The 300mAh battery requires power-conscious firmware design.

## 19.1 Power-Saving Measures

- Reduce OLED refreshes.
- Reduce idle animation frequency.
- Avoid unnecessary Wi-Fi scanning.
- Avoid unnecessary flash writes.
- Defer NVD requests when offline.
- Pause nonessential operations during sleep.
- Use suitable ESP32 power modes.

## 19.2 Operating Modes

| Mode | Behaviour |
|---|---|
| Active | Full functionality |
| Quiet | Reduced display activity |
| Sleep | Reduced activity and configurable network availability |
| Deep sleep | Maximum power saving; dashboard unavailable until wake-up |

Continuous dashboard availability requires Wi-Fi to remain active.

The firmware shall not claim continuous reachability during deep sleep.

Actual battery life shall be measured on the assembled device.

---

# 20. Security Requirements

- Protect stored Wi-Fi credentials.
- Require dashboard authentication.
- Validate all configuration input.
- Restrict network exposure to the local network by default.
- Use HTTPS with certificate validation for NVD.
- Avoid hardcoded universal passwords.
- Avoid logging sensitive information.
- Bound network request and response sizes.
- Protect against unauthorized configuration changes.
- Implement safe failure handling.

A future release may introduce signed OTA firmware updates and rollback protection.

---

# 21. Firmware Project Structure

```text
pikachu/
│
├── firmware/
│   ├── src/
│   │   ├── main.cpp
│   │   │
│   │   ├── core/
│   │   │   ├── PikachuCore.cpp
│   │   │   ├── EventManager.cpp
│   │   │   └── StateManager.cpp
│   │   │
│   │   ├── personality/
│   │   │   └── PersonalityEngine.cpp
│   │   │
│   │   ├── display/
│   │   │   ├── DisplayEngine.cpp
│   │   │   ├── AnimationManager.cpp
│   │   │   └── Expressions.cpp
│   │   │
│   │   ├── input/
│   │   │   └── TouchEngine.cpp
│   │   │
│   │   ├── services/
│   │   │   ├── ClockEngine.cpp
│   │   │   ├── ProductivityEngine.cpp
│   │   │   ├── ReminderEngine.cpp
│   │   │   ├── HydrationEngine.cpp
│   │   │   ├── SleepEngine.cpp
│   │   │   ├── BatteryMonitor.cpp
│   │   │   └── CVEMonitor.cpp
│   │   │
│   │   ├── network/
│   │   │   ├── WiFiManager.cpp
│   │   │   ├── WebServer.cpp
│   │   │   └── NVDClient.cpp
│   │   │
│   │   ├── storage/
│   │   │   └── StorageManager.cpp
│   │   │
│   │   └── hal/
│   │       ├── OLEDDriver.cpp
│   │       ├── TouchDriver.cpp
│   │       └── BatteryDriver.cpp
│   │
│   ├── include/
│   ├── data/
│   │   └── dashboard/
│   ├── test/
│   └── platformio.ini
│
├── documentation/
│   ├── SDD.md
│   ├── Hardware.md
│   └── API.md
│
└── README.md
```

---

# 22. Non-Functional Requirements

| Requirement | Target |
|---|---|
| Responsiveness | Immediate-feeling touch feedback |
| Reliability | Service failure must not crash the entire firmware |
| Memory | Bounded RAM and response buffers |
| Storage | Bounded persistent history |
| Connectivity | Automatic Wi-Fi recovery |
| Security | Authenticated local dashboard |
| Maintainability | Independent firmware modules |
| Extensibility | Future peripheral support |
| Power | Configurable low-power modes |
| Offline operation | Core features continue without internet |

---

# 23. Testing Strategy

## 23.1 Hardware Testing

- Confirm OLED SDA connection to D4/GPIO6.
- Confirm OLED SCL connection to D5/GPIO7.
- Confirm TTP233 OUT connection to D2/GPIO4.
- Verify OLED VCC and GND.
- Verify touch module VCC and GND.
- Verify I2C address.
- Verify OLED controller compatibility.
- Verify battery polarity.
- Verify battery measurement circuit.
- Verify charging safety.

## 23.2 Functional Testing

- OLED initialization.
- Pixel-art rendering.
- Animation transitions.
- Touch gesture recognition.
- Secret gesture recognition.
- Random personality.
- Clock synchronization.
- Pomodoro operation.
- Reminder execution.
- Hydration notifications.
- Sleep and wake-up.
- Battery monitoring every 30 minutes.
- CVE polling and deduplication.

## 23.3 Network Testing

- Initial provisioning.
- Incorrect Wi-Fi credentials.
- Wi-Fi disconnection.
- Reconnection.
- NTP unavailable.
- NVD unavailable.
- API timeout.
- Invalid API response.
- Dashboard authentication.
- Unauthorized requests.

## 23.4 Power Testing

- Active-mode current.
- Idle-mode current.
- Wi-Fi connected current.
- Wi-Fi scanning current.
- Display sleep current.
- Deep-sleep current.
- Battery discharge.
- Charging current and temperature.

## 23.5 Security Testing

- Unauthorized dashboard access.
- Invalid input.
- Oversized requests.
- Credential exposure.
- Session expiration.
- Malformed NVD responses.
- Repeated request abuse.

---

# 24. Implementation Roadmap

| Phase | Scope | Deliverable |
|---|---|---|
| 1 | Hardware validation | Verified hardware prototype |
| 2 | OLED, touch and personality | Interactive Pikachu |
| 3 | Wi-Fi and dashboard | Configurable device |
| 4 | Clock and productivity | Productivity assistant |
| 5 | Reminders and sleep | Reminder functionality |
| 6 | Battery monitoring | Battery-aware device |
| 7 | NVD integration | Cybersecurity notifications |
| 8 | Optimization and testing | Stable release |

## Phase 1 – Hardware Validation

- Verify OLED controller.
- Verify I2C communication.
- Verify actual GPIO connections.
- Verify touch input.
- Inspect soldering.
- Verify battery polarity.
- Verify battery charging safety.
- Verify battery measurement capability.

## Phase 2 – Core Firmware

- Initialize ESP32-C3.
- Initialize OLED using D4 and D5.
- Initialize touch sensor using D2.
- Implement Display Engine.
- Implement Event Manager.
- Implement Personality Engine.
- Implement animation library.

## Phase 3 – Connectivity

- Implement Wi-Fi provisioning.
- Implement reconnection.
- Implement local web server.
- Implement authentication.
- Implement REST API.
- Implement persistent settings.

## Phase 4 – Productivity

- Implement NTP.
- Implement clock.
- Implement stopwatch.
- Implement countdown.
- Implement Pomodoro.
- Implement productivity statistics.

## Phase 5 – Reminders

- Implement reminder scheduler.
- Implement hydration engine.
- Implement snooze and acknowledgement.
- Implement sleep schedule.
- Implement wake-up animation.

## Phase 6 – Battery

- Validate voltage sensing.
- Implement 30-minute monitoring.
- Implement percentage estimation.
- Implement low and critical warnings.
- Validate power consumption.

## Phase 7 – CVE

- Implement NVD API client.
- Implement watchlist.
- Implement incremental retrieval.
- Implement severity filtering.
- Implement deduplication.
- Implement OLED alerts.
- Implement dashboard history.

## Phase 8 – Release

- Optimize memory.
- Optimize power.
- Perform long-running tests.
- Test recovery.
- Finalize documentation.
- Finalize enclosure and firmware.

---

# 25. Acceptance Criteria

The initial complete release shall be considered successful when:

1. Pikachu boots reliably using the selected hardware.
2. OLED initializes using the confirmed D4/D5 signal connections.
3. TTP233 touch input is recognized through D2.
4. Randomized expressions work.
5. Touch gestures work without blocking other services.
6. Wi-Fi provisioning operates without a serial connection.
7. Local dashboard requires authentication.
8. Clock and productivity features operate.
9. Reminders persist across restarts.
10. Hydration reminders operate on the configured schedule.
11. Sleep behaviour follows configured notification policies.
12. Battery monitoring runs every 30 minutes through a verified measurement path.
13. Battery alerts operate at configured thresholds.
14. NVD monitoring runs on the configured schedule.
15. Critical and High CVEs are deduplicated and displayed.
16. Core functionality continues when internet access is unavailable.
17. Power consumption is measured and documented.
18. No AI or chatbot dependency exists.

---

# 26. Future Hardware Expansion

Optional future components:

- DS3231 RTC for offline timekeeping.
- RGB LED for notification colours.
- MPU6050 for motion detection.
- Speaker for notification sounds.

These components are not part of the current hardware baseline.

Any future hardware addition must be evaluated against GPIO availability, power consumption, enclosure space and memory requirements.

---

# 27. Final Architecture Decisions

The following decisions establish the Pikachu implementation baseline.

| Area | Final Decision |
|---|---|
| Microcontroller | Seeed Studio XIAO ESP32-C3 |
| Display | Robocraze 0.91-inch Blue OLED |
| Display resolution | 128 × 32 |
| Display interface | I2C |
| OLED SDA | D4 / GPIO6 |
| OLED SCL | D5 / GPIO7 |
| Touch sensor | TTP233 |
| Touch signal | D2 / GPIO4 |
| Battery | 3.7V 300mAh Li-Po |
| Personality | Randomized, weighted moods |
| Touch | Tap, double tap, triple tap and secret combinations |
| Clock | NTP-based |
| Productivity | Stopwatch, countdown and Pomodoro |
| Reminders | Custom and recurring |
| Hydration | Default 60-minute interval |
| Battery monitoring | Every 30 minutes |
| CVE source | NVD API v2.0 |
| CVE interval | Every 6 hours |
| CVE severity | Critical and High |
| Connectivity | Wi-Fi provisioning and local dashboard |
| Storage | NVS and LittleFS |
| Firmware approach | Modular, event-driven |
| AI | Excluded |

## Final Statement

Pikachu shall be developed as an independent, locally configurable and power-aware ESP32-C3 desktop companion.

The hardware baseline is the XIAO ESP32-C3, Robocraze 0.91-inch 128 × 32 blue OLED, TTP233 touch sensor and 300mAh Li-Po battery.

The confirmed signal connections are OLED SDA to D4, OLED SCL to D5 and TTP233 output to D2.

The display shall use a dedicated 128 × 32 rendering architecture. All application services shall operate independently through the event manager.

Battery measurement, battery charging and exact OLED controller compatibility remain subject to physical hardware verification.

This document is the functional and architectural baseline for firmware implementation.

