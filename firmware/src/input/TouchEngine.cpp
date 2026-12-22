#include "input/TouchEngine.h"

Gesture TouchEngine::update(bool level, uint32_t now) {
    if (queued_ != Gesture::None) { Gesture g = queued_; queued_ = Gesture::None; return g; }

    if (level != raw_) { raw_ = level; rawAt_ = now; }
    if (raw_ != stable_ && now - rawAt_ >= cfg_->debounceMs) {
        stable_ = raw_;
        if (!stable_) return onRelease(now);
        edge_ = true;
        pressedAt_ = now;
        if (!taps_) groupStart_ = now;
    }

    if (stable_) {
        if (consumed_) return Gesture::None;
        uint32_t held = now - pressedAt_;
        if (cfg_->secrets && held >= cfg_->longMs && (taps_ == 3 || taps_ == 4)) {
            Gesture g = taps_ == 3 ? Gesture::SuperHappy : Gesture::Diagnostics;
            consumed_ = true; taps_ = 0; longPending_ = false;
            return g;
        }
        if (held >= cfg_->veryLongMs) {
            consumed_ = true; taps_ = 0; longPending_ = false;
            return Gesture::VeryLongPress;
        }
        return Gesture::None;
    }

    if (taps_) {
        if (now - releasedAt_ >= cfg_->tapGapMs) return closeGroup(now);
    } else if (longPending_ && now - longAt_ >= cfg_->comboMs) {
        longPending_ = false;
        return Gesture::LongPress;
    }
    return Gesture::None;
}

Gesture TouchEngine::onRelease(uint32_t now) {
    if (consumed_) { consumed_ = false; return Gesture::None; }
    if (now - pressedAt_ >= cfg_->longMs) {
        taps_ = 0;
        pairPending_ = false;
        bool hadLong = longPending_;
        longPending_ = cfg_->secrets;   // wait for a possible double tap
        longAt_ = now;
        return hadLong || !cfg_->secrets ? Gesture::LongPress : Gesture::None;
    }
    releasedAt_ = now;
    if (++taps_ < 7) return Gesture::None;
    taps_ = 0;
    longPending_ = pairPending_ = false;
    return Gesture::SevenTap;
}

Gesture TouchEngine::closeGroup(uint32_t now) {
    uint8_t n = taps_;
    taps_ = 0;
    bool pair = pairPending_ && groupStart_ - pairAt_ <= cfg_->comboMs;
    pairPending_ = false;

    Gesture g = Gesture::None;
    switch (n) {
        case 1: g = Gesture::Single; break;
        case 2:
            if (longPending_) { longPending_ = false; return Gesture::MischiefCombo; }
            if (pair) return Gesture::SecretWink;
            pairPending_ = cfg_->secrets;
            pairAt_ = now;
            g = Gesture::Double;
            break;
        case 3: g = Gesture::Triple; break;
        case 5: case 6: g = Gesture::FiveTap; break;
        default: break;   // four taps only mean something before a long press
    }
    if (longPending_) { longPending_ = false; queued_ = g; return Gesture::LongPress; }
    return g;
}

uint8_t TouchEngine::holdPercent(uint32_t now) const {
    if (!stable_ || consumed_ || now - pressedAt_ < 600) return 0;
    uint32_t p = (now - pressedAt_) * 100 / cfg_->veryLongMs;
    return p > 100 ? 100 : p;
}
