#include "storage/StorageManager.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_random.h>

static const char* const F_REMINDERS = "/reminders.json";
static const char* const F_CVE = "/cve.json";
static const char* const F_STATS = "/stats.json";
static const char* const F_BACKUP = "/config-backup.json";   // no secrets
static constexpr size_t MAX_CONFIG = 8192, MAX_FILE = 48 * 1024;

void randomText(char* out, size_t n) {
    static const char SET[] = "abcdefghjkmnpqrstuvwxyz23456789+";   // 32 symbols, no look-alikes
    for (size_t i = 0; i < n; i++) out[i] = SET[esp_random() & 31];
    out[n] = 0;
}

bool StorageManager::begin() {
    fs_ = LittleFS.begin(true);         // formats a blank or unreadable partition
    if (!fs_) log_e("LittleFS unavailable; records will not persist");
    return fs_;
}

void StorageManager::loadConfig(Config& c) {
    Preferences p;
    if (!p.begin("pikachu", true)) return;
    size_t n = p.getBytesLength("config");
    if (n && n <= MAX_CONFIG) {
        std::string buf(n, 0);
        p.getBytes("config", &buf[0], n);
        JsonDocument doc;
        const char* error = nullptr;
        if (deserializeJson(doc, buf) || !ConfigCodec::readAll(c, doc.as<JsonObjectConst>(), error)) {
            c = Config();
            JsonDocument backup;
            bool restored = readFile(F_BACKUP, backup) && ConfigCodec::readAll(c, backup.as<JsonObjectConst>(), error);
            log_w("Stored config rejected; using %s", restored ? "backup" : "defaults");
            (void)restored;
        }
    }
    p.end();
}

bool StorageManager::saveConfig(const Config& c) {
    JsonDocument doc;
    ConfigCodec::writeAll(c, doc.to<JsonObject>(), true);
    std::string s;
    serializeJson(doc, s);
    if (doc.overflowed() || s.size() > MAX_CONFIG) return false;
    Preferences p;
    if (!p.begin("pikachu", false)) return false;
    bool ok = p.putBytes("config", s.data(), s.size()) == s.size();
    p.end();
    if (ok) {
        doc.clear();
        ConfigCodec::writeAll(c, doc.to<JsonObject>(), false);
        writeFile(F_BACKUP, doc);
    }
    return ok;
}

bool StorageManager::readFile(const char* path, JsonDocument& doc) {
    if (!fs_ || !LittleFS.exists(path)) return false;
    File f = LittleFS.open(path, "r");
    bool ok = f && f.size() <= MAX_FILE && !deserializeJson(doc, f);
    if (f) f.close();
    if (!ok) {
        // Keep the damaged file for inspection and carry on with an empty set.
        String bad = String(path) + ".bad";
        LittleFS.remove(bad);
        LittleFS.rename(path, bad);
        log_w("%s was corrupt and has been set aside", path);
    }
    return ok;
}

bool StorageManager::writeFile(const char* path, const JsonDocument& doc) {
    if (!fs_ || doc.overflowed()) return false;
    String tmp = String(path) + ".tmp";
    File f = LittleFS.open(tmp, "w");
    if (!f) return false;
    size_t want = measureJson(doc), wrote = serializeJson(doc, f);
    f.close();
    // LittleFS renames atomically, so power loss leaves either the old or the new file.
    if (wrote != want || !LittleFS.rename(tmp, path)) { LittleFS.remove(tmp); return false; }
    return true;
}

void StorageManager::loadRecords(PikachuCore& core) {
    JsonDocument doc;
    if (readFile(F_REMINDERS, doc)) core.reminders.read(doc["items"], doc["history"]);
    doc.clear();
    if (readFile(F_CVE, doc)) core.cve.read(doc.as<JsonObjectConst>());
    doc.clear();
    if (readFile(F_STATS, doc)) core.productivity.read(doc["days"]);
}

void StorageManager::saveDirty(PikachuCore& core, uint32_t now, bool force) {
    pending_[0] |= core.reminders.takeDirty();
    pending_[1] |= core.cve.takeDirty();
    pending_[2] |= core.productivity.takeDirty();
    if (!(pending_[0] || pending_[1] || pending_[2]) || (!force && now - lastWrite_ < 10000)) return;
    lastWrite_ = now;
    for (int i = 0; i < 3; i++) {
        if (!pending_[i]) continue;
        JsonDocument doc;
        const char* path;
        if (i == 0) {
            path = F_REMINDERS;
            core.reminders.write(doc["items"].to<JsonArray>());
            core.reminders.writeHistory(doc["history"].to<JsonArray>());
        } else if (i == 1) {
            path = F_CVE;
            doc["lastSync"] = (int64_t)core.cve.lastSync();
            core.cve.write(doc["items"].to<JsonArray>());
            core.cve.writeSeen(doc["seen"].to<JsonArray>());
        } else {
            path = F_STATS;
            core.productivity.write(doc["days"].to<JsonArray>());
        }
        if (writeFile(path, doc)) pending_[i] = false;   // otherwise retried on the next pass
        else log_w("Could not write %s", path);
        if (!force) break;                               // one file per pass keeps the loop responsive
    }
}

bool StorageManager::loadCredentials(Credentials& c) {
    c = {};
    Preferences p;
    if (!p.begin("wifi", true)) return false;
    p.getString("ssid", c.ssid, sizeof c.ssid);
    p.getString("pass", c.password, sizeof c.password);
    p.end();
    return c.ssid[0];
}
void StorageManager::saveCredentials(const Credentials& c) {
    Preferences p;
    if (!p.begin("wifi", false)) return;
    p.putString("ssid", c.ssid);
    p.putString("pass", c.password);
    p.end();
}
bool StorageManager::loadAuth(AuthRecord& a) {
    Preferences p;
    if (!p.begin("auth", true)) return false;
    bool ok = p.getBytes("record", &a, sizeof a) == sizeof a;
    p.end();
    return ok;
}
void StorageManager::saveAuth(const AuthRecord& a) {
    Preferences p;
    if (!p.begin("auth", false)) return;
    p.putBytes("record", &a, sizeof a);
    p.end();
}
void StorageManager::apPassword(char out[13]) {
    Preferences p;
    out[0] = 0;
    if (!p.begin("auth", false)) { randomText(out, 10); return; }
    p.getString("ap", out, 13);
    if (strlen(out) < 8) {
        randomText(out, 10);
        p.putString("ap", out);
    }
    p.end();
}
