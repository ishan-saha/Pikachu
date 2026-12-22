#include "core/PikachuCore.h"
#include <stdio.h>
#include <string.h>

const char* const PikachuCore::MENU[] = {"Pomodoro", "Stopwatch", "Focus mode", "I drank water", "Wi-Fi setup",
                                         "New password", "Diagnostics", "Sleep", "Exit"};
const uint8_t PikachuCore::MENU_COUNT = sizeof(MENU) / sizeof(MENU[0]);

void PikachuCore::begin(PersonalityEngine::Random rnd, uint32_t now, bool batterySupported) {
    now_ = now;
    clock.begin(config.clock);
    wall_ = ClockEngine::now();
    touch.begin(&config.touch);
    personality.begin(&config.personality, rnd, now);
    productivity.begin(&config.productivity);
    hydration.begin(&config.hydration, now);
    sleep.begin(&config.sleep, now);
    battery.begin(&config.battery, batterySupported);
    cve.begin(&config.cve);
    subscribe();
}

void PikachuCore::subscribe() {
    using E = EventType;
    auto on = [this](E t, EventManager::Handler h) { events.subscribe(t, std::move(h)); };

    on(E::TouchSingle, [this](const Event&) { state.show(DisplayMode::Clock, now_, 8000); });
    on(E::TouchDouble, [this](const Event&) { state.home(); personality.next(now_, wall_); });
    on(E::TouchTriple, [this](const Event&) { state.show(DisplayMode::Battery, now_, 6000); });
    on(E::TouchLong, [this](const Event&) { menu_ = 0; state.show(DisplayMode::Menu, now_, 12000); });
    on(E::TouchVeryLong, [this](const Event&) { state.home(); sleep.sleepNow(SleepReason::Manual); });
    on(E::TouchFive, [this](const Event&) { celebrate("Yay!"); });
    on(E::TouchSeven, [this](const Event&) {
        static const char* const LINES[] = {"Boo!", "Tickles!", "Wheee!", "Ta-da!"};
        personality.react(Expression::Excited, now_, 5000);
        showMessage("Surprise", LINES[now_ / 7 % 4], 2500);
    });
    on(E::SecretSuperHappy, [this](const Event&) { state.home(); personality.react(Expression::Excited, now_, 6000); });
    on(E::SecretWink, [this](const Event&) { state.home(); personality.react(Expression::Mischievous, now_, 2500); });
    on(E::SecretMischief, [this](const Event&) { state.home(); personality.react(Expression::Mischievous, now_, 20000); });
    on(E::SecretDiagnostics, [this](const Event&) { state.show(DisplayMode::Diagnostics, now_, 20000); });

    on(E::BatteryLow, [this](const Event&) { state.raise(Notice::BatteryLow, now_); });
    on(E::BatteryCritical, [this](const Event&) { state.clear(Notice::BatteryLow); state.raise(Notice::BatteryCritical, now_); });
    on(E::ReminderDue, [this](const Event&) { state.raise(Notice::Reminder, now_); });
    on(E::HydrationDue, [this](const Event&) { state.raise(Notice::Hydration, now_); });
    on(E::CveAlert, [this](const Event&) {
        const CveRecord* top = cve.top();
        if (top) state.raise(top->severity == Severity::Critical ? Notice::CveCritical : Notice::CveHigh, now_);
    });
    on(E::PomodoroComplete, [this](const Event&) { celebrate("Phase complete"); state.raise(Notice::Pomodoro, now_ + 1); });
    on(E::CountdownComplete, [this](const Event&) { state.raise(Notice::Countdown, now_); });
    on(E::DailyRemindersDone, [this](const Event&) { celebrate("All done today!"); });

    on(E::SleepEnter, [this](const Event&) { sleptAt_ = now_; state.home(); touch.cancel(); });
    on(E::SleepExit, [this](const Event&) {
        wakeUntil_ = now_ + 5000;
        personality.react(Expression::Excited, now_, 5000);
        state.home();
    });
    on(E::WifiConnected, [this](const Event&) { request(ResyncClock); });
}

void PikachuCore::update(bool level, uint32_t now, time_t wall) {
    now_ = now;
    wall_ = wall;

    Gesture g = touch.update(level, now);
    if (touch.takePressEdge()) {
        sleep.activity(now);
        if (sleep.asleep()) {
            sleep.wake(now);
            touch.cancel();                                     // the waking touch is not a command
        } else if (wakeUntil_ && !reached(now, wakeUntil_)) {
            wakeUntil_ = 0;
            personality.react(Expression::Shy, now, 6000);
            showMessage("Good to see you", "Hello there!", 3000);
            touch.cancel();
        } else if (state.mode() == DisplayMode::Celebration) {
            state.home();                                       // celebration is interruptible
            touch.cancel();
        }
    }
    if (g != Gesture::None) onGesture(g);

    if (reminders.update(wall)) events.publish(EventType::ReminderDue);
    if (reminders.takeAllDailyDone()) events.publish(EventType::DailyRemindersDone);
    if (hydration.update(now, sleep.asleep())) events.publish(EventType::HydrationDue);
    uint8_t signals = productivity.update(now, wall);
    if (signals & ProductivityEngine::PhaseComplete) events.publish(EventType::PomodoroComplete);
    if (signals & ProductivityEngine::CountdownDone) events.publish(EventType::CountdownComplete);
    switch (sleep.update(now, wall)) {
        case SleepEngine::Change::Entered: events.publish(EventType::SleepEnter); break;
        case SleepEngine::Change::Exited: events.publish(EventType::SleepExit); break;
        default: break;
    }
    dailyChecks();
    events.dispatch();
    state.update(now);
    reconcileNotices();
    personality.update(now, wall);
}

void PikachuCore::onGesture(Gesture g) {
    Notice n = notice();
    bool simple = g == Gesture::Single || g == Gesture::Double || g == Gesture::Triple || g == Gesture::LongPress;
    if (n != Notice::None && simple) return answerNotice(n, g);

    if (state.mode() == DisplayMode::Menu && simple) {
        if (g == Gesture::LongPress) return selectMenu();
        uint8_t steps = g == Gesture::Single ? 1 : g == Gesture::Double ? 2 : 3;
        menu_ = (menu_ + steps) % MENU_COUNT;
        return state.show(DisplayMode::Menu, now_, 12000);
    }
    switch (g) {
        case Gesture::Single: events.publish(EventType::TouchSingle); break;
        case Gesture::Double: events.publish(EventType::TouchDouble); break;
        case Gesture::Triple: events.publish(EventType::TouchTriple); break;
        case Gesture::FiveTap: events.publish(EventType::TouchFive); break;
        case Gesture::SevenTap: events.publish(EventType::TouchSeven); break;
        case Gesture::LongPress: events.publish(EventType::TouchLong); break;
        case Gesture::VeryLongPress: events.publish(EventType::TouchVeryLong); break;
        case Gesture::SuperHappy: events.publish(EventType::SecretSuperHappy); break;
        case Gesture::SecretWink: events.publish(EventType::SecretWink); break;
        case Gesture::MischiefCombo: events.publish(EventType::SecretMischief); break;
        case Gesture::Diagnostics: events.publish(EventType::SecretDiagnostics); break;
        default: break;
    }
}

// On a notice: tap = acknowledge, double tap = snooze, triple tap = complete, 2 s press = dismiss.
void PikachuCore::answerNotice(Notice n, Gesture g) {
    switch (n) {
        case Notice::Reminder:
            if (const Reminder* r = reminders.firstDue()) {
                ReminderAction a = g == Gesture::Single ? ReminderAction::Acknowledge
                                 : g == Gesture::Double ? ReminderAction::Snooze
                                 : g == Gesture::Triple ? ReminderAction::Complete : ReminderAction::Dismiss;
                reminderAction(r->id, a, 10);
            }
            break;
        case Notice::Hydration:
            if (g == Gesture::LongPress) { hydration.restart(now_); state.clear(Notice::Hydration); }
            else hydrationAnswer(g != Gesture::Double);
            break;
        case Notice::CveCritical:
        case Notice::CveHigh:
            if (g == Gesture::LongPress) cve.acknowledgeAll();
            else if (const CveRecord* top = cve.top()) cve.acknowledge(top->id);
            state.clear(n);
            if (cve.top()) events.publish(EventType::CveAlert);   // show the next one
            break;
        default:
            state.clear(n);
    }
}

void PikachuCore::selectMenu() {
    state.home();
    switch (menu_) {
        case 0:
            if (productivity.phase() != PomodoroPhase::Idle && !productivity.waiting()) productivity.stopPomodoro();
            else { productivity.startPomodoro(now_); state.show(DisplayMode::Productivity, now_, 15000); }
            break;
        case 1:
            if (productivity.stopwatchRunning()) productivity.stopStopwatch(now_);
            else { productivity.resetStopwatch(); productivity.startStopwatch(now_); }
            state.show(DisplayMode::Productivity, now_, 60000);
            break;
        case 2:
            productivity.setFocusMode(!productivity.manualFocus());
            showMessage("Focus mode", productivity.manualFocus() ? "On" : "Off", 2500);
            break;
        case 3: hydrationAnswer(true); showMessage("Hydration", "Logged. Nice!", 2500); break;
        case 4: request(StartProvisioning); break;
        case 5: request(NewPassword); break;
        case 6: state.show(DisplayMode::Diagnostics, now_, 20000); break;
        case 7: sleep.sleepNow(SleepReason::Manual); break;
        default: break;
    }
}

bool PikachuCore::reminderAction(uint32_t id, ReminderAction a, uint16_t snoozeMin) {
    if (!reminders.act(id, a, snoozeMin, wall_)) return false;
    if (a == ReminderAction::Complete) { productivity.today(wall_).reminders++; productivity.touchStats(); }
    state.clear(Notice::Reminder);          // reconcileNotices() raises it again if more are due
    return true;
}

void PikachuCore::hydrationAnswer(bool drank) {
    if (drank) {
        hydration.acknowledge(now_);
        productivity.today(wall_).hydration++;
        productivity.touchStats();
    } else {
        hydration.snooze(now_);
    }
    state.clear(Notice::Hydration);
}

/** Re-derives persistent notices from their engines, so none is lost to a reboot or a queue overflow. */
void PikachuCore::reconcileNotices() {
    bool due = reminders.firstDue();
    if (!due) state.clear(Notice::Reminder);
    else if (!state.pending(Notice::Reminder)) state.raise(Notice::Reminder, now_);

    if (!hydration.due()) state.clear(Notice::Hydration);

    const CveRecord* top = cve.top();
    if (!top) { state.clear(Notice::CveCritical); state.clear(Notice::CveHigh); }
    else if (top->severity != Severity::Critical) state.clear(Notice::CveCritical);
    else if (!state.pending(Notice::CveCritical)) state.raise(Notice::CveCritical, now_);
}

void PikachuCore::dailyChecks() {
    if (!timeValid(wall_) || sleep.asleep()) return;
    int32_t today = localDay(wall_);
    struct tm lt;
    localtime_r(&wall_, &lt);
    if (dateDay_ != today) {
        dateDay_ = today;
        for (uint8_t i = 0; i < config.dateCount; i++) {
            const SpecialDate& d = config.dates[i];
            if (d.month == lt.tm_mon + 1 && d.day == lt.tm_mday) celebrate(d.label[0] ? d.label : "Special day!");
        }
    }
    int minute = lt.tm_hour * 60 + lt.tm_min, at = config.productivity.summaryMinute;
    if (summaryDay_ != today && at >= 0 && minute >= at && minute < at + 5) {
        summaryDay_ = today;
        state.raise(Notice::Summary, now_);
    }
}

void PikachuCore::configChanged(const char* section) {
    if (!strcmp(section, "clock")) { clock.begin(config.clock); request(ResyncClock); }
    if (!strcmp(section, "hydration")) { hydration.restart(now_); state.clear(Notice::Hydration); }
    request(SaveConfig);
}

void PikachuCore::batteryReading(uint16_t mv) {
    bool worse = battery.submit(mv, now_, wall_);
    events.publish(EventType::BatteryUpdated, battery.percent());
    if (battery.state() == BatteryState::Critical) events.publish(EventType::BatteryCritical, battery.percent());
    else {
        state.clear(Notice::BatteryCritical);
        if (worse) events.publish(EventType::BatteryLow, battery.percent());
    }
}

void PikachuCore::cveSyncFinished(bool foundNew) { if (foundNew) events.publish(EventType::CveAlert); }

void PikachuCore::setOnline(bool online) {
    if (online == net.online) return;
    net.online = online;
    events.publish(online ? EventType::WifiConnected : EventType::WifiDisconnected);
}

void PikachuCore::celebrate(const char* message) {
    copyText(text_, sizeof text_, message);
    personality.react(Expression::Celebration, now_, 6000);
    state.show(DisplayMode::Celebration, now_, 6000);
}

void PikachuCore::showMessage(const char* title, const char* text, uint32_t ms) {
    copyText(title_, sizeof title_, title);
    copyText(text_, sizeof text_, text);
    state.show(DisplayMode::Message, now_, ms);
}

DisplayMode PikachuCore::screen() const {
    switch (notice()) {
        case Notice::None: break;
        case Notice::Reminder: return DisplayMode::Reminder;
        case Notice::Hydration: return DisplayMode::Hydration;
        case Notice::CveHigh: case Notice::CveCritical: return DisplayMode::Cve;
        case Notice::BatteryLow: case Notice::BatteryCritical: return DisplayMode::Battery;
        default:
            // Let a celebration finish before its notice takes the screen.
            return state.mode() == DisplayMode::Celebration ? DisplayMode::Celebration : DisplayMode::Productivity;
    }
    if (sleep.asleep()) return DisplayMode::Sleep;
    if (state.mode() != DisplayMode::Personality) return state.mode();
    return net.provisioning && !net.online ? DisplayMode::Provisioning : DisplayMode::Personality;
}

bool PikachuCore::quiet() const {
    if (sleep.asleep() || battery.state() == BatteryState::Critical) return true;
    uint32_t after = (uint32_t)config.display.quietAfterMin * 60000UL;
    return after && sleep.idleMs(now_) >= after;
}

uint32_t PikachuCore::deepSleepSeconds() const {
    if (!config.sleep.deepSleep || !sleep.asleep() || now_ - sleptAt_ < 30000) return 0;
    if (net.provisioning || productivity.anyActive() || cve.syncing() || notice() != Notice::None || touch.pressed()) return 0;
    uint32_t s = sleep.secondsToWake(wall_);
    if (!s) s = 12 * 3600;
    const Reminder* r = reminders.nextUpcoming();
    if (r && config.sleep.allowReminders && timeValid(wall_)) {
        time_t at = r->status == ReminderStatus::Snoozed ? r->snoozeUntil : r->scheduledAt - (time_t)r->leadMin * 60;
        if (at <= wall_) return 0;
        if ((uint32_t)(at - wall_) < s) s = at - wall_;
    }
    return s < 60 ? 0 : s;
}
