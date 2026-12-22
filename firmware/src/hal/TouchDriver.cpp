#include "hal/TouchDriver.h"
#include <Arduino.h>
#include "HardwareConfig.h"

// The pulldown keeps the input quiet if the module is unplugged.
void TouchDriver::begin() { pinMode(TOUCH_PIN, INPUT_PULLDOWN); }
bool TouchDriver::read() const { return digitalRead(TOUCH_PIN) == HIGH; }
