#pragma once
#include "core/Config.h"
#include "core/EventManager.h"
#include "core/StateManager.h"
#include "input/TouchEngine.h"
#include "personality/PersonalityEngine.h"
#include "services/BatteryMonitor.h"
#include "services/ClockEngine.h"
#include "services/CVEMonitor.h"
#include "services/HydrationEngine.h"
#include "services/ProductivityEngine.h"
#include "services/ReminderEngine.h"
#include "services/SleepEngine.h"

struct NetworkStatus {
    bool online = false, provisioning = false;
    int8_t rssi = 0;
    char ip[16] = "", ssid[33] = "", apPassword[13] = "";
};

/**
 * Owns the engines and routes events between them. Contains no hardware access: anything the
 * platform must do is a Request that main.cpp picks up, which keeps this class host-testable.
 * All access from other tasks must hold the core lock (see main.cpp).
 */
class PikachuCore {
public:
    enum Request : uint8_t { SaveConfig = 1, StartProvisioning = 2, Restart = 4, NewPassword = 8, ResyncClock = 16 };
    static const char* const MENU[];
    static const uint8_t MENU_COUNT;

    Config config;
    EventManager events;
    StateManager state;
    PersonalityEngine personality;
    TouchEngine touch;
    ClockEngine clock;
    ProductivityEngine productivity;
    ReminderEngine reminders;
    HydrationEngine hydration;
    SleepEngine sleep;
    BatteryMonitor battery;
    CVEMonitor cve;
    NetworkStatus net;

    /** Call after stored config and records are loaded. */
    void begin(PersonalityEngine::Random rnd, uint32_t now, bool batterySupported);
    void update(bool touchLevel, uint32_t now, time_t wall);

    /** Call after a config section changed through the API. */
    void configChanged(const char* section);
    void batteryReading(uint16_t mv);
    void cveSyncFinished(bool foundNew);
    void setOnline(bool online);
    void celebrate(const char* message);
    void showMessage(const char* title, const char* text, uint32_t ms);
    bool reminderAction(uint32_t id, ReminderAction a, uint16_t snoozeMin);
    void hydrationAnswer(bool drank);

    void request(Request r) { requests_ |= r; }
    bool take(Request r) { bool h = requests_ & r; requests_ &= ~r; return h; }

    Notice notice() const { return state.visible(now_, sleep.asleep(), productivity.focusing(), config.sleep); }
    DisplayMode screen() const;
    bool quiet() const;
    bool wantsWifi() const { return !sleep.asleep() || config.sleep.wifiInSleep; }
    /** Seconds to deep sleep for, or 0 to stay awake. */
    uint32_t deepSleepSeconds() const;
    uint8_t menuIndex() const { return menu_; }
    const char* messageTitle() const { return title_; }
    const char* messageText() const { return text_; }
    uint32_t now() const { return now_; }
    time_t wall() const { return wall_; }

private:
    uint32_t now_ = 0, wakeUntil_ = 0, sleptAt_ = 0;
    time_t wall_ = 0;
    uint8_t requests_ = 0, menu_ = 0;
    int32_t summaryDay_ = 0, dateDay_ = 0;
    char title_[22] = "", text_[64] = "";

    void subscribe();
    void onGesture(Gesture g);
    void answerNotice(Notice n, Gesture g);
    void selectMenu();
    void reconcileNotices();
    void dailyChecks();
};
