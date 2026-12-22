#include "core/Config.h"
#include <stdio.h>
#include <string.h>

static const char* const EXPRESSIONS[] = {"happy", "curious", "sleepy", "mischievous", "playful", "grumpy",
    "excited", "shy", "thinking", "connecting", "alert", "celebration"};

const char* expressionName(Expression e) { return e < Expression::Count ? EXPRESSIONS[(size_t)e] : "unknown"; }
bool expressionFromName(const char* name, Expression& out) {
    for (uint8_t i = 0; name && i < (uint8_t)Expression::Count; i++)
        if (!strcmp(name, EXPRESSIONS[i])) { out = (Expression)i; return true; }
    return false;
}

int32_t localDay(time_t t) {
    struct tm lt;
    localtime_r(&t, &lt);
    // Days from civil date, so DST changes cannot shift the boundary.
    int y = lt.tm_year + 1900, m = lt.tm_mon + 1, d = lt.tm_mday;
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

void copyText(char* dst, size_t size, const char* src) {
    if (!size) return;
    size_t n = 0;
    while (src && src[n] && n < size - 1) {
        unsigned char c = src[n];
        dst[n++] = (c < 0x20 || c == 0x7F) ? ' ' : c;
    }
    if (src && src[n]) while (n && ((unsigned char)src[n] & 0xC0) == 0x80) n--;   // do not split a character
    dst[n] = 0;
}

void Config::loadDefaultWatchlist() {
    static const char* const DEFAULTS[][3] = {
        {"Windows", "microsoft:windows", "Microsoft Windows|Windows kernel"},
        {"Linux", "linux:linux_kernel", "Linux kernel"},
        {"macOS", "apple:macos|apple:mac_os_x", "macOS"},
        {"AWS", "amazon:|aws:", "AWS|Amazon Web Services"},
        {"Azure", "microsoft:azure", "Azure"},
        {"GCP", "google:cloud", "Google Cloud|GCP"},
        {"Nginx", "f5:nginx|nginx:nginx", "nginx"},
        {"Apache", "apache:http_server", "Apache HTTP Server"},
        {"PostgreSQL", "postgresql:postgresql", "PostgreSQL"},
        {"MySQL", "oracle:mysql|mysql:mysql", "MySQL"},
        {"MongoDB", "mongodb:mongodb", "MongoDB"},
        {"Python", "python:python", "CPython|Python"},
        {"Node.js", "nodejs:node.js", "Node.js"},
        {"Java", "oracle:jdk|oracle:jre|oracle:java_se|oracle:openjdk|oracle:graalvm", "Java SE|OpenJDK"},
        {"Docker", "docker:|mobyproject:moby", "Docker"},
        {"Kubernetes", "kubernetes:", "Kubernetes"},
        {"OpenSSL", "openssl:openssl", "OpenSSL"},
        {"OpenSSH", "openbsd:openssh", "OpenSSH"},
        {"Cisco", "cisco:", "Cisco"},
        {"Fortinet", "fortinet:", "Fortinet|FortiOS"},
    };
    watchCount = 0;
    for (auto& d : DEFAULTS) {
        WatchItem& w = watch[watchCount++];
        copyText(w.name, sizeof w.name, d[0]);
        copyText(w.cpe, sizeof w.cpe, d[1]);
        copyText(w.keyword, sizeof w.keyword, d[2]);
        w.enabled = true;
    }
}

namespace {
/** Reads optional fields with range checks, remembering the first bad one. */
struct Reader {
    JsonObjectConst in;
    const char* error = nullptr;

    template <typename T> void num(const char* key, T& dst, long lo, long hi) {
        JsonVariantConst v = in[key];
        if (v.isNull()) return;
        if (!v.is<long>() || v.as<long>() < lo || v.as<long>() > hi) return fail(key);
        dst = (T)v.as<long>();
    }
    void flag(const char* key, bool& dst) {
        JsonVariantConst v = in[key];
        if (v.isNull()) return;
        if (!v.is<bool>()) return fail(key);
        dst = v.as<bool>();
    }
    template <size_t N> void text(const char* key, char (&dst)[N], bool allowEmpty) {
        JsonVariantConst v = in[key];
        if (v.isNull()) return;
        const char* s = v.as<const char*>();
        if (!s || strlen(s) >= N || (!allowEmpty && !*s)) return fail(key);
        for (const char* p = s; *p; p++) if ((unsigned char)*p < 0x20) return fail(key);
        strcpy(dst, s);
    }
    void fail(const char* key) { if (!error) error = key; }
};

bool charsIn(const char* s, const char* extra) {
    for (; *s; s++) {
        bool alnum = (*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z');
        if (!alnum && !strchr(extra, *s)) return false;
    }
    return true;
}
}  // namespace

namespace ConfigCodec {
const char* const SECTIONS[] = {"personality", "touch", "clock", "productivity", "hydration",
                                "sleep", "battery", "cve", "display", "dates"};
const size_t SECTION_COUNT = sizeof(SECTIONS) / sizeof(SECTIONS[0]);
static bool is(const char* a, const char* b) { return !strcmp(a, b); }

bool isSection(const char* name) {
    for (auto s : SECTIONS) if (is(s, name)) return true;
    return false;
}

void write(const Config& c, const char* s, JsonObject o, bool secrets) {
    if (is(s, "personality")) {
        o["randomized"] = c.personality.randomized;
        JsonObject w = o["weights"].to<JsonObject>();
        for (uint8_t i = 0; i < MOOD_COUNT; i++) w[EXPRESSIONS[i]] = c.personality.weights[i];
        o["timeBased"] = c.personality.timeBased;
        o["idleSeconds"] = c.personality.idleSeconds;
    } else if (is(s, "touch")) {
        o["debounceMs"] = c.touch.debounceMs;
        o["tapGapMs"] = c.touch.tapGapMs;
        o["longMs"] = c.touch.longMs;
        o["veryLongMs"] = c.touch.veryLongMs;
        o["comboMs"] = c.touch.comboMs;
        o["secrets"] = c.touch.secrets;
    } else if (is(s, "clock")) {
        o["tz"] = c.clock.tz;
        o["use24h"] = c.clock.use24h;
        o["ntp"] = c.clock.ntp;
    } else if (is(s, "productivity")) {
        o["focusMin"] = c.productivity.focusMin;
        o["shortMin"] = c.productivity.shortMin;
        o["longMin"] = c.productivity.longMin;
        o["cyclesBeforeLong"] = c.productivity.cyclesBeforeLong;
        o["autoAdvance"] = c.productivity.autoAdvance;
        o["focusQuiet"] = c.productivity.focusQuiet;
        o["summaryMinute"] = c.productivity.summaryMinute;
    } else if (is(s, "hydration")) {
        o["enabled"] = c.hydration.enabled;
        o["intervalMin"] = c.hydration.intervalMin;
        o["snoozeMin"] = c.hydration.snoozeMin;
    } else if (is(s, "sleep")) {
        o["scheduled"] = c.sleep.scheduled;
        o["bedMinute"] = c.sleep.bedMinute;
        o["wakeMinute"] = c.sleep.wakeMinute;
        o["days"] = c.sleep.days;
        o["inactivityMin"] = c.sleep.inactivityMin;
        o["allowCriticalCve"] = c.sleep.allowCriticalCve;
        o["allowReminders"] = c.sleep.allowReminders;
        o["wifiInSleep"] = c.sleep.wifiInSleep;
        o["deepSleep"] = c.sleep.deepSleep;
    } else if (is(s, "battery")) {
        o["lowPct"] = c.battery.lowPct;
        o["criticalPct"] = c.battery.criticalPct;
    } else if (is(s, "cve")) {
        o["enabled"] = c.cve.enabled;
        o["intervalHours"] = c.cve.intervalHours;
        if (secrets) o["apiKey"] = c.cve.apiKey;
        else o["apiKeySet"] = c.cve.apiKey[0] != 0;
        JsonArray a = o["watchlist"].to<JsonArray>();
        for (uint8_t i = 0; i < c.watchCount; i++) {
            JsonObject w = a.add<JsonObject>();
            w["name"] = c.watch[i].name;
            w["cpe"] = c.watch[i].cpe;
            w["keyword"] = c.watch[i].keyword;
            w["enabled"] = c.watch[i].enabled;
        }
    } else if (is(s, "display")) {
        o["brightness"] = c.display.brightness;
        o["quietAfterMin"] = c.display.quietAfterMin;
    } else if (is(s, "dates")) {
        JsonArray a = o["items"].to<JsonArray>();
        for (uint8_t i = 0; i < c.dateCount; i++) {
            JsonObject d = a.add<JsonObject>();
            d["month"] = c.dates[i].month;
            d["day"] = c.dates[i].day;
            d["label"] = c.dates[i].label;
        }
    }
}

static bool readInto(Config& c, const char* s, JsonObjectConst in, const char*& error) {
    Reader r{in};
    if (is(s, "personality")) {
        r.flag("randomized", c.personality.randomized);
        r.flag("timeBased", c.personality.timeBased);
        r.num("idleSeconds", c.personality.idleSeconds, 5, 3600);
        if (!in["weights"].isNull()) {
            Reader w{in["weights"].as<JsonObjectConst>()};
            uint32_t sum = 0;
            for (uint8_t i = 0; i < MOOD_COUNT; i++) {
                w.num(EXPRESSIONS[i], c.personality.weights[i], 0, 100);
                sum += c.personality.weights[i];
            }
            if (w.error || !sum) r.fail("weights");
        }
    } else if (is(s, "touch")) {
        r.num("debounceMs", c.touch.debounceMs, 5, 100);
        r.num("tapGapMs", c.touch.tapGapMs, 150, 800);
        r.num("longMs", c.touch.longMs, 800, 4000);
        r.num("veryLongMs", c.touch.veryLongMs, 2000, 10000);
        r.num("comboMs", c.touch.comboMs, 300, 2000);
        r.flag("secrets", c.touch.secrets);
        if (c.touch.veryLongMs < c.touch.longMs + 1000) r.fail("veryLongMs");
    } else if (is(s, "clock")) {
        r.text("tz", c.clock.tz, false);
        r.text("ntp", c.clock.ntp, false);
        r.flag("use24h", c.clock.use24h);
        if (strlen(c.clock.tz) < 3 || !charsIn(c.clock.tz, "<>+-,./:")) r.fail("tz");
        if (!charsIn(c.clock.ntp, ".-:")) r.fail("ntp");
    } else if (is(s, "productivity")) {
        r.num("focusMin", c.productivity.focusMin, 1, 240);
        r.num("shortMin", c.productivity.shortMin, 1, 120);
        r.num("longMin", c.productivity.longMin, 1, 240);
        r.num("cyclesBeforeLong", c.productivity.cyclesBeforeLong, 1, 12);
        r.num("summaryMinute", c.productivity.summaryMinute, -1, 1439);
        r.flag("autoAdvance", c.productivity.autoAdvance);
        r.flag("focusQuiet", c.productivity.focusQuiet);
    } else if (is(s, "hydration")) {
        r.flag("enabled", c.hydration.enabled);
        r.num("intervalMin", c.hydration.intervalMin, 5, 720);
        r.num("snoozeMin", c.hydration.snoozeMin, 1, 120);
    } else if (is(s, "sleep")) {
        r.flag("scheduled", c.sleep.scheduled);
        r.num("bedMinute", c.sleep.bedMinute, 0, 1439);
        r.num("wakeMinute", c.sleep.wakeMinute, 0, 1439);
        r.num("days", c.sleep.days, 0, 127);
        r.num("inactivityMin", c.sleep.inactivityMin, 0, 1440);
        r.flag("allowCriticalCve", c.sleep.allowCriticalCve);
        r.flag("allowReminders", c.sleep.allowReminders);
        r.flag("wifiInSleep", c.sleep.wifiInSleep);
        r.flag("deepSleep", c.sleep.deepSleep);
        if (c.sleep.scheduled && c.sleep.bedMinute == c.sleep.wakeMinute) r.fail("wakeMinute");
    } else if (is(s, "battery")) {
        r.num("lowPct", c.battery.lowPct, 5, 50);
        r.num("criticalPct", c.battery.criticalPct, 1, 30);
        if (c.battery.criticalPct >= c.battery.lowPct) r.fail("criticalPct");
    } else if (is(s, "cve")) {
        r.flag("enabled", c.cve.enabled);
        r.num("intervalHours", c.cve.intervalHours, 2, 168);
        r.text("apiKey", c.cve.apiKey, true);
        if (!charsIn(c.cve.apiKey, "-")) r.fail("apiKey");
        if (!in["watchlist"].isNull()) {
            JsonArrayConst a = in["watchlist"].as<JsonArrayConst>();
            if (a.isNull() || a.size() > MAX_WATCH_ITEMS) r.fail("watchlist");
            else {
                uint8_t n = 0;
                for (JsonVariantConst v : a) {
                    WatchItem w = {};
                    w.enabled = true;
                    Reader e{v.as<JsonObjectConst>()};
                    e.text("name", w.name, false);
                    e.text("cpe", w.cpe, true);
                    e.text("keyword", w.keyword, true);
                    e.flag("enabled", w.enabled);
                    if (e.error || !w.name[0] || (!w.cpe[0] && !w.keyword[0])) { r.fail("watchlist"); break; }
                    c.watch[n++] = w;
                }
                c.watchCount = n;
            }
        }
    } else if (is(s, "display")) {
        r.num("brightness", c.display.brightness, 1, 255);
        r.num("quietAfterMin", c.display.quietAfterMin, 0, 1440);
    } else if (is(s, "dates")) {
        if (!in["items"].isNull()) {
            JsonArrayConst a = in["items"].as<JsonArrayConst>();
            if (a.isNull() || a.size() > MAX_SPECIAL_DATES) r.fail("items");
            else {
                uint8_t n = 0;
                for (JsonVariantConst v : a) {
                    SpecialDate d = {};
                    Reader e{v.as<JsonObjectConst>()};
                    e.num("month", d.month, 1, 12);
                    e.num("day", d.day, 1, 31);
                    e.text("label", d.label, true);
                    if (e.error || !d.month || !d.day) { r.fail("items"); break; }
                    c.dates[n++] = d;
                }
                c.dateCount = n;
            }
        }
    } else {
        r.fail("section");
    }
    error = r.error;
    return !r.error;
}

// Config is about 4 KB, too large to copy on a task stack.
bool read(Config& c, const char* section, JsonObjectConst in, const char*& error) {
    if (in.isNull()) { error = "body"; return false; }
    Config* copy = new Config(c);
    bool ok = readInto(*copy, section, in, error);
    if (ok) c = *copy;
    delete copy;
    return ok;
}
void writeAll(const Config& c, JsonObject out, bool secrets) {
    for (auto s : SECTIONS) write(c, s, out[s].to<JsonObject>(), secrets);
}
bool readAll(Config& c, JsonObjectConst in, const char*& error) {
    if (in.isNull()) { error = "body"; return false; }
    Config* copy = new Config(c);
    bool ok = true;
    for (auto s : SECTIONS) {
        JsonObjectConst o = in[s].as<JsonObjectConst>();
        if (!o.isNull() && !(ok = readInto(*copy, s, o, error))) break;
    }
    if (ok) c = *copy;
    delete copy;
    return ok;
}
}  // namespace ConfigCodec
