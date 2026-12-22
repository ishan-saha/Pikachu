#pragma once
#include <Adafruit_GFX.h>
#include "core/Types.h"

/** Frame pacing and time-based effects. Everything derives from millis(), so nothing blocks. */
class AnimationManager {
public:
    /** True when the next frame is due at `fps`. */
    bool frameDue(uint32_t now, uint8_t fps);
    /** Milliseconds since `key` last changed; restarts animations on a new screen or expression. */
    uint32_t elapsed(uint16_t key, uint32_t now);
    static void confetti(Adafruit_GFX& g, uint32_t t);
    static void waterDrop(Adafruit_GFX& g, int x, uint32_t t);
    static void sleepZ(Adafruit_GFX& g, uint32_t t);
    /** Draws one line, scrolling horizontally when wider than `w`. */
    static void scrollText(Adafruit_GFX& g, const char* text, int x, int y, int w, uint32_t t);
private:
    uint32_t last_ = 0, start_ = 0;
    uint16_t key_ = 0xFFFF;
};
