#pragma once
#include <stdint.h>
class BatteryDriver {
public:
    void begin();
    static bool supported();
    /** Filtered battery voltage in millivolts. */
    uint16_t readMillivolts() const;
};
