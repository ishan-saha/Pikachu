#pragma once
#include "core/PikachuCore.h"
#include "display/AnimationManager.h"
#include "hal/OLEDDriver.h"

/** Renders the current screen into the single shared 512-byte framebuffer. */
class DisplayEngine {
public:
    explicit DisplayEngine(OLEDDriver& oled) : oled_(oled) {}
    /** Draws a frame if one is due. The caller holds the core lock. Returns true if flush() is needed. */
    bool render(const PikachuCore& core, uint32_t now);
    /** Sends the frame over I2C; needs no lock. Skipped when the picture did not change. */
    void flush() { oled_.flush(); }
private:
    OLEDDriver& oled_;
    AnimationManager anim_;
    void line(int y, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
    void center(int y, uint8_t size, const char* text);
    void batteryIcon(int x, int y, const PikachuCore& c);
    void wifiIcon(int x, int y, const PikachuCore& c);
    void header(const char* title, const char* right);
    void clock(const PikachuCore& c);
    void battery(const PikachuCore& c);
    void productivity(const PikachuCore& c, uint32_t now);
    void cve(const PikachuCore& c, uint32_t t);
    void provisioning(const PikachuCore& c, uint32_t t);
    void diagnostics(const PikachuCore& c, uint32_t t);
};
