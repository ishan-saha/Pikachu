#pragma once
#include "core/Config.h"

class HydrationEngine {
public:
    void begin(const HydrationConfig* cfg, uint32_t now) { cfg_ = cfg; restart(now); }
    void restart(uint32_t now) { left_ = intervalMs(); last_ = now; due_ = false; }
    /** Counts down only while awake. Returns true when a reminder becomes due. */
    bool update(uint32_t now, bool paused);
    void acknowledge(uint32_t now) { restart(now); }
    void snooze(uint32_t now) { left_ = (uint32_t)cfg_->snoozeMin * 60000UL; last_ = now; due_ = false; }
    bool due() const { return due_; }
    uint32_t secondsLeft() const { return due_ ? 0 : left_ / 1000; }

private:
    const HydrationConfig* cfg_ = nullptr;
    uint32_t left_ = 0, last_ = 0;
    bool due_ = false;
    uint32_t intervalMs() const { return (uint32_t)cfg_->intervalMin * 60000UL; }
};
