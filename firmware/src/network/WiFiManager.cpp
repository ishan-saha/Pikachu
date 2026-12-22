#include "network/WiFiManager.h"
#include <ESPmDNS.h>
#include <WiFi.h>

static constexpr uint32_t CONNECT_TIMEOUT = 20000;
static constexpr uint8_t FAILURES_BEFORE_AP = 3;
static const char* const AP_SSID = "PIKACHU-SETUP";

void WiFiManager::begin(uint32_t now) {
    WiFi.persistent(false);             // credentials live only in our own NVS namespace
    WiFi.setAutoReconnect(false);       // retries and backoff are handled here
    WiFi.setHostname("pikachu");
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);                // modem sleep between beacons
    storage_.apPassword(core_.net.apPassword);
    if (storage_.loadCredentials(saved_)) connect(saved_, now);
    else startProvisioning(now);
}

void WiFiManager::connect(const Credentials& c, uint32_t now) {
    WiFi.disconnect();
    WiFi.begin(c.ssid, c.password[0] ? c.password : nullptr);
    state_ = State::Connecting;
    since_ = now;
}

void WiFiManager::startProvisioning(uint32_t now) {
    if (state_ == State::Off) { WiFi.mode(WIFI_STA); state_ = State::Waiting; retryAt_ = now; }
    if (!core_.net.provisioning) {
        WiFi.mode(WIFI_AP_STA);
        IPAddress ip(192, 168, 4, 1);
        WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
        core_.net.provisioning = WiFi.softAP(AP_SSID, core_.net.apPassword, 1, 0, 2);
        core_.events.publish(EventType::ProvisioningStarted);
    }
    apStopSet_ = state_ == State::Online;            // opened from the menu while already online
    apStopAt_ = now + 600000;
    if (apStopSet_) core_.showMessage("PIKACHU-SETUP", core_.net.apPassword, 60000);
}

void WiFiManager::stopProvisioning() {
    WiFi.softAPdisconnect(false);
    WiFi.mode(WIFI_STA);
    core_.net.provisioning = apStopSet_ = false;
}

void WiFiManager::tryCredentials(const Credentials& c) {
    candidate_ = c;
    tryRequested_ = true;
    attempt_ = "connecting";
}

void WiFiManager::failed(uint32_t now) {
    if (trying_) { trying_ = false; attempt_ = "failed"; }
    if (failures_ < 250) failures_++;
    uint32_t wait = 5000UL << (failures_ < 6 ? failures_ : 6);
    if (wait > 300000) wait = 300000;
    WiFi.disconnect();
    state_ = State::Waiting;
    retryAt_ = now + wait;
    if (failures_ >= FAILURES_BEFORE_AP && !core_.net.provisioning) startProvisioning(now);
}

void WiFiManager::update(uint32_t now) {
    if (core_.take(PikachuCore::StartProvisioning)) startProvisioning(now);

    if (!core_.wantsWifi() && !core_.net.provisioning) {
        if (state_ != State::Off) shutdown();
        return;
    }
    if (state_ == State::Off) { WiFi.mode(WIFI_STA); failures_ = 0; state_ = State::Waiting; retryAt_ = now; }

    if (tryRequested_) {
        tryRequested_ = false;
        trying_ = true;
        core_.setOnline(false);
        connect(candidate_, now);
        return;
    }

    bool up = WiFi.status() == WL_CONNECTED;
    switch (state_) {
        case State::Connecting:
            if (up) {
                if (trying_) {
                    saved_ = candidate_;
                    candidate_ = {};
                    storage_.saveCredentials(saved_);
                    trying_ = false;
                    attempt_ = "connected";
                }
                failures_ = 0;
                state_ = State::Online;
                strlcpy(core_.net.ip, WiFi.localIP().toString().c_str(), sizeof core_.net.ip);
                strlcpy(core_.net.ssid, saved_.ssid, sizeof core_.net.ssid);
                core_.net.rssi = WiFi.RSSI();
                core_.setOnline(true);
                core_.showMessage("Connected", core_.net.ip, 10000);
                if (!mdns_ && (mdns_ = MDNS.begin("pikachu"))) MDNS.addService("http", "tcp", 80);
                if (core_.net.provisioning) { apStopSet_ = true; apStopAt_ = now + 60000; }  // time to read the address
            } else if (now - since_ >= CONNECT_TIMEOUT) {
                failed(now);
            }
            break;
        case State::Online:
            if (!up) {
                core_.setOnline(false);
                state_ = State::Waiting;
                retryAt_ = now + 1000;
            } else if (now - rssiAt_ >= 10000) {
                rssiAt_ = now;
                core_.net.rssi = WiFi.RSSI();
            }
            break;
        case State::Waiting:
            // Connecting changes the radio channel, so do not interrupt someone using the setup page.
            if (saved_.ssid[0] && reached(now, retryAt_)) {
                if (core_.net.provisioning && WiFi.softAPgetStationNum()) retryAt_ = now + 30000;
                else connect(saved_, now);
            }
            break;
        default: break;
    }
    if (core_.net.provisioning && apStopSet_ && state_ == State::Online && reached(now, apStopAt_)) stopProvisioning();
}

void WiFiManager::shutdown() {
    core_.setOnline(false);
    if (mdns_) { MDNS.end(); mdns_ = false; }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    state_ = State::Off;
}
