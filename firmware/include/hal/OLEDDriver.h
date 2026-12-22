#pragma once
#include <Adafruit_SSD1306.h>

class OLEDDriver {
public:
    OLEDDriver();
    /** Scans I2C for the panel. Returns false if none answers; the device then runs headless. */
    bool begin();
    bool ready() const { return ready_; }
    uint8_t address() const { return address_; }
    Adafruit_GFX& gfx() { return display_; }
    void clear() { display_.clearDisplay(); }
    void setBrightness(uint8_t b);
    void flush();
    void off();
private:
    Adafruit_SSD1306 display_;
    bool ready_ = false;
    uint8_t address_ = 0;
    int16_t brightness_ = -1, sentBrightness_ = -1;
    uint32_t hash_ = 0;
};
