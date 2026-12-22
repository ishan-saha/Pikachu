#pragma once
#include "core/Config.h"

enum class BatteryState : uint8_t { Unavailable, Normal, Low, Critical };
const char* batteryStateName(BatteryState s);

struct BatterySample { time_t at; uint16_t mv; uint8_t pct; };

class BatteryMonitor {
public:
    static constexpr uint32_t INTERVAL_MS = 30UL * 60000UL;
    static constexpr size_t HISTORY = 48;        // 24 hours
    void begin(const BatteryConfig* cfg, bool supported) { cfg_ = cfg; supported_ = supported; }
    bool supported() const { return supported_; }
    bool due(uint32_t now) const { return supported_ && (!measured_ || now - last_ >= INTERVAL_MS); }
    /** Accepts a filtered voltage; implausible values are rejected. Returns true on a worse state. */
    bool submit(uint16_t mv, uint32_t now, time_t wall);
    BatteryState state() const { return state_; }
    uint8_t percent() const { return pct_; }
    uint16_t millivolts() const { return mv_; }
    time_t measuredAt() const { return at_; }
    size_t historyCount() const { return n_; }
    const BatterySample& sample(size_t i) const { return hist_[(start_ + i) % HISTORY]; }
    /** Approximate resting-voltage curve for a single Li-Po cell. */
    static uint8_t estimate(uint16_t mv);

private:
    const BatteryConfig* cfg_ = nullptr;
    bool supported_ = false, measured_ = false;
    BatteryState state_ = BatteryState::Unavailable;
    uint16_t mv_ = 0; uint8_t pct_ = 0;
    uint32_t last_ = 0; time_t at_ = 0;
    BatterySample hist_[HISTORY]; size_t start_ = 0, n_ = 0;
};
