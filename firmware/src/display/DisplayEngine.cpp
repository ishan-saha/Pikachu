#include "display/DisplayEngine.h"
#include <Arduino.h>
#include <stdarg.h>
#include "HardwareConfig.h"
#include "display/Expressions.h"

static void hms(uint32_t s, char* out, size_t n) {
    if (s >= 3600) snprintf(out, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    else snprintf(out, n, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

bool DisplayEngine::render(const PikachuCore& c, uint32_t now) {
    if (!oled_.ready()) return false;
    DisplayMode mode = c.screen();
    bool urgent = c.notice() != Notice::None;
    uint8_t fps = mode == DisplayMode::Sleep ? 2 : c.quiet() && !urgent ? 5 : 15;
    if (c.touch.holdPercent(now)) fps = 15;
    if (!anim_.frameDue(now, fps)) return false;

    Adafruit_GFX& g = oled_.gfx();
    Expression e = c.personality.current(now);
    bool face = mode == DisplayMode::Personality || mode == DisplayMode::Celebration;
    uint32_t t = anim_.elapsed((uint16_t)mode << 8 | (face ? (uint8_t)e : c.menuIndex()), now);

    oled_.clear();
    oled_.setBrightness(mode == DisplayMode::Sleep ? 1 : c.quiet() && !urgent ? c.config.display.brightness / 4 + 1 : c.config.display.brightness);
    g.setTextColor(1);
    g.setTextWrap(false);

    switch (mode) {
        case DisplayMode::Personality: {
            drawEyes(g, poseFor(e, t));
            if (!c.net.online) g.drawPixel(126, 1, 1);
            if (c.battery.state() >= BatteryState::Low) batteryIcon(114, 0, c);
            if (c.productivity.phase() != PomodoroPhase::Idle) {
                char m[12];
                snprintf(m, sizeof m, "%u", (unsigned)((c.productivity.phaseLeft(now) + 59) / 60));
                g.setTextSize(1);
                g.setCursor(0, 0);
                g.print(m);
            }
            break;
        }
        case DisplayMode::Celebration:
            if (t % 3000 < 1900) drawEyes(g, poseFor(Expression::Celebration, t));
            else center(12, 1, c.messageText());
            AnimationManager::confetti(g, t);
            break;
        case DisplayMode::Sleep: {
            EyePose p;
            p.left = p.right = EyeShape::Closed;
            p.dy = 4;
            drawEyes(g, p);
            AnimationManager::sleepZ(g, t);
            break;
        }
        case DisplayMode::Clock: clock(c); break;
        case DisplayMode::Battery: battery(c); break;
        case DisplayMode::Productivity: productivity(c, now); break;
        case DisplayMode::Cve: cve(c, t); break;
        case DisplayMode::Provisioning: provisioning(c, t); break;
        case DisplayMode::Diagnostics: diagnostics(c, t); break;
        case DisplayMode::Reminder:
            if (const Reminder* r = c.reminders.firstDue()) {
                char at[8];
                ClockEngine::formatTime(r->scheduledAt, c.config.clock.use24h, at, sizeof at);
                header(r->meeting ? "MEETING" : "REMINDER", at);
                AnimationManager::scrollText(g, r->title, 0, 13, 128, t);
                AnimationManager::scrollText(g, r->description[0] ? r->description : "Tap ok  2x snooze", 0, 24, 128, t);
            }
            break;
        case DisplayMode::Hydration:
            AnimationManager::waterDrop(g, 14, t);
            g.setTextSize(1);
            g.setCursor(34, 4);  g.print("Time for water");
            g.setCursor(34, 18); g.print("Tap ok 2x later");
            break;
        case DisplayMode::Menu:
            header("MENU", "hold=ok");
            g.setTextSize(1);
            g.setCursor(0, 13); g.print("> "); g.print(PikachuCore::MENU[c.menuIndex()]);
            g.setCursor(12, 24); g.print(PikachuCore::MENU[(c.menuIndex() + 1) % PikachuCore::MENU_COUNT]);
            break;
        case DisplayMode::Message:
            center(3, 1, c.messageTitle());
            AnimationManager::scrollText(g, c.messageText(), strlen(c.messageText()) > 21 ? 0 : (128 - (int)strlen(c.messageText()) * 6) / 2, 18, 128, t);
            break;
    }
    if (uint8_t p = c.touch.holdPercent(now)) {      // hold feedback, with a tick at the menu threshold
        g.fillRect(0, 30, 128, 2, 0);
        g.drawFastHLine(0, 31, p * 128 / 100, 1);
        g.drawFastVLine(c.config.touch.longMs * 128UL / c.config.touch.veryLongMs, 29, 3, 1);
    }
    return true;
}

void DisplayEngine::line(int y, const char* fmt, ...) {
    char b[32];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    oled_.gfx().setTextSize(1);
    oled_.gfx().setCursor(0, y);
    oled_.gfx().print(b);
}
void DisplayEngine::center(int y, uint8_t size, const char* s) {
    int x = (128 - (int)strlen(s) * 6 * size) / 2;
    oled_.gfx().setTextSize(size);
    oled_.gfx().setCursor(x < 0 ? 0 : x, y);
    oled_.gfx().print(s);
}
void DisplayEngine::header(const char* title, const char* right) {
    line(0, "%s", title);
    oled_.gfx().setCursor(128 - strlen(right) * 6, 0);
    oled_.gfx().print(right);
    oled_.gfx().drawFastHLine(0, 9, 128, 1);
}
void DisplayEngine::batteryIcon(int x, int y, const PikachuCore& c) {
    if (c.battery.state() == BatteryState::Unavailable) return;
    Adafruit_GFX& g = oled_.gfx();
    g.drawRect(x, y, 12, 7, 1);
    g.fillRect(x + 12, y + 2, 1, 3, 1);
    g.fillRect(x + 2, y + 2, c.battery.percent() * 8 / 100, 3, 1);
}
void DisplayEngine::wifiIcon(int x, int y, const PikachuCore& c) {
    Adafruit_GFX& g = oled_.gfx();
    int bars = !c.net.online ? 0 : c.net.rssi > -60 ? 4 : c.net.rssi > -70 ? 3 : c.net.rssi > -80 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        if (i < bars) g.fillRect(x + i * 3, y + 6 - i * 2, 2, i * 2 + 1, 1);
        else g.drawPixel(x + i * 3, y + 6, 1);
    }
}

void DisplayEngine::clock(const PikachuCore& c) {
    char b[24];
    ClockEngine::formatTime(c.wall(), c.config.clock.use24h, b, sizeof b);
    oled_.gfx().setTextSize(3);
    oled_.gfx().setCursor(0, 0);
    oled_.gfx().print(b);
    if (!c.config.clock.use24h && timeValid(c.wall())) {
        struct tm lt;
        time_t w = c.wall();
        localtime_r(&w, &lt);
        oled_.gfx().setTextSize(1);
        oled_.gfx().setCursor(94, 14);
        oled_.gfx().print(lt.tm_hour < 12 ? "AM" : "PM");
    }
    ClockEngine::formatDate(c.wall(), b, sizeof b);
    line(24, "%s", b);
    wifiIcon(97, 0, c);
    batteryIcon(114, 0, c);
}

void DisplayEngine::battery(const PikachuCore& c) {
    const BatteryMonitor& m = c.battery;
    if (m.state() == BatteryState::Unavailable) {
        header("BATTERY", "");
        line(13, "No sensing circuit");
        line(24, "Level unavailable");
        return;
    }
    Adafruit_GFX& g = oled_.gfx();
    g.drawRoundRect(0, 6, 44, 20, 3, 1);
    g.fillRect(44, 12, 3, 8, 1);
    bool blinkOff = m.state() == BatteryState::Critical && millis() / 400 & 1;
    if (!blinkOff) g.fillRect(3, 9, m.percent() * 38 / 100, 14, 1);
    char b[8];
    snprintf(b, sizeof b, "~%u%%", m.percent());
    g.setTextSize(2);
    g.setCursor(54, 2);
    g.print(b);
    g.setTextSize(1);
    g.setCursor(54, 22);
    g.print(m.state() == BatteryState::Critical ? "CRITICAL" : m.state() == BatteryState::Low ? "Low" : "Estimated");
}

void DisplayEngine::productivity(const PikachuCore& c, uint32_t now) {
    const ProductivityEngine& p = c.productivity;
    char b[16];
    switch (c.notice()) {
        case Notice::Countdown: header("COUNTDOWN", ""); center(15, 2, "Time's up"); return;
        case Notice::Pomodoro:
            header("POMODORO", "");
            center(13, 1, p.completed() == PomodoroPhase::Focus ? "Focus complete" : "Break over");
            center(24, 1, p.waiting() ? "Start next from menu" : p.phase() == PomodoroPhase::Focus ? "Focus started" : "Take a break");
            return;
        case Notice::Summary: {
            const DayStats* d = p.todayOrNull(c.wall());
            DayStats z = {};
            if (!d) d = &z;
            header("TODAY", "");
            line(13, "Focus %um  Pomo %u", d->focusMin, d->pomodoros);
            line(24, "Done %u  Water %u", d->reminders, d->hydration);
            return;
        }
        default: break;
    }
    if (p.phase() != PomodoroPhase::Idle) {
        header(p.phase() == PomodoroPhase::Focus ? "FOCUS" : p.phase() == PomodoroPhase::ShortBreak ? "SHORT BREAK" : "LONG BREAK", "");
        hms(p.phaseLeft(now), b, sizeof b);
    } else if (p.countdownRunning()) {
        header("COUNTDOWN", "");
        hms(p.countdownLeft(now), b, sizeof b);
    } else {
        header("STOPWATCH", p.stopwatchRunning() ? "" : "stopped");
        hms(p.stopwatchMs(now) / 1000, b, sizeof b);
    }
    center(14, 2, b);
}

void DisplayEngine::cve(const PikachuCore& c, uint32_t t) {
    const CveRecord* r = c.cve.top();
    if (!r) return;
    char right[16];
    if (r->score10) snprintf(right, sizeof right, "%u.%u", r->score10 / 10, r->score10 % 10);
    else right[0] = 0;
    header(r->severity == Severity::Critical ? "CRITICAL CVE" : "HIGH CVE", right);
    char more[14] = "";
    size_t n = c.cve.unacknowledged();
    if (n > 1) snprintf(more, sizeof more, "+%u", (unsigned)(n - 1));
    line(12, "%s", r->id);
    oled_.gfx().setCursor(128 - strlen(more) * 6, 12);
    oled_.gfx().print(more);
    char b[200];
    snprintf(b, sizeof b, "%s: %s", r->product, r->summary);
    AnimationManager::scrollText(oled_.gfx(), b, 0, 24, 128, t);
}

void DisplayEngine::provisioning(const PikachuCore& c, uint32_t t) {
    if (t % 12000 < 2500) { drawEyes(oled_.gfx(), poseFor(Expression::Connecting, t)); return; }
    line(0, "Wi-Fi PIKACHU-SETUP");
    line(12, "Pass %s", c.net.apPassword);
    line(24, "Open 192.168.4.1");
}

void DisplayEngine::diagnostics(const PikachuCore& c, uint32_t t) {
    if (t % 10000 < 5000) {
        line(0, "FW " FIRMWARE_VERSION "  %lum up", (unsigned long)(millis() / 60000));
        line(12, "Heap %uK min %uK", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024));
        line(24, "OLED 0x%02X  drop %u", oled_.address(), (unsigned)c.events.dropped());
    } else {
        line(0, "IP %s", c.net.online ? c.net.ip : "offline");
        line(12, "RSSI %d  NTP %s", c.net.rssi, ClockEngine::synced() ? "ok" : "no");
        line(24, "CVE %u new  %s", (unsigned)c.cve.unacknowledged(), c.cve.lastError()[0] ? "error" : "ok");
    }
}
