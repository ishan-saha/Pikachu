#pragma once
#include "core/Config.h"

enum class Severity : uint8_t { None, High, Critical };
enum class MatchType : uint8_t { None, Keyword, Cpe };

struct CveRecord {
    char id[24];
    char summary[161];
    char product[24];        // watchlist entry that matched
    Severity severity;
    uint8_t score10;         // CVSS x10, 0 = not available
    MatchType match;
    time_t published, modified;
    bool acknowledged;
};
struct SyncWindow { time_t from, to; };

class CveMatcher {
public:
    /** `criteria` is a CPE 2.3 string. Returns a watchlist index or -1. */
    static int matchCpe(const WatchItem* list, size_t n, const char* criteria);
    static int matchKeyword(const WatchItem* list, size_t n, const char* text);
};

class CVEMonitor {
public:
    static constexpr size_t MAX_RECORDS = 40;
    static constexpr size_t MAX_SEEN = 256;
    static constexpr time_t CHUNK_S = 86400;             // one request window
    static constexpr time_t FIRST_LOOKBACK_S = 86400;
    static constexpr time_t MAX_CATCHUP_S = 14 * 86400;
    static constexpr time_t MAX_AGE_S = 30 * 86400;      // ignore edits to older CVEs

    void begin(const CveConfig* cfg) { cfg_ = cfg; }
    bool shouldSync(uint32_t now, time_t wall, bool online) const;
    void requestSync() { force_ = true; }
    SyncWindow beginSync(time_t wall);
    /** Stores a matched record. Returns true when it is new. */
    bool ingest(const CveRecord& r, time_t wall);
    void finishSync(bool ok, const char* error, const SyncWindow& w, bool truncated, uint32_t now, time_t wall);

    bool syncing() const { return syncing_; }
    time_t lastSync() const { return lastSync_; }
    const char* lastError() const { return error_; }
    bool truncated() const { return truncated_; }
    size_t count() const { return count_; }
    size_t unacknowledged() const;
    /** Most severe unacknowledged record, newest first, or nullptr. */
    const CveRecord* top() const;
    bool acknowledge(const char* id);
    void acknowledgeAll();

    void write(JsonArray out) const;
    void writeSeen(JsonArray out) const;
    void read(JsonObjectConst in);
    bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }

private:
    const CveConfig* cfg_ = nullptr;
    CveRecord items_[MAX_RECORDS];
    size_t count_ = 0;
    uint32_t seen_[MAX_SEEN] = {}; size_t seenHead_ = 0, seenCount_ = 0;
    time_t lastSync_ = 0;
    uint32_t nextAt_ = 0; bool scheduled_ = false, force_ = false, syncing_ = false, dirty_ = false, truncated_ = false;
    uint8_t failures_ = 0;
    char error_[48] = "";
    bool wasSeen(uint32_t h) const;
};
const char* severityName(Severity s);
