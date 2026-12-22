#pragma once
#include "core/PikachuCore.h"
#include "storage/StorageManager.h"

/** Non-blocking Wi-Fi state machine: station, setup access point, or both. */
class WiFiManager {
public:
    WiFiManager(PikachuCore& core, StorageManager& storage) : core_(core), storage_(storage) {}
    void begin(uint32_t now);
    void update(uint32_t now);                       // caller holds the core lock
    void startProvisioning(uint32_t now);
    /** Tries new credentials. They replace the stored ones only after a successful connection. */
    void tryCredentials(const Credentials& c);
    const char* attempt() const { return attempt_; }  // idle, connecting, connected, failed
    void shutdown();

private:
    enum class State : uint8_t { Off, Waiting, Connecting, Online };
    PikachuCore& core_;
    StorageManager& storage_;
    State state_ = State::Off;
    Credentials saved_ = {}, candidate_ = {};
    bool trying_ = false, tryRequested_ = false, mdns_ = false;
    const char* attempt_ = "idle";
    uint8_t failures_ = 0;
    uint32_t since_ = 0, retryAt_ = 0, apStopAt_ = 0, rssiAt_ = 0;
    bool apStopSet_ = false;
    void connect(const Credentials& c, uint32_t now);
    void failed(uint32_t now);
    void stopProvisioning();
};
