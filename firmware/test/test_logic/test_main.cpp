// Host tests for the hardware-independent logic. Run with: pio test -e native
#include <stdlib.h>
#include <string.h>
#include <unity.h>
#include "core/PikachuCore.h"
#include "services/NvdParser.h"

void setUp() { setenv("TZ", "IST-5:30", 1); tzset(); }
void tearDown() {}

static const time_t NOON = parseIsoUtc("2026-12-22T06:30:00.000");   // Tue 12:00 IST
static uint32_t rnd() { return (uint32_t)rand(); }

// ---- touch ----
struct Finger {
    TouchConfig cfg; TouchEngine t; uint32_t now = 1000; Gesture seen[8] = {}; int n = 0;
    Finger() { t.begin(&cfg); }
    void hold(bool level, uint32_t ms) {
        for (uint32_t end = now + ms; now < end; now += 5) { Gesture g = t.update(level, now); if (g != Gesture::None && n < 8) seen[n++] = g; }
    }
    void taps(int k) { while (k--) { hold(true, 80); hold(false, 120); } }
    void expect(std::initializer_list<Gesture> want) {
        hold(false, 1500);
        TEST_ASSERT_EQUAL_INT((int)want.size(), n);
        int i = 0;
        for (Gesture g : want) TEST_ASSERT_EQUAL_INT((int)g, (int)seen[i++]);
    }
};
void test_tap_counts() {
    { Finger f; f.taps(1); f.expect({Gesture::Single}); }
    { Finger f; f.taps(2); f.expect({Gesture::Double}); }
    { Finger f; f.taps(3); f.expect({Gesture::Triple}); }
    { Finger f; f.taps(5); f.expect({Gesture::FiveTap}); }
    { Finger f; f.taps(7); f.expect({Gesture::SevenTap}); }
}
void test_presses_and_bounce() {
    { Finger f; f.hold(true, 2300); f.expect({Gesture::LongPress}); }
    { Finger f; f.hold(true, 6000); f.expect({Gesture::VeryLongPress}); }
    { Finger f; f.hold(true, 10); f.expect({}); }
}
void test_secret_combinations() {
    { Finger f; f.taps(3); f.hold(true, 2300); f.expect({Gesture::SuperHappy}); }
    { Finger f; f.taps(4); f.hold(true, 2300); f.expect({Gesture::Diagnostics}); }
    { Finger f; f.taps(2); f.hold(false, 500); f.taps(2); f.expect({Gesture::Double, Gesture::SecretWink}); }
    { Finger f; f.hold(true, 2300); f.hold(false, 200); f.taps(2); f.expect({Gesture::MischiefCombo}); }
    { Finger f; f.hold(true, 2300); f.hold(false, 200); f.taps(1); f.expect({Gesture::LongPress, Gesture::Single}); }
}

// ---- events ----
void test_critical_events_survive_overflow() {
    EventManager e;
    int critical = 0;
    e.subscribe(EventType::CveAlert, [&](const Event&) { critical++; });
    e.publish(EventType::CveAlert);
    for (int i = 0; i < 100; i++) e.publish(EventType::TouchSingle);
    TEST_ASSERT_EQUAL(EventManager::CAPACITY, e.pending());
    TEST_ASSERT_GREATER_THAN(0, e.dropped());
    e.dispatch();
    TEST_ASSERT_EQUAL_INT(1, critical);
}

// ---- config ----
void test_config_validation_is_atomic() {
    Config c;
    JsonDocument d;
    const char* error = nullptr;
    deserializeJson(d, R"({"lowPct":30,"criticalPct":30})");
    TEST_ASSERT_FALSE(ConfigCodec::read(c, "battery", d.as<JsonObjectConst>(), error));
    TEST_ASSERT_EQUAL_UINT8(20, c.battery.lowPct);
    strcpy(c.cve.apiKey, "secret");
    c.hydration.intervalMin = 45;
    ConfigCodec::writeAll(c, d.to<JsonObject>(), false);
    TEST_ASSERT_TRUE(d["cve"]["apiKey"].isNull());
    Config r;
    TEST_ASSERT_TRUE(ConfigCodec::readAll(r, d.as<JsonObjectConst>(), error));
    TEST_ASSERT_EQUAL_UINT16(45, r.hydration.intervalMin);
    TEST_ASSERT_EQUAL_UINT8(20, r.watchCount);
}

// ---- reminders ----
static uint32_t add(ReminderEngine& e, const char* json) {
    JsonDocument d;
    const char* error = nullptr;
    deserializeJson(d, json);
    return e.upsert(0, d.as<JsonObjectConst>(), NOON, error);
}
void test_reminders() {
    static ReminderEngine e;
    char json[160];
    snprintf(json, sizeof json, R"({"title":"Stand-up","scheduledAt":%lld,"recurrence":"daily"})", (long long)NOON + 60);
    uint32_t id = add(e, json);
    TEST_ASSERT_NOT_EQUAL(0, id);
    TEST_ASSERT_EQUAL_UINT32(0, e.update(NOON));
    TEST_ASSERT_EQUAL_UINT32(id, e.update(NOON + 60));
    TEST_ASSERT_TRUE(e.act(id, ReminderAction::Snooze, 10, NOON + 61));
    TEST_ASSERT_EQUAL_UINT32(0, e.update(NOON + 600));
    TEST_ASSERT_EQUAL_UINT32(id, e.update(NOON + 661));
    TEST_ASSERT_TRUE(e.act(id, ReminderAction::Complete, 0, NOON + 700));
    TEST_ASSERT_TRUE(e.takeAllDailyDone());
    TEST_ASSERT_EQUAL_INT64(NOON + 60 + 86400, e.find(id)->scheduledAt);

    JsonDocument d;                                  // survives a restart
    e.write(d["items"].to<JsonArray>());
    static ReminderEngine again;
    again.read(d["items"], d["history"]);
    TEST_ASSERT_EQUAL_STRING("Stand-up", again.find(id)->title);
    snprintf(json, sizeof json, R"({"title":"Past","scheduledAt":%lld})", (long long)NOON - 60);
    TEST_ASSERT_EQUAL_UINT32(0, add(e, json));
}

// ---- sleep, hydration, pomodoro, battery ----
void test_sleep_window_crosses_midnight() {
    SleepConfig c;
    c.scheduled = true;
    c.days = 1 << 2;                                 // Tuesday night only
    TEST_ASSERT_FALSE(SleepEngine::inWindow(c, NOON));
    TEST_ASSERT_TRUE(SleepEngine::inWindow(c, NOON + 11 * 3600 + 60));
    TEST_ASSERT_TRUE(SleepEngine::inWindow(c, NOON + 18 * 3600));
    TEST_ASSERT_FALSE(SleepEngine::inWindow(c, NOON + 19 * 3600));
    TEST_ASSERT_FALSE(SleepEngine::inWindow(c, NOON + 35 * 3600 + 60));
}
void test_hydration_pauses_in_sleep() {
    HydrationConfig c;
    HydrationEngine h;
    h.begin(&c, 0);
    TEST_ASSERT_FALSE(h.update(59 * 60000, false));
    TEST_ASSERT_FALSE(h.update(500 * 60000, true));
    TEST_ASSERT_TRUE(h.update(501 * 60000, false));
}
void test_pomodoro_cycle() {
    ProductivityConfig c;
    ProductivityEngine p;
    p.begin(&c);
    uint32_t t = 0;
    p.startPomodoro(t);
    for (int i = 1; i <= 4; i++) {
        TEST_ASSERT_EQUAL_UINT8(ProductivityEngine::PhaseComplete, p.update(t += 25 * 60000, NOON));
        TEST_ASSERT_EQUAL_INT((int)(i == 4 ? PomodoroPhase::LongBreak : PomodoroPhase::ShortBreak), (int)p.phase());
        p.update(t += (i == 4 ? 15 : 5) * 60000, NOON);
    }
    TEST_ASSERT_EQUAL_UINT8(4, p.today(NOON).pomodoros);
    TEST_ASSERT_EQUAL_UINT16(100, p.today(NOON).focusMin);
}
void test_battery_thresholds() {
    BatteryConfig c;
    BatteryMonitor b;
    b.begin(&c, true);
    TEST_ASSERT_TRUE(b.due(0));
    TEST_ASSERT_FALSE(b.submit(4000, 0, NOON));
    TEST_ASSERT_FALSE(b.due(BatteryMonitor::INTERVAL_MS - 1));
    TEST_ASSERT_TRUE(b.due(BatteryMonitor::INTERVAL_MS));
    TEST_ASSERT_TRUE(b.submit(3650, 1, NOON));
    TEST_ASSERT_TRUE(b.submit(3550, 2, NOON));
    TEST_ASSERT_EQUAL_INT((int)BatteryState::Critical, (int)b.state());
    b.submit(100, 3, NOON);
    TEST_ASSERT_EQUAL_INT((int)BatteryState::Unavailable, (int)b.state());
}

// ---- NVD ----
static const char NVD[] = R"({"resultsPerPage":3,"startIndex":0,"totalResults":3,"vulnerabilities":[
{"cve":{"id":"CVE-2026-0001","published":"2026-12-22T01:00:00.000","lastModified":"2026-12-22T02:00:00.000","vulnStatus":"Analyzed",
"descriptions":[{"lang":"es","value":"otro"},{"lang":"en","value":"Heap \"overflow\" in\nsshd \u00e9"}],
"metrics":{"cvssMetricV31":[{"type":"Primary","cvssData":{"baseScore":9.8,"baseSeverity":"CRITICAL"}}]},
"configurations":[{"nodes":[{"cpeMatch":[{"vulnerable":false,"criteria":"cpe:2.3:o:linux:linux_kernel:-:*:*:*:*:*:*:*"},
{"vulnerable":true,"criteria":"cpe:2.3:a:openbsd:openssh:9.0:*:*:*:*:*:*:*"}]}]}],"references":[{"url":"https://example.com"}]}},
{"cve":{"id":"CVE-2026-0002","published":"2026-12-22T01:00:00.000","descriptions":[{"lang":"en","value":"A JavaScript widget bug"}],
"metrics":{"cvssMetricV40":[{"cvssData":{"baseScore":8.1,"baseSeverity":"HIGH"}}]}}},
{"cve":{"id":"CVE-2026-0003","published":"2026-12-22T01:00:00.000","descriptions":[{"lang":"en","value":"Flaw in Docker."}],
"metrics":{"cvssMetricV40":[{"cvssData":{"baseScore":7.5,"baseSeverity":"HIGH"}}]}}}]})";
static CveRecord got[4];
static int gotCount;
void test_nvd_parser() {
    static Config c;
    gotCount = 0;
    NvdParser p(c.watch, c.watchCount, [](const CveRecord& r, void*) { got[gotCount++] = r; }, nullptr);
    for (const char* s = NVD; *s; s++) TEST_ASSERT_TRUE(p.feed(s, 1));   // worst-case chunking
    TEST_ASSERT_TRUE(p.complete());
    TEST_ASSERT_EQUAL_INT32(3, p.totalResults());
    TEST_ASSERT_EQUAL_INT(2, gotCount);              // "JavaScript" must not match "Java"
    TEST_ASSERT_EQUAL_STRING("OpenSSH", got[0].product);   // Linux is only the platform
    TEST_ASSERT_EQUAL_UINT8(98, got[0].score10);
    TEST_ASSERT_EQUAL_STRING("Heap \"overflow\" in sshd \xC3\xA9", got[0].summary);
    TEST_ASSERT_EQUAL_INT((int)MatchType::Keyword, (int)got[1].match);

    NvdParser bad(c.watch, c.watchCount, [](const CveRecord&, void*) {}, nullptr);
    TEST_ASSERT_FALSE(bad.feed("<html>", 6));
    NvdParser cut(c.watch, c.watchCount, [](const CveRecord&, void*) {}, nullptr);
    cut.feed(NVD, 200);
    TEST_ASSERT_FALSE(cut.complete());
}
void test_cve_dedupe_and_backoff() {
    static CveConfig cfg;
    static CVEMonitor m;
    m.begin(&cfg);
    TEST_ASSERT_FALSE(m.shouldSync(0, NOON, false));
    TEST_ASSERT_TRUE(m.shouldSync(0, NOON, true));
    SyncWindow w = m.beginSync(NOON);
    TEST_ASSERT_TRUE(m.ingest(got[0], NOON));
    TEST_ASSERT_FALSE(m.ingest(got[0], NOON));
    m.finishSync(false, "x", w, false, 0, NOON);
    TEST_ASSERT_EQUAL_INT64(0, m.lastSync());
    TEST_ASSERT_FALSE(m.shouldSync(59000, NOON, true));
    TEST_ASSERT_TRUE(m.shouldSync(60000, NOON, true));
    m.finishSync(true, "", m.beginSync(NOON), false, 60000, NOON);
    TEST_ASSERT_FALSE(m.shouldSync(60000 + 6 * 3600000 - 1, NOON, true));
    TEST_ASSERT_TRUE(m.shouldSync(60000 + 6 * 3600000, NOON, true));
}

// ---- core ----
void test_core_flow() {
    static PikachuCore k;
    uint32_t t = 1000;
    k.begin(rnd, t, false);
    auto run = [&](bool level, uint32_t ms) { for (uint32_t e = t + ms; t < e; t += 5) k.update(level, t, NOON + t / 1000); };
    run(true, 80); run(false, 500);
    TEST_ASSERT_EQUAL_INT((int)DisplayMode::Clock, (int)k.screen());
    k.cve.ingest(got[0], NOON);
    k.cveSyncFinished(true);
    run(false, 50);
    TEST_ASSERT_EQUAL_INT((int)DisplayMode::Cve, (int)k.screen());
    k.sleep.sleepNow(SleepReason::Manual);
    run(false, 50);
    TEST_ASSERT_EQUAL_INT((int)DisplayMode::Cve, (int)k.screen());      // allowed by default policy
    k.config.sleep.allowCriticalCve = false;
    TEST_ASSERT_EQUAL_INT((int)DisplayMode::Sleep, (int)k.screen());
    run(true, 80); run(false, 6000);
    TEST_ASSERT_FALSE(k.sleep.asleep());
    run(true, 80); run(false, 500);                                     // tap acknowledges
    TEST_ASSERT_EQUAL(0, k.cve.unacknowledged());
    run(true, 5200); run(false, 100);
    TEST_ASSERT_EQUAL_INT((int)DisplayMode::Sleep, (int)k.screen());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tap_counts);
    RUN_TEST(test_presses_and_bounce);
    RUN_TEST(test_secret_combinations);
    RUN_TEST(test_critical_events_survive_overflow);
    RUN_TEST(test_config_validation_is_atomic);
    RUN_TEST(test_reminders);
    RUN_TEST(test_sleep_window_crosses_midnight);
    RUN_TEST(test_hydration_pauses_in_sleep);
    RUN_TEST(test_pomodoro_cycle);
    RUN_TEST(test_battery_thresholds);
    RUN_TEST(test_nvd_parser);
    RUN_TEST(test_cve_dedupe_and_backoff);
    RUN_TEST(test_core_flow);
    return UNITY_END();
}
