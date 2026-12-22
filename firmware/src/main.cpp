#include <Arduino.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include "HardwareConfig.h"
#include "core/CoreLock.h"
#include "core/PikachuCore.h"
#include "display/DisplayEngine.h"
#include "hal/BatteryDriver.h"
#include "hal/OLEDDriver.h"
#include "hal/TouchDriver.h"
#include "network/AuthManager.h"
#include "network/NVDClient.h"
#include "network/WebServer.h"
#include "network/WiFiManager.h"
#include "storage/StorageManager.h"

static PikachuCore core;
static StorageManager storage;
static OLEDDriver oled;
static TouchDriver touchPin;
static BatteryDriver batteryPin;
static DisplayEngine display(oled);
static WiFiManager wifi(core, storage);
static AuthManager auth(storage);
static DashboardServer server(core, auth, wifi);
static NVDClient nvd(core);

static void enterDeepSleep(uint32_t seconds) {
    storage.saveDirty(core, millis(), true);
    oled.off();
    wifi.shutdown();
    esp_deep_sleep_enable_gpio_wakeup(1ULL << TOUCH_PIN, ESP_GPIO_WAKEUP_GPIO_HIGH);
    esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
    esp_deep_sleep_start();
}

void setup() {
    Serial.begin(115200);
    CoreLock::init();
    CoreLock lock;

    touchPin.begin();
    batteryPin.begin();
    bool oledOk = oled.begin();
    storage.begin();
    storage.loadConfig(core.config);
    storage.loadRecords(core);
    core.begin([]() -> uint32_t { return esp_random(); }, millis(), BatteryDriver::supported());
    if (!oledOk) {
        core.events.publish(EventType::DisplayFault);
        log_e("No OLED at 0x3C or 0x3D; check SDA=D4 and SCL=D5. Continuing without a display.");
    }

    wifi.begin(millis());
    auth.begin();
    if (!server.begin()) log_e("Web server did not start");
    if (!nvd.begin()) log_e("NVD task did not start");
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO) core.showMessage("Good to see you", "Hello there!", 3000);
}

void loop() {
    static uint32_t restartAt = 0;
    static uint32_t cpuMhz = 0;
    uint32_t deepSleep = 0;
    bool frame;
    uint32_t now = millis();
    {
        CoreLock lock;
        now = millis();
        core.update(touchPin.read(), now, ClockEngine::now());
        wifi.update(now);

        if (core.battery.due(now)) core.batteryReading(batteryPin.readMillivolts());
        if (core.take(PikachuCore::ResyncClock) && core.net.online) core.clock.startSync(core.config.clock);
        if (core.take(PikachuCore::SaveConfig) && !storage.saveConfig(core.config)) log_e("Settings could not be saved");
        if (core.take(PikachuCore::NewPassword)) {
            char pw[13];
            randomText(pw, 10);
            core.showMessage("Dashboard password", auth.setPassword(pw) ? pw : "Failed", 60000);
        }
        if (core.take(PikachuCore::Restart)) restartAt = now + 1000;      // lets the HTTP reply go out
        storage.saveDirty(core, now);

        uint32_t mhz = core.sleep.asleep() ? 80 : 160;                    // 80 MHz is the Wi-Fi minimum
        if (mhz != cpuMhz) { setCpuFrequencyMhz(mhz); cpuMhz = mhz; }

        frame = display.render(core, now);
        deepSleep = core.deepSleepSeconds();
        if (deepSleep) enterDeepSleep(deepSleep);
        if (restartAt && reached(now, restartAt)) {
            storage.saveDirty(core, now, true);
            ESP.restart();
        }
    }
    if (frame) display.flush();
    delay(5);
}
