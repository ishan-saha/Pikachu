#pragma once
#include "core/Config.h"

class ClockEngine {
public:
    void begin(const ClockConfig& cfg);          // applies the timezone
    void startSync(const ClockConfig& cfg);      // non-blocking SNTP; call when online
    static time_t now() { return time(nullptr); }
    static bool synced() { return timeValid(now()); }
    time_t lastSync() const;
    static void formatTime(time_t t, bool use24h, char* out, size_t size);
    static void formatDate(time_t t, char* out, size_t size);
};
