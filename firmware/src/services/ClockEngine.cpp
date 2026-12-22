#include "services/ClockEngine.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef ARDUINO
#include <Arduino.h>
#include <esp_sntp.h>
static volatile time_t s_lastSync = 0;
static char s_server[48];
static void onSync(struct timeval* tv) { s_lastSync = tv->tv_sec; }
#endif

void ClockEngine::begin(const ClockConfig& cfg) {
    setenv("TZ", cfg.tz, 1);
    tzset();
}

void ClockEngine::startSync(const ClockConfig& cfg) {
#ifdef ARDUINO
    copyText(s_server, sizeof s_server, cfg.ntp);   // SNTP keeps the pointer
    sntp_set_time_sync_notification_cb(onSync);
    configTzTime(cfg.tz, s_server, "time.google.com");
#else
    begin(cfg);
#endif
}

time_t ClockEngine::lastSync() const {
#ifdef ARDUINO
    return s_lastSync;
#else
    return 0;
#endif
}

void ClockEngine::formatTime(time_t t, bool use24h, char* out, size_t size) {
    if (!timeValid(t)) { snprintf(out, size, "--:--"); return; }
    struct tm lt;
    localtime_r(&t, &lt);
    int h = use24h ? lt.tm_hour : (lt.tm_hour + 11) % 12 + 1;
    snprintf(out, size, use24h ? "%02d:%02d" : "%d:%02d", h, lt.tm_min);
}
void ClockEngine::formatDate(time_t t, char* out, size_t size) {
    if (!timeValid(t)) { snprintf(out, size, "Waiting for NTP"); return; }
    struct tm lt;
    localtime_r(&t, &lt);
    strftime(out, size, "%a %d %b %Y", &lt);
}
