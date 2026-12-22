#pragma once
#include "core/Config.h"

/**
 * Non-blocking gesture state machine. Feed it the raw pin level every loop.
 *
 * Overlap rules: a tap group is only interpreted once tapGapMs passes without another
 * touch, so 5 taps never also produce single/double/triple. Seven taps fire at once.
 * A 2 s press waits comboMs after release, in case a double tap follows it.
 */
class TouchEngine {
public:
    void begin(const TouchConfig* cfg) { cfg_ = cfg; }
    Gesture update(bool level, uint32_t now);
    bool pressed() const { return stable_; }
    /** Progress 0-100 of the current hold toward the very-long press, 0 for short touches. */
    uint8_t holdPercent(uint32_t now) const;
    /** True once per debounced press. */
    bool takePressEdge() { bool e = edge_; edge_ = false; return e; }
    /** Ignore the rest of the current touch and forget buffered taps. */
    void cancel() { consumed_ = stable_; taps_ = 0; longPending_ = false; pairPending_ = false; }

private:
    const TouchConfig* cfg_ = nullptr;
    bool raw_ = false, stable_ = false, edge_ = false, consumed_ = false;
    bool longPending_ = false, pairPending_ = false;
    uint32_t rawAt_ = 0, pressedAt_ = 0, releasedAt_ = 0, longAt_ = 0, pairAt_ = 0, groupStart_ = 0;
    uint8_t taps_ = 0;
    Gesture queued_ = Gesture::None;
    Gesture onRelease(uint32_t now);
    Gesture closeGroup(uint32_t now);
};
