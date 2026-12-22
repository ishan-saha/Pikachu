#include "services/BatteryMonitor.h"

const char* batteryStateName(BatteryState s) {
    static const char* const N[] = {"unavailable", "normal", "low", "critical"};
    return N[(uint8_t)s];
}

uint8_t BatteryMonitor::estimate(uint16_t mv) {
    static const uint16_t CURVE[][2] = {{3300, 0}, {3500, 5}, {3600, 10}, {3680, 20}, {3740, 30}, {3770, 40},
        {3800, 50}, {3870, 60}, {3950, 70}, {4020, 80}, {4100, 90}, {4180, 100}};
    constexpr size_t N = sizeof(CURVE) / sizeof(CURVE[0]);
    if (mv <= CURVE[0][0]) return 0;
    for (size_t i = 1; i < N; i++)
        if (mv < CURVE[i][0])
            return CURVE[i - 1][1] + (uint32_t)(mv - CURVE[i - 1][0]) * (CURVE[i][1] - CURVE[i - 1][1]) / (CURVE[i][0] - CURVE[i - 1][0]);
    return 100;
}

bool BatteryMonitor::submit(uint16_t mv, uint32_t now, time_t wall) {
    measured_ = true;
    last_ = now;
    BatteryState before = state_;
    if (mv < 2500 || mv > 4500) {           // divider missing or disconnected: do not invent a figure
        state_ = BatteryState::Unavailable;
        return false;
    }
    mv_ = mv;
    pct_ = estimate(mv);
    at_ = wall;
    // Two points of hysteresis stop the state flapping around a threshold.
    uint8_t low = cfg_->lowPct + (before >= BatteryState::Low ? 2 : 0);
    uint8_t critical = cfg_->criticalPct + (before == BatteryState::Critical ? 2 : 0);
    state_ = pct_ < critical ? BatteryState::Critical : pct_ < low ? BatteryState::Low : BatteryState::Normal;

    hist_[(start_ + n_) % HISTORY] = {wall, mv, pct_};
    if (n_ < HISTORY) n_++; else start_ = (start_ + 1) % HISTORY;
    return state_ > before && state_ >= BatteryState::Low;
}
