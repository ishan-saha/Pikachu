#pragma once
#include "core/Config.h"

/**
 * Pending notification kinds, lowest to highest priority. Each kind is a flag, not a
 * queue entry; the owning engine keeps the individual records. The set is therefore
 * bounded by construction and a critical notice can never be evicted.
 */
enum class Notice : uint8_t {
    None, Summary, Pomodoro, Countdown, Hydration, BatteryLow, CveHigh, Reminder, CveCritical, BatteryCritical, Count
};

class StateManager {
public:
    void raise(Notice n, uint32_t now);
    void clear(Notice n);
    bool pending(Notice n) const { return raised_ & flag(n); }
    uint16_t pendingMask() const { return raised_; }

    /** Expires short-lived notices. */
    void update(uint32_t now);
    /** Highest-priority notice that may be on screen now, honouring sleep and focus policy. */
    Notice visible(uint32_t now, bool asleep, bool focus, const SleepConfig& policy) const;
    static bool allowed(Notice n, bool asleep, bool focus, const SleepConfig& policy);

    /** Temporary full-screen mode that falls back to Personality when it expires. */
    void show(DisplayMode m, uint32_t now, uint32_t durationMs);
    void home() { mode_ = DisplayMode::Personality; until_ = 0; }
    DisplayMode mode() const { return mode_; }

private:
    static uint16_t flag(Notice n) { return 1u << (uint8_t)n; }
    static bool onScreen(uint32_t age);
    uint16_t raised_ = 0;
    uint32_t raisedAt_[(size_t)Notice::Count] = {};
    DisplayMode mode_ = DisplayMode::Personality;
    uint32_t until_ = 0;
};
