#pragma once
#include "core/PikachuCore.h"

/** Runs NVD synchronization on its own task, so slow responses never stall touch or animation. */
class NVDClient {
public:
    explicit NVDClient(PikachuCore& core) : core_(core) {}
    bool begin();
private:
    PikachuCore& core_;
    WatchItem watch_[MAX_WATCH_ITEMS];
    size_t watchCount_ = 0;
    char apiKey_[40] = "";
    bool foundNew_ = false;
    uint32_t lastRequest_ = 0;

    enum class Fetch : uint8_t { Ok, Truncated, Retry, Fatal };
    static void taskMain(void* self);
    static void onRecord(const CveRecord& r, void* self);
    void sync();
    const char* fetchSeverity(const char* filter, const SyncWindow& w, bool& truncated);
    Fetch fetchPage(const char* url, int32_t& total, const char*& error);
};
