#pragma once
#include <ArduinoJson.h>
#include "core/Types.h"

constexpr size_t MAX_WATCH_ITEMS = 24;
constexpr size_t MAX_SPECIAL_DATES = 8;

struct WatchItem {
    char name[24];
    char cpe[72];      // "vendor:product" prefixes separated by '|'
    char keyword[48];  // whole-word description matches separated by '|'
    bool enabled;
};
struct SpecialDate { uint8_t month, day; char label[20]; };

struct PersonalityConfig {
    bool randomized = true;
    uint8_t weights[MOOD_COUNT] = {35, 20, 15, 10, 10, 10};  // order of Expression
    bool timeBased = true;
    uint16_t idleSeconds = 20;      // mean time between mood changes
};
struct TouchConfig {
    uint16_t debounceMs = 30, tapGapMs = 350, longMs = 2000, veryLongMs = 5000, comboMs = 900;
    bool secrets = true;
};
struct ClockConfig { char tz[48] = "IST-5:30"; bool use24h = true; char ntp[48] = "pool.ntp.org"; };
struct ProductivityConfig {
    uint16_t focusMin = 25, shortMin = 5, longMin = 15;
    uint8_t cyclesBeforeLong = 4;
    bool autoAdvance = true, focusQuiet = true;
    int16_t summaryMinute = 18 * 60;   // local minute of day, -1 = off
};
struct HydrationConfig { bool enabled = true; uint16_t intervalMin = 60; uint8_t snoozeMin = 10; };
struct SleepConfig {
    bool scheduled = false;
    uint16_t bedMinute = 23 * 60, wakeMinute = 7 * 60;
    uint8_t days = 0x7F;               // bit 0 = Sunday; the day bedtime falls on
    uint16_t inactivityMin = 0;        // 0 = off
    bool allowCriticalCve = true, allowReminders = false;
    bool wifiInSleep = true, deepSleep = false;
};
struct BatteryConfig { uint8_t lowPct = 20, criticalPct = 10; };
struct CveConfig { bool enabled = true; uint8_t intervalHours = 6; char apiKey[40] = ""; };
struct DisplayConfig { uint8_t brightness = 128; uint16_t quietAfterMin = 10; };

struct Config {
    PersonalityConfig personality;
    TouchConfig touch;
    ClockConfig clock;
    ProductivityConfig productivity;
    HydrationConfig hydration;
    SleepConfig sleep;
    BatteryConfig battery;
    CveConfig cve;
    DisplayConfig display;
    WatchItem watch[MAX_WATCH_ITEMS];
    uint8_t watchCount = 0;
    SpecialDate dates[MAX_SPECIAL_DATES];
    uint8_t dateCount = 0;

    Config() { loadDefaultWatchlist(); }
    void loadDefaultWatchlist();
};

namespace ConfigCodec {
/** Sections: personality, touch, clock, productivity, hydration, sleep, battery, cve, display, dates. */
extern const char* const SECTIONS[];
extern const size_t SECTION_COUNT;
bool isSection(const char* name);
/** `secrets` includes the NVD API key: true only for NVS, never for the API or backups. */
void write(const Config& c, const char* section, JsonObject out, bool secrets);
/**
 * Validates and applies the fields present in `in`. On failure `c` is left untouched
 * and `error` names the offending field.
 */
bool read(Config& c, const char* section, JsonObjectConst in, const char*& error);
void writeAll(const Config& c, JsonObject out, bool secrets);
bool readAll(Config& c, JsonObjectConst in, const char*& error);
}

/** Copies UTF-8 text with truncation on a character boundary; control characters become spaces. */
void copyText(char* dst, size_t size, const char* src);
