#include "services/CVEMonitor.h"
#include <ctype.h>
#include <string.h>

const char* severityName(Severity s) { return s == Severity::Critical ? "critical" : s == Severity::High ? "high" : "none"; }

/** Calls fn(start, length) for each non-empty '|'-separated part until it returns true. */
template <typename F> static bool anyPart(const char* s, F fn) {
    while (*s) {
        size_t n = strcspn(s, "|");
        if (n && fn(s, n)) return true;
        s += n;
        if (*s) s++;
    }
    return false;
}

int CveMatcher::matchCpe(const WatchItem* list, size_t n, const char* criteria) {
    if (strncmp(criteria, "cpe:2.3:", 8) || !criteria[8] || criteria[9] != ':') return -1;
    const char* vendor = criteria + 10;           // skip the part letter: "vendor:product:version..."
    for (size_t i = 0; i < n; i++)
        if (list[i].enabled && anyPart(list[i].cpe, [&](const char* p, size_t len) { return !strncasecmp(vendor, p, len); })) return (int)i;
    return -1;
}

int CveMatcher::matchKeyword(const WatchItem* list, size_t n, const char* text) {
    for (size_t i = 0; i < n; i++) {
        if (!list[i].enabled) continue;
        bool hit = anyPart(list[i].keyword, [&](const char* p, size_t len) {
            for (const char* t = text; *t; t++) {
                if (strncasecmp(t, p, len)) continue;
                if ((t == text || !isalnum((unsigned char)t[-1])) && !isalnum((unsigned char)t[len])) return true;
            }
            return false;
        });
        if (hit) return (int)i;
    }
    return -1;
}

static uint32_t hashId(const char* s) {
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

bool CVEMonitor::shouldSync(uint32_t now, time_t wall, bool online) const {
    if (!cfg_->enabled || syncing_ || !online || !timeValid(wall)) return false;
    if (force_) return true;
    if (scheduled_) return reached(now, nextAt_);
    return wall - lastSync_ >= (time_t)cfg_->intervalHours * 3600 || lastSync_ > wall;
}

SyncWindow CVEMonitor::beginSync(time_t wall) {
    syncing_ = true;
    force_ = false;
    time_t from = lastSync_ && lastSync_ <= wall ? lastSync_ : wall - FIRST_LOOKBACK_S;
    if (wall - from > MAX_CATCHUP_S) from = wall - MAX_CATCHUP_S;
    time_t to = wall - from > CHUNK_S ? from + CHUNK_S : wall;
    return {from, to};
}

void CVEMonitor::finishSync(bool ok, const char* error, const SyncWindow& w, bool truncated, uint32_t now, time_t wall) {
    syncing_ = false;
    scheduled_ = true;
    uint32_t wait;
    if (ok) {
        failures_ = 0;
        error_[0] = 0;
        lastSync_ = w.to;             // saved per window, so an outage never leaves a gap
        truncated_ = truncated;
        dirty_ = true;
        wait = wall - w.to > 3600 ? 10 : (uint32_t)cfg_->intervalHours * 3600;
    } else {
        copyText(error_, sizeof error_, error);
        wait = 60UL << (failures_ < 6 ? failures_ : 6);
        if (wait > 3600) wait = 3600;
        if (failures_ < 255) failures_++;
    }
    nextAt_ = now + wait * 1000;
}

bool CVEMonitor::wasSeen(uint32_t h) const {
    for (size_t i = 0; i < seenCount_; i++) if (seen_[i] == h) return true;
    return false;
}

bool CVEMonitor::ingest(const CveRecord& r, time_t wall) {
    if (r.severity == Severity::None || !r.id[0]) return false;
    for (size_t i = 0; i < count_; i++) {
        if (strcmp(items_[i].id, r.id)) continue;
        bool worse = r.severity > items_[i].severity;
        bool ack = items_[i].acknowledged && !worse;     // escalation re-alerts
        items_[i] = r;
        items_[i].acknowledged = ack;
        dirty_ = true;
        return worse;
    }
    if (r.published && wall - r.published > MAX_AGE_S) return false;
    uint32_t h = hashId(r.id);
    if (wasSeen(h)) return false;
    seen_[seenHead_] = h;
    seenHead_ = (seenHead_ + 1) % MAX_SEEN;
    if (seenCount_ < MAX_SEEN) seenCount_++;

    if (count_ == MAX_RECORDS) {
        // Evict the oldest acknowledged record, else the oldest High, else the oldest.
        size_t victim = 0;
        bool found = false;
        for (size_t i = 0; i < count_ && !found; i++) if (items_[i].acknowledged) { victim = i; found = true; }
        for (size_t i = 0; i < count_ && !found; i++) if (items_[i].severity == Severity::High) { victim = i; found = true; }
        memmove(&items_[victim], &items_[victim + 1], sizeof(CveRecord) * (count_ - victim - 1));
        count_--;
    }
    items_[count_++] = r;
    return dirty_ = true;
}

size_t CVEMonitor::unacknowledged() const {
    size_t n = 0;
    for (size_t i = 0; i < count_; i++) n += !items_[i].acknowledged;
    return n;
}
const CveRecord* CVEMonitor::top() const {
    const CveRecord* best = nullptr;
    for (size_t i = count_; i-- > 0;)
        if (!items_[i].acknowledged && (!best || items_[i].severity > best->severity)) best = &items_[i];
    return best;
}
bool CVEMonitor::acknowledge(const char* id) {
    for (size_t i = 0; i < count_; i++)
        if (!strcmp(items_[i].id, id)) { items_[i].acknowledged = true; return dirty_ = true; }
    return false;
}
void CVEMonitor::acknowledgeAll() {
    for (size_t i = 0; i < count_; i++) items_[i].acknowledged = true;
    dirty_ = true;
}

void CVEMonitor::write(JsonArray out) const {
    for (size_t i = count_; i-- > 0;) {          // newest first
        const CveRecord& r = items_[i];
        JsonObject o = out.add<JsonObject>();
        o["id"] = r.id;
        o["summary"] = r.summary;
        o["product"] = r.product;
        o["severity"] = severityName(r.severity);
        o["score10"] = r.score10;
        o["match"] = r.match == MatchType::Cpe ? "cpe" : "keyword";
        o["published"] = (int64_t)r.published;
        o["modified"] = (int64_t)r.modified;
        o["acknowledged"] = r.acknowledged;
    }
}
void CVEMonitor::writeSeen(JsonArray out) const {
    size_t start = seenCount_ < MAX_SEEN ? 0 : seenHead_;
    for (size_t i = 0; i < seenCount_; i++) out.add(seen_[(start + i) % MAX_SEEN]);
}
void CVEMonitor::read(JsonObjectConst in) {
    count_ = seenCount_ = seenHead_ = 0;
    lastSync_ = (time_t)(in["lastSync"] | (int64_t)0);
    JsonArrayConst items = in["items"];
    for (size_t i = items.size(); i-- > 0 && count_ < MAX_RECORDS;) {
        JsonObjectConst o = items[i];
        CveRecord r = {};
        copyText(r.id, sizeof r.id, o["id"] | "");
        copyText(r.summary, sizeof r.summary, o["summary"] | "");
        copyText(r.product, sizeof r.product, o["product"] | "");
        const char* sev = o["severity"] | "";
        r.severity = !strcmp(sev, "critical") ? Severity::Critical : !strcmp(sev, "high") ? Severity::High : Severity::None;
        if (strncmp(r.id, "CVE-", 4) || r.severity == Severity::None) continue;
        r.score10 = o["score10"] | (uint8_t)0;
        r.match = !strcmp(o["match"] | "", "cpe") ? MatchType::Cpe : MatchType::Keyword;
        r.published = (time_t)(o["published"] | (int64_t)0);
        r.modified = (time_t)(o["modified"] | (int64_t)0);
        r.acknowledged = o["acknowledged"] | false;
        items_[count_++] = r;
    }
    for (JsonVariantConst v : in["seen"].as<JsonArrayConst>()) {
        if (seenCount_ == MAX_SEEN) break;
        seen_[seenCount_++] = v.as<uint32_t>();
    }
    seenHead_ = seenCount_ % MAX_SEEN;
    dirty_ = false;
}
