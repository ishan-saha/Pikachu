#include "core/StateManager.h"

void StateManager::raise(Notice n, uint32_t now) {
    raised_ |= flag(n);
    raisedAt_[(size_t)n] = now;
}
void StateManager::clear(Notice n) { raised_ &= ~flag(n); }

void StateManager::update(uint32_t now) {
    auto expire = [&](Notice n, uint32_t ms) {
        if (pending(n) && now - raisedAt_[(size_t)n] >= ms) clear(n);
    };
    expire(Notice::Summary, 60000);
    expire(Notice::Pomodoro, 60000);
    expire(Notice::Countdown, 120000);
    expire(Notice::BatteryLow, 60000);
    if (until_ && reached(now, until_)) home();
}

bool StateManager::allowed(Notice n, bool asleep, bool focus, const SleepConfig& p) {
    if (n == Notice::BatteryCritical) return true;
    if (asleep) {
        if (n == Notice::CveCritical) return p.allowCriticalCve;
        if (n == Notice::Reminder) return p.allowReminders;
        return false;
    }
    if (focus) return n == Notice::Reminder || n == Notice::CveCritical || n == Notice::Pomodoro || n == Notice::Countdown;
    return true;
}

// Unanswered notices fill the screen for a minute, then return for 10 s in every minute.
bool StateManager::onScreen(uint32_t age) { return age < 60000 || age % 60000 < 10000; }

Notice StateManager::visible(uint32_t now, bool asleep, bool focus, const SleepConfig& p) const {
    for (uint8_t i = (uint8_t)Notice::Count - 1; i > 0; i--) {
        Notice n = (Notice)i;
        if (pending(n) && allowed(n, asleep, focus, p) && onScreen(now - raisedAt_[i])) return n;
    }
    return Notice::None;
}

void StateManager::show(DisplayMode m, uint32_t now, uint32_t durationMs) {
    mode_ = m;
    until_ = durationMs ? now + durationMs : 0;
    if (durationMs && !until_) until_ = 1;
}
