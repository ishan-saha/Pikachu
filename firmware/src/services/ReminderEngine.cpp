#include "services/ReminderEngine.h"
#include <string.h>

static const char* const ACTIONS[] = {"acknowledge", "dismiss", "snooze", "complete"};
static const char* const RECUR[] = {"once", "daily", "weekly", "custom"};
static const char* const STATUS_NAMES[] = {"scheduled", "due", "snoozed", "acknowledged", "dismissed", "completed"};
const char* reminderActionName(ReminderAction a) { return ACTIONS[(uint8_t)a]; }

template <typename E, size_t N> static bool lookup(const char* const (&names)[N], const char* s, E& out) {
    for (uint8_t i = 0; s && i < N; i++) if (!strcmp(s, names[i])) { out = (E)i; return true; }
    return false;
}
bool reminderActionFromName(const char* s, ReminderAction& out) { return lookup(ACTIONS, s, out); }

static bool isOpen(const Reminder& r) {
    return r.enabled && (r.status == ReminderStatus::Scheduled || r.status == ReminderStatus::Due || r.status == ReminderStatus::Snoozed);
}
static time_t dueAt(const Reminder& r) {
    return r.status == ReminderStatus::Snoozed ? r.snoozeUntil : r.scheduledAt - (time_t)r.leadMin * 60;
}

time_t ReminderEngine::nextOccurrence(const Reminder& r, time_t after) {
    if (r.recurrence == Recurrence::Once) return 0;
    if (r.recurrence == Recurrence::Custom) {
        time_t step = (time_t)r.everyMin * 60;
        if (step <= 0) return 0;
        return r.scheduledAt > after ? r.scheduledAt : r.scheduledAt + ((after - r.scheduledAt) / step + 1) * step;
    }
    // Calendar arithmetic keeps the local time of day stable across DST changes.
    struct tm at, day;
    localtime_r(&r.scheduledAt, &at);
    localtime_r(&after, &day);
    for (int i = 0; i <= 8; i++) {
        struct tm c = day;
        c.tm_mday += i;
        c.tm_hour = at.tm_hour; c.tm_min = at.tm_min; c.tm_sec = 0;
        c.tm_isdst = -1;
        time_t t = mktime(&c);
        if (t <= after) continue;
        if (r.recurrence == Recurrence::Daily || (r.weekdays >> c.tm_wday & 1)) return t;
    }
    return 0;
}

uint32_t ReminderEngine::update(time_t now) {
    if (!timeValid(now)) return 0;
    uint32_t raised = 0;
    for (size_t i = 0; i < count_; i++) {
        Reminder& r = items_[i];
        if (!isOpen(r) || r.status == ReminderStatus::Due || now < dueAt(r)) continue;
        r.status = ReminderStatus::Due;
        raised = r.id;
        dirty_ = true;
    }
    return raised;
}

Reminder* ReminderEngine::find(uint32_t id) {
    for (size_t i = 0; i < count_; i++) if (items_[i].id == id) return &items_[i];
    return nullptr;
}
const Reminder* ReminderEngine::firstDue() const {
    const Reminder* best = nullptr;
    for (size_t i = 0; i < count_; i++) {
        const Reminder& r = items_[i];
        if (r.enabled && r.status == ReminderStatus::Due && (!best || r.scheduledAt < best->scheduledAt)) best = &r;
    }
    return best;
}
const Reminder* ReminderEngine::nextUpcoming() const {
    const Reminder* best = nullptr;
    for (size_t i = 0; i < count_; i++) {
        const Reminder& r = items_[i];
        if (isOpen(r) && r.status != ReminderStatus::Due && (!best || dueAt(r) < dueAt(*best))) best = &r;
    }
    return best;
}
size_t ReminderEngine::dueCount() const {
    size_t n = 0;
    for (size_t i = 0; i < count_; i++) n += items_[i].enabled && items_[i].status == ReminderStatus::Due;
    return n;
}

bool ReminderEngine::parse(Reminder& r, JsonObjectConst in, const char*& error) {
    auto fail = [&](const char* f) { error = f; return false; };
    if (!in["title"].isNull()) {
        const char* s = in["title"].as<const char*>();
        if (!s || !*s || strlen(s) >= sizeof r.title) return fail("title");
        copyText(r.title, sizeof r.title, s);
    }
    if (!in["description"].isNull()) {
        const char* s = in["description"].as<const char*>();
        if (!s || strlen(s) >= sizeof r.description) return fail("description");
        copyText(r.description, sizeof r.description, s);
    }
    if (!in["scheduledAt"].isNull()) {
        if (!in["scheduledAt"].is<int64_t>()) return fail("scheduledAt");
        int64_t t = in["scheduledAt"].as<int64_t>();
        if (t < MIN_VALID_TIME || t > 4102444800LL) return fail("scheduledAt");
        r.scheduledAt = (time_t)t;
    }
    if (!in["recurrence"].isNull() && !lookup(RECUR, in["recurrence"].as<const char*>(), r.recurrence)) return fail("recurrence");
    if (!in["weekdays"].isNull()) {
        if (!in["weekdays"].is<int>() || in["weekdays"].as<int>() < 0 || in["weekdays"].as<int>() > 127) return fail("weekdays");
        r.weekdays = in["weekdays"].as<int>();
    }
    if (!in["everyMin"].isNull()) {
        if (!in["everyMin"].is<int>() || in["everyMin"].as<int>() < 0 || in["everyMin"].as<int>() > 43200) return fail("everyMin");
        r.everyMin = in["everyMin"].as<int>();
    }
    if (!in["leadMin"].isNull()) {
        if (!in["leadMin"].is<int>() || in["leadMin"].as<int>() < 0 || in["leadMin"].as<int>() > 120) return fail("leadMin");
        r.leadMin = in["leadMin"].as<int>();
    }
    if (!in["meeting"].isNull()) { if (!in["meeting"].is<bool>()) return fail("meeting"); r.meeting = in["meeting"]; }
    if (!in["enabled"].isNull()) { if (!in["enabled"].is<bool>()) return fail("enabled"); r.enabled = in["enabled"]; }
    if (!r.title[0]) return fail("title");
    if (!r.scheduledAt) return fail("scheduledAt");
    if (r.recurrence == Recurrence::Weekly && !r.weekdays) return fail("weekdays");
    if (r.recurrence == Recurrence::Custom && r.everyMin < 5) return fail("everyMin");
    return true;
}

uint32_t ReminderEngine::upsert(uint32_t id, JsonObjectConst in, time_t now, const char*& error) {
    Reminder* existing = id ? find(id) : nullptr;
    if (id && !existing) { error = "id"; return 0; }
    if (!id && count_ == MAX_REMINDERS) { error = "limit"; return 0; }
    Reminder r = existing ? *existing : Reminder{};
    if (!existing) r.enabled = true;
    if (!parse(r, in, error)) return 0;

    bool retimed = !existing || !in["scheduledAt"].isNull() || !in["recurrence"].isNull() ||
                   !in["weekdays"].isNull() || !in["everyMin"].isNull();
    if (retimed) {
        r.status = ReminderStatus::Scheduled;
        r.snoozeUntil = 0;
        if (timeValid(now)) {
            if (r.recurrence == Recurrence::Once) {
                if (r.scheduledAt <= now) { error = "scheduledAt"; return 0; }
            } else if (r.recurrence == Recurrence::Weekly) {
                time_t from = r.scheduledAt - 1 > now ? r.scheduledAt - 1 : now;
                r.scheduledAt = nextOccurrence(r, from);
            } else if (r.scheduledAt <= now) {
                r.scheduledAt = nextOccurrence(r, now);
            }
        }
    }
    if (!existing) {
        r.id = nextId_++;
        existing = &items_[count_++];
    }
    *existing = r;
    dirty_ = true;
    return r.id;
}

bool ReminderEngine::remove(uint32_t id) {
    for (size_t i = 0; i < count_; i++) {
        if (items_[i].id != id) continue;
        for (; i + 1 < count_; i++) items_[i] = items_[i + 1];
        count_--;
        return dirty_ = true;
    }
    return false;
}

void ReminderEngine::log(const Reminder& r, ReminderAction a, time_t now) {
    if (historyCount_ == MAX_HISTORY) {
        memmove(history_, history_ + 1, sizeof(ReminderLog) * (MAX_HISTORY - 1));
        historyCount_--;
    }
    ReminderLog& l = history_[historyCount_++];
    l.id = r.id; l.at = now; l.action = a;
    memcpy(l.title, r.title, sizeof l.title);
}

bool ReminderEngine::act(uint32_t id, ReminderAction a, uint16_t snoozeMin, time_t now) {
    Reminder* r = find(id);
    if (!r || !isOpen(*r)) return false;
    if (a == ReminderAction::Snooze) {
        if (!snoozeMin || !timeValid(now)) return false;
        r->status = ReminderStatus::Snoozed;
        r->snoozeUntil = now + (time_t)snoozeMin * 60;
    } else {
        if (a == ReminderAction::Complete) r->completedAt = now;
        r->snoozeUntil = 0;
        // Skip past the occurrence being answered, even when it was answered early.
        time_t next = nextOccurrence(*r, now > r->scheduledAt ? now : r->scheduledAt);
        if (next) {
            r->scheduledAt = next;
            r->status = ReminderStatus::Scheduled;
        } else {
            r->status = a == ReminderAction::Complete ? ReminderStatus::Completed
                      : a == ReminderAction::Dismiss ? ReminderStatus::Dismissed : ReminderStatus::Acknowledged;
        }
    }
    log(*r, a, now);
    dirty_ = true;

    if (a == ReminderAction::Complete && r->recurrence == Recurrence::Daily) {
        bool all = true;
        for (size_t i = 0; i < count_; i++) {
            const Reminder& d = items_[i];
            if (d.enabled && d.recurrence == Recurrence::Daily && (!d.completedAt || localDay(d.completedAt) != localDay(now))) all = false;
        }
        allDone_ = all;
    }
    return true;
}

void ReminderEngine::write(JsonArray out) const {
    for (size_t i = 0; i < count_; i++) {
        const Reminder& r = items_[i];
        JsonObject o = out.add<JsonObject>();
        o["id"] = r.id;
        o["title"] = r.title;
        o["description"] = r.description;
        o["scheduledAt"] = (int64_t)r.scheduledAt;
        o["recurrence"] = RECUR[(uint8_t)r.recurrence];
        o["weekdays"] = r.weekdays;
        o["everyMin"] = r.everyMin;
        o["meeting"] = r.meeting;
        o["leadMin"] = r.leadMin;
        o["enabled"] = r.enabled;
        o["status"] = STATUS_NAMES[(uint8_t)r.status];
        o["snoozeUntil"] = (int64_t)r.snoozeUntil;
        o["completedAt"] = (int64_t)r.completedAt;
    }
}
void ReminderEngine::writeHistory(JsonArray out) const {
    for (size_t i = 0; i < historyCount_; i++) {
        JsonObject o = out.add<JsonObject>();
        o["id"] = history_[i].id;
        o["title"] = history_[i].title;
        o["at"] = (int64_t)history_[i].at;
        o["action"] = ACTIONS[(uint8_t)history_[i].action];
    }
}
void ReminderEngine::read(JsonArrayConst items, JsonArrayConst history) {
    count_ = historyCount_ = 0;
    nextId_ = 1;
    for (JsonObjectConst o : items) {
        Reminder r = {};
        r.enabled = true;
        const char* error = nullptr;
        r.id = o["id"] | 0U;
        // One damaged record is skipped without losing the rest.
        if (count_ == MAX_REMINDERS || !r.id || find(r.id) || !parse(r, o, error)) continue;
        lookup(STATUS_NAMES, o["status"].as<const char*>(), r.status);
        r.snoozeUntil = (time_t)(o["snoozeUntil"] | (int64_t)0);
        r.completedAt = (time_t)(o["completedAt"] | (int64_t)0);
        items_[count_++] = r;
        if (r.id >= nextId_) nextId_ = r.id + 1;
    }
    for (JsonObjectConst o : history) {
        ReminderLog l = {};
        if (historyCount_ == MAX_HISTORY || !lookup(ACTIONS, o["action"].as<const char*>(), l.action)) continue;
        l.id = o["id"] | 0U;
        l.at = (time_t)(o["at"] | (int64_t)0);
        copyText(l.title, sizeof l.title, o["title"] | "");
        history_[historyCount_++] = l;
    }
    dirty_ = false;
}
