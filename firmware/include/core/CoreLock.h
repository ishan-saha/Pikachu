#pragma once
#include <Arduino.h>

/** Guards PikachuCore, which the main loop, web server task and NVD task share. Never hold it across network I/O. */
class CoreLock {
public:
    static void init();
    CoreLock();
    ~CoreLock();
    CoreLock(const CoreLock&) = delete;
    CoreLock& operator=(const CoreLock&) = delete;
};
