#include "personality/PersonalityEngine.h"

void PersonalityEngine::begin(const PersonalityConfig* cfg, Random rnd, uint32_t now) {
    cfg_ = cfg;
    rnd_ = rnd;
    schedule(now);
}

void PersonalityEngine::schedule(uint32_t now) {
    uint32_t base = (uint32_t)cfg_->idleSeconds * 1000;
    nextAt_ = now + base / 2 + rnd_() % (base + 1);   // 0.5x to 1.5x, so changes feel irregular
}

uint32_t PersonalityEngine::weightFor(const PersonalityConfig& c, uint8_t mood, int hour) {
    uint32_t w = (uint32_t)c.weights[mood] * 10;
    if (!c.timeBased || hour < 0) return w;
    Expression e = (Expression)mood;
    if (hour >= 5 && hour < 12) {                       // morning: energetic and happy
        if (e == Expression::Happy) return w * 2;
        if (e == Expression::Sleepy) return w / 2;
    } else if (hour >= 12 && hour < 17) {               // afternoon: curious and playful
        if (e == Expression::Curious || e == Expression::Playful) return w * 2;
    } else if (hour >= 17 && hour < 22) {               // evening: relaxed
        if (e == Expression::Mischievous || e == Expression::Grumpy) return w / 2;
        if (e == Expression::Sleepy) return w * 3 / 2;
    } else if (e == Expression::Sleepy) {               // night
        return w * 5;
    }
    return w;
}

void PersonalityEngine::next(uint32_t now, time_t wall) {
    int hour = -1;
    if (timeValid(wall)) { struct tm lt; localtime_r(&wall, &lt); hour = lt.tm_hour; }
    uint32_t total = 0;
    for (uint8_t i = 0; i < MOOD_COUNT; i++)
        if ((Expression)i != mood_) total += weightFor(*cfg_, i, hour);
    if (total) {
        uint32_t pick = rnd_() % total;
        for (uint8_t i = 0; i < MOOD_COUNT; i++) {
            if ((Expression)i == mood_) continue;
            uint32_t w = weightFor(*cfg_, i, hour);
            if (pick < w) { mood_ = (Expression)i; break; }
            pick -= w;
        }
    }
    reacting_ = false;
    schedule(now);
}

void PersonalityEngine::update(uint32_t now, time_t wall) {
    if (reacting_ && reached(now, reactUntil_)) reacting_ = false;
    if (!cfg_->randomized) schedule(now);
    else if (reached(now, nextAt_) && !reacting_) next(now, wall);
}

void PersonalityEngine::select(Expression e, uint32_t now) {
    mood_ = e;
    reacting_ = false;
    schedule(now);
}

void PersonalityEngine::react(Expression e, uint32_t now, uint32_t ms) {
    reaction_ = e;
    reactUntil_ = now + ms;
    reacting_ = true;
}

Expression PersonalityEngine::current(uint32_t now) const {
    return reacting_ && !reached(now, reactUntil_) ? reaction_ : mood_;
}
