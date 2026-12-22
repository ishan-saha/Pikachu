#pragma once
#include <stdint.h>
#include <time.h>

enum class Expression : uint8_t {
    Happy, Curious, Sleepy, Mischievous, Playful, Grumpy,   // the six weighted moods come first
    Excited, Shy, Thinking, Connecting, Alert, Celebration, Count
};
constexpr uint8_t MOOD_COUNT = 6;
const char* expressionName(Expression e);
bool expressionFromName(const char* name, Expression& out);

enum class DisplayMode : uint8_t {
    Personality, Clock, Battery, Reminder, Hydration, Productivity, Cve,
    Sleep, Provisioning, Celebration, Diagnostics, Menu, Message
};

enum class Gesture : uint8_t {
    None, Single, Double, Triple, FiveTap, SevenTap, LongPress, VeryLongPress,
    SuperHappy,     // 3 taps + long press
    SecretWink,     // 2 taps, pause, 2 taps
    MischiefCombo,  // long press + double tap
    Diagnostics     // 4 taps + long press
};

// Wrap-safe "has `at` been reached" for millis() values.
inline bool reached(uint32_t now, uint32_t at) { return (int32_t)(now - at) >= 0; }

// Wall-clock time is only trusted once NTP has set it (anything after 2024-01-01).
constexpr time_t MIN_VALID_TIME = 1704067200;
inline bool timeValid(time_t t) { return t >= MIN_VALID_TIME; }

// Day number in local time; changes exactly at local midnight.
int32_t localDay(time_t t);
