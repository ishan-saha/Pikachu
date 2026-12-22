#pragma once
#include "core/Config.h"

enum class SleepReason : uint8_t { Awake, Manual, Scheduled, Inactivity };
const char* sleepReasonName(SleepReason r);

/** Inactivity sleep is an estimate from lack of touch, not physiological sleep detection. */
class SleepEngine {
public:
    enum class Change : uint8_t { None, Entered, Exited };
    void begin(const SleepConfig* cfg, uint32_t now) { cfg_ = cfg; lastActivity_ = now; }
    Change update(uint32_t now, time_t wall);
    void sleepNow(SleepReason r) { reason_ = r; }
    void wake(uint32_t now);
    void activity(uint32_t now) { lastActivity_ = now; }
    bool asleep() const { return reason_ != SleepReason::Awake; }
    SleepReason reason() const { return reason_; }
    uint32_t idleMs(uint32_t now) const { return now - lastActivity_; }
    /** Seconds until the scheduled wake time, or 0 when no schedule applies. */
    uint32_t secondsToWake(time_t wall) const;
    static bool inWindow(const SleepConfig& c, time_t wall);

private:
    static constexpr uint32_t GRACE_MS = 5UL * 60000UL;  // stay up this long after a touch at night
    const SleepConfig* cfg_ = nullptr;
    SleepReason reason_ = SleepReason::Awake, reported_ = SleepReason::Awake;
    uint32_t lastActivity_ = 0;
    bool wasInWindow_ = false;
};
