#pragma once
#include "core/Config.h"

class PersonalityEngine {
public:
    using Random = uint32_t (*)();
    void begin(const PersonalityConfig* cfg, Random rnd, uint32_t now);
    void update(uint32_t now, time_t wall);
    /** Pick another random mood; never repeats the current one. */
    void next(uint32_t now, time_t wall);
    /** Dashboard selection. Persists while randomization is off. */
    void select(Expression e, uint32_t now);
    /** Short-lived reaction that overlays the mood. */
    void react(Expression e, uint32_t now, uint32_t ms);
    Expression mood() const { return mood_; }
    Expression current(uint32_t now) const;
    /** Effective weight after the time-of-day adjustment. */
    static uint32_t weightFor(const PersonalityConfig& c, uint8_t mood, int hour);

private:
    const PersonalityConfig* cfg_ = nullptr;
    Random rnd_ = nullptr;
    Expression mood_ = Expression::Happy, reaction_ = Expression::Happy;
    uint32_t nextAt_ = 0, reactUntil_ = 0;
    bool reacting_ = false;
    void schedule(uint32_t now);
};
