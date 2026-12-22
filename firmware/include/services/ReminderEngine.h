#pragma once
#include "core/Config.h"

enum class Recurrence : uint8_t { Once, Daily, Weekly, Custom };
enum class ReminderStatus : uint8_t { Scheduled, Due, Snoozed, Acknowledged, Dismissed, Completed };
enum class ReminderAction : uint8_t { Acknowledge, Dismiss, Snooze, Complete };

struct Reminder {
    uint32_t id;
    char title[33];
    char description[97];
    time_t scheduledAt;       // next (or current) occurrence, UTC
    Recurrence recurrence;
    uint8_t weekdays;         // Weekly: bit 0 = Sunday
    uint16_t everyMin;        // Custom: minutes between occurrences
    bool meeting;
    uint8_t leadMin;          // notify this many minutes early
    bool enabled;
    ReminderStatus status;
    time_t snoozeUntil;
    time_t completedAt;
};
struct ReminderLog { uint32_t id; char title[33]; time_t at; ReminderAction action; };

class ReminderEngine {
public:
    static constexpr size_t MAX_REMINDERS = 32;
    static constexpr size_t MAX_HISTORY = 40;

    /** Marks reminders that became due. Returns the id of the last one, or 0. */
    uint32_t update(time_t now);
    Reminder* find(uint32_t id);
    const Reminder* firstDue() const;
    const Reminder* nextUpcoming() const;
    size_t count() const { return count_; }
    size_t dueCount() const;
    /** `id` 0 creates; otherwise updates the fields present. Returns the id, or 0 and `error`. */
    uint32_t upsert(uint32_t id, JsonObjectConst in, time_t now, const char*& error);
    bool remove(uint32_t id);
    bool act(uint32_t id, ReminderAction action, uint16_t snoozeMin, time_t now);
    /** True once when completing a reminder finished every daily reminder for today. */
    bool takeAllDailyDone() { bool d = allDone_; allDone_ = false; return d; }

    void write(JsonArray out) const;
    void writeHistory(JsonArray out) const;
    void read(JsonArrayConst items, JsonArrayConst history);
    bool takeDirty() { bool d = dirty_; dirty_ = false; return d; }
    static time_t nextOccurrence(const Reminder& r, time_t after);

private:
    Reminder items_[MAX_REMINDERS];
    size_t count_ = 0;
    ReminderLog history_[MAX_HISTORY];
    size_t historyCount_ = 0;
    uint32_t nextId_ = 1;
    bool dirty_ = false, allDone_ = false;
    void log(const Reminder& r, ReminderAction a, time_t now);
    static bool parse(Reminder& r, JsonObjectConst in, const char*& error);
};
const char* reminderActionName(ReminderAction a);
bool reminderActionFromName(const char* s, ReminderAction& out);
