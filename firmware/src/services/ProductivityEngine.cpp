#include "services/ProductivityEngine.h"

const char* phaseName(PomodoroPhase p) {
    switch (p) {
        case PomodoroPhase::Focus: return "focus";
        case PomodoroPhase::ShortBreak: return "shortBreak";
        case PomodoroPhase::LongBreak: return "longBreak";
        default: return "idle";
    }
}

void ProductivityEngine::enter(PomodoroPhase p, uint32_t now) {
    uint32_t min = p == PomodoroPhase::Focus ? cfg_->focusMin : p == PomodoroPhase::ShortBreak ? cfg_->shortMin : cfg_->longMin;
    phase_ = p;
    phaseMs_ = min * 60000UL;
    phaseEnd_ = now + phaseMs_;
    waiting_ = false;
}

void ProductivityEngine::startPomodoro(uint32_t now) {
    if (waiting_) return nextPhase(now);
    cycle_ = 0;
    enter(PomodoroPhase::Focus, now);
}
void ProductivityEngine::nextPhase(uint32_t now) {
    if (completed_ == PomodoroPhase::Focus)
        enter(cycle_ % cfg_->cyclesBeforeLong ? PomodoroPhase::ShortBreak : PomodoroPhase::LongBreak, now);
    else
        enter(PomodoroPhase::Focus, now);
}
void ProductivityEngine::stopPomodoro() { phase_ = PomodoroPhase::Idle; waiting_ = false; }

uint8_t ProductivityEngine::update(uint32_t now, time_t wall) {
    uint8_t signals = NothingDue;
    if (phase_ != PomodoroPhase::Idle && !waiting_ && reached(now, phaseEnd_)) {
        completed_ = phase_;
        if (phase_ == PomodoroPhase::Focus) {
            cycle_++;
            DayStats& d = today(wall);
            d.pomodoros++;
            d.focusMin += phaseMs_ / 60000;
            dirty_ = true;
        }
        if (cfg_->autoAdvance) nextPhase(now);
        else waiting_ = true;
        signals |= PhaseComplete;
    }
    if (countdownOn_ && reached(now, countdownEnd_)) { countdownOn_ = false; signals |= CountdownDone; }
    return signals;
}

uint32_t ProductivityEngine::phaseLeft(uint32_t now) const {
    if (phase_ == PomodoroPhase::Idle || waiting_ || reached(now, phaseEnd_)) return 0;
    return (phaseEnd_ - now + 999) / 1000;
}
uint32_t ProductivityEngine::countdownLeft(uint32_t now) const {
    return countdownOn_ && !reached(now, countdownEnd_) ? (countdownEnd_ - now + 999) / 1000 : 0;
}
bool ProductivityEngine::focusing() const {
    return manualFocus_ || (cfg_->focusQuiet && phase_ == PomodoroPhase::Focus && !waiting_);
}

void ProductivityEngine::startStopwatch(uint32_t now) { if (!swOn_) { swOn_ = true; swStart_ = now; } }
void ProductivityEngine::stopStopwatch(uint32_t now) { swAcc_ = stopwatchMs(now); swOn_ = false; }
void ProductivityEngine::resetStopwatch() { swAcc_ = 0; swOn_ = false; }
bool ProductivityEngine::startCountdown(uint32_t now, uint32_t s) {
    if (!s || s > 86400) return false;
    countdownEnd_ = now + s * 1000;
    return countdownOn_ = true;
}

DayStats& ProductivityEngine::today(time_t wall) {
    if (!timeValid(wall)) return scratch_;
    int32_t d = localDay(wall);
    if (dayCount_ && days_[dayCount_ - 1].day == d) return days_[dayCount_ - 1];
    if (dayCount_ == MAX_DAYS) {
        for (size_t i = 1; i < MAX_DAYS; i++) days_[i - 1] = days_[i];
        dayCount_--;
    }
    // Work done before the first NTP sync counts toward the first known day.
    DayStats& s = days_[dayCount_++] = scratch_;
    scratch_ = {};
    s.day = d;
    return s;
}
const DayStats* ProductivityEngine::todayOrNull(time_t wall) const {
    if (!timeValid(wall)) return &scratch_;
    return dayCount_ && days_[dayCount_ - 1].day == localDay(wall) ? &days_[dayCount_ - 1] : nullptr;
}
void ProductivityEngine::write(JsonArray out) const {
    for (size_t i = 0; i < dayCount_; i++) {
        JsonObject o = out.add<JsonObject>();
        o["day"] = days_[i].day;
        o["focusMin"] = days_[i].focusMin;
        o["pomodoros"] = days_[i].pomodoros;
        o["reminders"] = days_[i].reminders;
        o["hydration"] = days_[i].hydration;
    }
}
void ProductivityEngine::read(JsonArrayConst in) {
    dayCount_ = 0;
    for (JsonObjectConst o : in) {
        int32_t day = o["day"] | 0;
        if (dayCount_ == MAX_DAYS || day <= 0 || (dayCount_ && day <= days_[dayCount_ - 1].day)) continue;
        days_[dayCount_++] = {day, o["focusMin"] | (uint16_t)0, o["pomodoros"] | (uint8_t)0,
                              o["reminders"] | (uint8_t)0, o["hydration"] | (uint8_t)0};
    }
}
