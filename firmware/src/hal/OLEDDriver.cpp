#include "hal/OLEDDriver.h"
#include <Arduino.h>
#include <Wire.h>
#include "HardwareConfig.h"

OLEDDriver::OLEDDriver() : display_(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET, 400000, 400000) {}

bool OLEDDriver::begin() {
    Wire.begin(OLED_SDA, OLED_SCL);
    Wire.setTimeOut(50);
    for (uint8_t a : {(uint8_t)OLED_ADDRESS, (uint8_t)0x3D}) {
        Wire.beginTransmission(a);
        if (!Wire.endTransmission()) { address_ = a; break; }
    }
    if (!address_) return false;
    // periphBegin=false keeps the pins chosen above.
    ready_ = display_.begin(SSD1306_SWITCHCAPVCC, address_, false, false);
    if (ready_) { display_.clearDisplay(); display_.display(); }
    return ready_;
}

void OLEDDriver::setBrightness(uint8_t b) { brightness_ = b; }

void OLEDDriver::flush() {
    if (!ready_) return;
    if (brightness_ != sentBrightness_) {
        display_.ssd1306_command(SSD1306_SETCONTRAST);
        display_.ssd1306_command((uint8_t)brightness_);
        sentBrightness_ = brightness_;
    }
    uint32_t h = 2166136261u;
    const uint8_t* b = display_.getBuffer();
    for (size_t i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT / 8; i++) h = (h ^ b[i]) * 16777619u;
    if (h == hash_) return;       // unchanged frame: save the I2C traffic
    hash_ = h;
    display_.display();
}

void OLEDDriver::off() { if (ready_) display_.ssd1306_command(SSD1306_DISPLAYOFF); }
