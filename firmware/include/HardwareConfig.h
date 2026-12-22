#pragma once
// Central hardware pin definitions (SDD 2.5).

// OLED I2C
#define OLED_SDA       6      // D4
#define OLED_SCL       7      // D5
#define OLED_ADDRESS   0x3C   // expected; confirmed by the boot-time I2C scan

// Capacitive touch sensor (TTP233/TTP223 style: output HIGH while touched)
#define TOUCH_PIN      4      // D2

// OLED resolution
#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  32
#define OLED_RESET     -1

// Battery sensing. The XIAO ESP32-C3 does not route VBAT to an ADC pin, so this
// stays disabled (-1) until an external divider is fitted and verified (SDD 12.6).
#ifndef BATTERY_SENSE_PIN
#define BATTERY_SENSE_PIN -1
#endif
// VBAT / V(pin). Two equal resistors give 2.0. Trim against a multimeter.
#ifndef BATTERY_DIVIDER_RATIO
#define BATTERY_DIVIDER_RATIO 2.0f
#endif

#define FIRMWARE_VERSION "1.0.0"
