#pragma once
#include <functional>
#include <stddef.h>
#include <stdint.h>

enum class EventType : uint8_t {
    TouchSingle, TouchDouble, TouchTriple, TouchFive, TouchSeven, TouchLong, TouchVeryLong,
    SecretSuperHappy, SecretWink, SecretMischief, SecretDiagnostics,
    BatteryUpdated, BatteryLow, BatteryCritical,
    ReminderDue, HydrationDue,
    SleepEnter, SleepExit,
    WifiConnected, WifiDisconnected, ProvisioningStarted,
    CveAlert, PomodoroComplete, CountdownComplete, DailyRemindersDone,
    DisplayFault, Count
};

struct Event { EventType type; int32_t arg; };

/**
 * Bounded FIFO event queue. Overflow policy:
 *  - ordinary events: the oldest ordinary event is dropped to make room;
 *  - critical events: never dropped. If the queue holds only critical events the
 *    new one is latched per type and delivered when the queue drains.
 * Every drop is counted and shown in diagnostics. Not thread safe: callers hold the core lock.
 */
class EventManager {
public:
    static constexpr size_t CAPACITY = 24;
    static constexpr size_t MAX_HANDLERS = 40;
    using Handler = std::function<void(const Event&)>;

    bool subscribe(EventType type, Handler handler);
    void publish(EventType type, int32_t arg = 0);
    void dispatch();
    uint32_t dropped() const { return dropped_; }
    size_t pending() const { return count_; }
    static bool isCritical(EventType type);

private:
    struct Slot { EventType type; Handler fn; };
    Slot handlers_[MAX_HANDLERS];
    size_t handlerCount_ = 0;
    Event queue_[CAPACITY];
    size_t head_ = 0, count_ = 0;
    uint32_t latched_ = 0;
    int32_t latchedArg_[(size_t)EventType::Count] = {};
    uint32_t dropped_ = 0;
    void deliver(const Event& e);
};
