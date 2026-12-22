#include "services/SleepEngine.h"

const char* sleepReasonName(SleepReason r) {
    static const char* const N[] = {"awake", "manual", "scheduled", "inactivity"};
    return N[(uint8_t)r];
}

bool SleepEngine::inWindow(const SleepConfig& c, time_t wall) {
    if (!c.scheduled || !timeValid(wall) || c.bedMinute == c.wakeMinute) return false;
    struct tm lt;
    localtime_r(&wall, &lt);
    int m = lt.tm_hour * 60 + lt.tm_min;
    auto active = [&](int wday) { return c.days >> wday & 1; };
    if (c.bedMinute < c.wakeMinute) return m >= c.bedMinute && m < c.wakeMinute && active(lt.tm_wday);
    if (m >= c.bedMinute) return active(lt.tm_wday);
    return m < c.wakeMinute && active((lt.tm_wday + 6) % 7);   // began last night
}

void SleepEngine::wake(uint32_t now) {
    reason_ = SleepReason::Awake;
    lastActivity_ = now;
}

SleepEngine::Change SleepEngine::update(uint32_t now, time_t wall) {
    bool in = inWindow(*cfg_, wall);
    if (asleep()) {
        bool morning = wasInWindow_ && !in;   // also ends a manual sleep started before bedtime
        if (morning || (reason_ == SleepReason::Scheduled && !in)) wake(now);
    } else if (in && idleMs(now) >= GRACE_MS) {
        reason_ = SleepReason::Scheduled;
    } else if (cfg_->inactivityMin && idleMs(now) >= (uint32_t)cfg_->inactivityMin * 60000UL) {
        reason_ = SleepReason::Inactivity;
    }
    wasInWindow_ = in;

    bool was = reported_ != SleepReason::Awake;
    reported_ = reason_;
    if (was == asleep()) return Change::None;
    return asleep() ? Change::Entered : Change::Exited;
}

uint32_t SleepEngine::secondsToWake(time_t wall) const {
    if (!cfg_->scheduled || !timeValid(wall)) return 0;
    struct tm lt;
    localtime_r(&wall, &lt);
    int32_t s = (int32_t)cfg_->wakeMinute * 60 - (lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec);
    return s > 0 ? s : s + 86400;
}
