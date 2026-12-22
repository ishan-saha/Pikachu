#pragma once
#include "core/Config.h"

enum class PomodoroPhase : uint8_t { Idle, Focus, ShortBreak, LongBreak };
const char* phaseName(PomodoroPhase p);

struct DayStats { int32_t day; uint16_t focusMin; uint8_t pomodoros, reminders, hydration; };

class ProductivityEngine {
public:
    static constexpr size_t MAX_DAYS = 30;
    enum Signal : uint8_t { NothingDue = 0, PhaseComplete = 1, CountdownDone = 2 };

    void begin(const ProductivityConfig* cfg) { cfg_ = cfg; }
    uint8_t update(uint32_t now, time_t wall);   // Signal bitmask

    void startPomodoro(uint32_t now);
    void nextPhase(uint32_t now);                // continue when auto-advance is off
    void stopPomodoro();
    void startStopwatch(uint32_t now);
    void stopStopwatch(uint32_t now);
    void resetStopwatch();
    bool startCountdown(uint32_t now, uint32_t seconds);
    void stopCountdown() { countdownOn_ = false; }
    void setFocusMode(bool on) { manualFocus_ = on; }

    bool focusing() const;                        // quiets ordinary notifications
    bool manualFocus() const { return manualFocus_; }
    PomodoroPhase phase() const { return phase_; }
    PomodoroPhase completed() const { return completed_; }
    bool waiting() const { return waiting_; }
    uint8_t cycle() const { return cycle_; }
    uint32_t phaseLeft(uint32_t now) const;       // seconds
    bool stopwatchRunning() const { return swOn_; }
    uint32_t stopwatchMs(uint32_t now) const { return swAcc_ + (swOn_ ? now - swStart_ : 0); }
    bool countdownRunning() const { return countdownOn_; }
    uint32_t countdownLeft(uint32_t now) const;
    bool anyActive() const { return phase_ != PomodoroPhase::Idle || swOn_ || countdownOn_; }

    DayStats& today(time_t wall);
    const DayStats* todayOrNull(time_t wall) const;
    void write(JsonArray out) const;
    void read(JsonArrayConst in);
    bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }
    void touchStats() { dirty_ = true; }

private:
    const ProductivityConfig* cfg_ = nullptr;
    PomodoroPhase phase_ = PomodoroPhase::Idle, completed_ = PomodoroPhase::Idle;
    bool waiting_ = false, manualFocus_ = false, swOn_ = false, countdownOn_ = false, dirty_ = false;
    uint8_t cycle_ = 0;
    uint32_t phaseEnd_ = 0, phaseMs_ = 0, swStart_ = 0, swAcc_ = 0, countdownEnd_ = 0;
    DayStats days_[MAX_DAYS] = {};
    size_t dayCount_ = 0;
    DayStats scratch_ = {};                       // used before the clock is set
    void enter(PomodoroPhase p, uint32_t now);
};
