#include "hal/BatteryDriver.h"
#include <Arduino.h>
#include <algorithm>
#include "HardwareConfig.h"

bool BatteryDriver::supported() { return BATTERY_SENSE_PIN >= 0; }

void BatteryDriver::begin() {
#if BATTERY_SENSE_PIN >= 0
    analogSetPinAttenuation(BATTERY_SENSE_PIN, ADC_11db);
#endif
}

uint16_t BatteryDriver::readMillivolts() const {
#if BATTERY_SENSE_PIN >= 0
    uint16_t s[16];
    for (auto& v : s) v = analogReadMilliVolts(BATTERY_SENSE_PIN);
    std::sort(s, s + 16);
    uint32_t sum = 0;
    for (int i = 4; i < 12; i++) sum += s[i];      // mean of the middle half rejects Wi-Fi spikes
    return (uint16_t)(sum / 8 * BATTERY_DIVIDER_RATIO);
#else
    return 0;
#endif
}
