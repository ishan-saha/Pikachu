#include "network/WebServer.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <lwip/sockets.h>
#include <string>
#include "HardwareConfig.h"
#include "core/CoreLock.h"
#include "network/SetupPage.h"

static constexpr size_t MAX_BODY = 8192;

static const char* statusText(int s) {
    switch (s) {
        case 200: return "200 OK";
        case 201: return "201 Created";
        case 202: return "202 Accepted";
        case 400: return "400 Bad Request";
        case 401: return "401 Unauthorized";
        case 403: return "403 Forbidden";
        case 404: return "404 Not Found";
        case 405: return "405 Method Not Allowed";
        case 409: return "409 Conflict";
        case 413: return "413 Payload Too Large";
        case 429: return "429 Too Many Requests";
        default: return "500 Internal Server Error";
    }
}

/** IPv4 address (host order) of either end of the connection; 0 if it is not IPv4. */
static uint32_t endpoint(httpd_req_t* r, bool peer) {
    struct sockaddr_storage a;
    socklen_t n = sizeof a;
    int fd = httpd_req_to_sockfd(r);
    if ((peer ? getpeername(fd, (struct sockaddr*)&a, &n) : getsockname(fd, (struct sockaddr*)&a, &n)) != 0) return 0;
    if (a.ss_family == AF_INET) return ntohl(((struct sockaddr_in*)&a)->sin_addr.s_addr);
    if (a.ss_family == AF_INET6) {
        const uint8_t* b = (const uint8_t*)&((struct sockaddr_in6*)&a)->sin6_addr;
        static const uint8_t MAPPED[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
        if (!memcmp(b, MAPPED, 12)) return (uint32_t)b[12] << 24 | b[13] << 16 | b[14] << 8 | b[15];
    }
    return 0;
}
static bool isLocal(httpd_req_t* r) {
    uint32_t ip = endpoint(r, true);
    return ip >> 24 == 10 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8 || ip >> 16 == 0xA9FE;
}

static void securityHeaders(httpd_req_t* r) {
    httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
}
static esp_err_t sendJson(httpd_req_t* r, int status, const JsonDocument& doc) {
    std::string s;
    serializeJson(doc, s);
    securityHeaders(r);
    httpd_resp_set_status(r, statusText(status));
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, s.data(), s.size());
}
static esp_err_t sendError(httpd_req_t* r, int status, const char* message) {
    JsonDocument d;
    d["error"] = message;
    esp_err_t e = sendJson(r, status, d);
    // An unread body would be parsed as the next request, so drop the connection.
    return status == 413 ? ESP_FAIL : e;
}
static bool header(httpd_req_t* r, const char* name, char* out, size_t n) {
    out[0] = 0;
    return httpd_req_get_hdr_value_str(r, name, out, n) == ESP_OK;
}
static bool sessionCookie(httpd_req_t* r, char sid[33]) {
    char all[512];
    sid[0] = 0;
    if (!header(r, "Cookie", all, sizeof all)) return false;
    for (char *save, *p = strtok_r(all, "; ", &save); p; p = strtok_r(nullptr, "; ", &save))
        if (!strncmp(p, "sid=", 4) && strlen(p + 4) == 32) { strcpy(sid, p + 4); return true; }
    return false;
}

bool DashboardServer::begin() {
    if (server_) return true;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 10240;
    cfg.max_open_sockets = 4;
    cfg.lru_purge_enable = true;
    cfg.max_resp_headers = 10;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    if (httpd_start(&server_, &cfg) != ESP_OK) { server_ = nullptr; return false; }
    for (httpd_method_t m : {HTTP_GET, HTTP_POST, HTTP_PUT, HTTP_DELETE}) {
        httpd_uri_t u = {};
        u.uri = "/api/*"; u.method = m; u.handler = onApi; u.user_ctx = this;
        httpd_register_uri_handler(server_, &u);
    }
    httpd_uri_t files = {};
    files.uri = "/*"; files.method = HTTP_GET; files.handler = onFile; files.user_ctx = this;
    httpd_register_uri_handler(server_, &files);
    return true;
}

// ---- static files ----------------------------------------------------------------------------

esp_err_t DashboardServer::onFile(httpd_req_t* r) {
    if (!isLocal(r)) return sendError(r, 403, "Local network only");
    securityHeaders(r);
    std::string path(r->uri, strcspn(r->uri, "?"));

    if (endpoint(r, false) == 0xC0A80401) {               // arrived over PIKACHU-SETUP
        httpd_resp_set_type(r, "text/html; charset=utf-8");
        httpd_resp_set_hdr(r, "Cache-Control", "no-store");
        return httpd_resp_send(r, SETUP_PAGE, HTTPD_RESP_USE_STRLEN);
    }
    static const char* const FILES[][3] = {
        {"/", "/dashboard/index.html", "text/html; charset=utf-8"},
        {"/style.css", "/dashboard/style.css", "text/css"},
        {"/app.js", "/dashboard/app.js", "text/javascript"},
    };
    for (auto& f : FILES) {                                // a fixed list, so record files are never served
        if (path != f[0]) continue;
        File file = LittleFS.open(f[1], "r");
        if (!file) {
            httpd_resp_set_status(r, "503 Service Unavailable");
            return httpd_resp_sendstr(r, "Dashboard files are missing. Run: pio run -t uploadfs");
        }
        httpd_resp_set_type(r, f[2]);
        httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
        httpd_resp_set_hdr(r, "Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
        char buf[1024];
        while (size_t n = file.read((uint8_t*)buf, sizeof buf))
            if (httpd_resp_send_chunk(r, buf, n) != ESP_OK) { file.close(); return ESP_FAIL; }
        file.close();
        return httpd_resp_send_chunk(r, nullptr, 0);
    }
    return sendError(r, 404, "Not found");
}

// ---- API entry: size limits, authentication, CSRF ----------------------------------------------

esp_err_t DashboardServer::onApi(httpd_req_t* r) { return static_cast<DashboardServer*>(r->user_ctx)->api(r); }

esp_err_t DashboardServer::api(httpd_req_t* r) {
    if (!isLocal(r)) return sendError(r, 403, "Local network only");
    if (r->content_len > MAX_BODY) return sendError(r, 413, "Request too large");
    std::string body(r->content_len, 0);
    for (size_t got = 0; got < body.size();) {
        int n = httpd_req_recv(r, &body[got], body.size() - got);
        if (n <= 0) return ESP_FAIL;                       // timeout or disconnect closes the socket
        got += n;
    }
    char path[80];
    size_t len = strcspn(r->uri + 4, "?");
    if (len >= sizeof path) return sendError(r, 404, "Not found");
    memcpy(path, r->uri + 4, len);                         // keeps the slash: "/status"
    path[len] = 0;

    JsonDocument in, out;
    if (!body.empty() && (deserializeJson(in, body, DeserializationOption::NestingLimit(6)) || !in.is<JsonObject>()))
        return sendError(r, 400, "Body must be a JSON object");
    std::string().swap(body);

    char token[40], sid[33];
    bool hasToken = header(r, "X-CSRF-Token", token, sizeof token);
    bool hasSid = sessionCookie(r, sid);
    uint32_t now = millis();

    // First-time setup and Wi-Fi changes: only over the password-protected access point.
    if (!strcmp(path, "/setup")) {
        if (endpoint(r, false) != 0xC0A80401) return sendError(r, 403, "Only available on PIKACHU-SETUP");
        if (r->method == HTTP_POST) {
            if (!hasToken) return sendError(r, 403, "Missing token header");   // forces a CORS preflight
            const char *ssid = in["ssid"] | "", *pass = in["password"] | "", *dash = in["dashboardPassword"] | "";
            size_t pl = strlen(pass);
            if (!*ssid || strlen(ssid) > 32) return sendError(r, 400, "Network name must be 1 to 32 characters");
            if (pl && (pl < 8 || pl > 63)) return sendError(r, 400, "Wi-Fi password must be 8 to 63 characters");
            if (!auth_.hasPassword() && !auth_.setPassword(dash)) return sendError(r, 400, "Dashboard password must be 8 to 64 characters");
            Credentials c = {};
            strcpy(c.ssid, ssid);
            strcpy(c.password, pass);
            CoreLock lock;
            wifi_.tryCredentials(c);
        }
        {
            CoreLock lock;
            out["state"] = wifi_.attempt();
            out["ip"] = core_.net.online ? core_.net.ip : "";
        }
        out["needsPassword"] = !auth_.hasPassword();
        return sendJson(r, r->method == HTTP_POST ? 202 : 200, out);
    }
    if (!strcmp(path, "/login") && r->method == HTTP_POST) {
        if (!hasToken) return sendError(r, 403, "Missing token header");
        char csrf[33], cookie[96];
        AuthManager::Login l = auth_.login(in["password"] | "", now, sid, csrf);
        if (l == AuthManager::Login::Locked) return sendError(r, 429, "Too many attempts. Try again later.");
        if (l == AuthManager::Login::Wrong) return sendError(r, 401, "Wrong password");
        snprintf(cookie, sizeof cookie, "sid=%s; HttpOnly; SameSite=Strict; Path=/", sid);
        httpd_resp_set_hdr(r, "Set-Cookie", cookie);
        out["csrf"] = csrf;
        return sendJson(r, 200, out);
    }

    const char* csrf = hasSid ? auth_.check(sid, now) : nullptr;
    if (!csrf) return sendError(r, 401, "Sign in required");
    if (r->method != HTTP_GET && (!hasToken || strcmp(token, csrf))) return sendError(r, 403, "Invalid token");

    if (!strcmp(path, "/session")) { out["csrf"] = csrf; return sendJson(r, 200, out); }
    if (!strcmp(path, "/logout") && r->method == HTTP_POST) { auth_.logout(sid); return sendJson(r, 200, out); }
    if (!strcmp(path, "/system/password") && r->method == HTTP_PUT) {
        char s2[33], c2[33];
        AuthManager::Login l = auth_.login(in["current"] | "", now, s2, c2);
        if (l == AuthManager::Login::Locked) return sendError(r, 429, "Too many attempts. Try again later.");
        if (l == AuthManager::Login::Wrong) return sendError(r, 403, "Current password is wrong");
        if (!auth_.setPassword(in["next"] | "")) return sendError(r, 400, "New password must be 8 to 64 characters");
        return sendJson(r, 200, out);
    }

    int status;
    {
        CoreLock lock;
        status = route(r->method, path, in.as<JsonObjectConst>(), out);
    }
    if (out.overflowed()) return sendError(r, 500, "Out of memory");
    if (status == 404 && out.isNull()) return sendError(r, 404, "Not found");
    if (status == 405 && out.isNull()) return sendError(r, 405, "Method not allowed");
    if (out.isNull()) out["ok"] = true;
    return sendJson(r, status, out);
}

// ---- API routes --------------------------------------------------------------------------------

int DashboardServer::route(int m, char* path, JsonObjectConst in, JsonDocument& out) {
    const bool GET = m == HTTP_GET, POST = m == HTTP_POST, PUT = m == HTTP_PUT, DEL = m == HTTP_DELETE;
    auto is = [&](const char* p) { return !strcmp(path, p); };
    auto bad = [&](const char* field) { out["error"] = std::string("Invalid value: ") + (field ? field : "request"); return 400; };
    uint32_t now = millis();
    time_t wall = ClockEngine::now();

    if (is("/status")) { if (!GET) return 405; status(out.to<JsonObject>()); return 200; }
    if (is("/system")) { if (!GET) return 405; system(out.to<JsonObject>()); return 200; }
    if (is("/system/restart")) { if (!POST) return 405; core_.request(PikachuCore::Restart); return 202; }
    if (is("/system/backup")) {
        if (GET) { ConfigCodec::writeAll(core_.config, out.to<JsonObject>(), false); return 200; }
        if (!PUT) return 405;
        const char* error = nullptr;
        if (!ConfigCodec::readAll(core_.config, in, error)) return bad(error);
        for (size_t i = 0; i < ConfigCodec::SECTION_COUNT; i++) core_.configChanged(ConfigCodec::SECTIONS[i]);
        return 200;
    }
    if (is("/celebrate")) { if (!POST) return 405; core_.celebrate("Hooray!"); return 200; }
    if (is("/notifications/clear")) {
        if (!POST) return 405;
        for (Notice n : {Notice::Summary, Notice::Pomodoro, Notice::Countdown, Notice::BatteryLow}) core_.state.clear(n);
        return 200;
    }

    if (is("/reminders")) {
        if (GET) {
            JsonObject o = out.to<JsonObject>();
            core_.reminders.write(o["items"].to<JsonArray>());
            core_.reminders.writeHistory(o["history"].to<JsonArray>());
            return 200;
        }
        if (!POST) return 405;
        const char* error = nullptr;
        uint32_t id = core_.reminders.upsert(0, in, wall, error);
        if (!id) { if (error && !strcmp(error, "limit")) { out["error"] = "Reminder limit reached"; return 409; } return bad(error); }
        out["id"] = id;
        return 201;
    }
    if (!strncmp(path, "/reminders/", 11)) {
        char* end;
        uint32_t id = strtoul(path + 11, &end, 10);
        if (!id || !core_.reminders.find(id)) return 404;
        if (!*end) {
            if (DEL) { core_.reminders.remove(id); return 200; }
            if (!PUT) return 405;
            const char* error = nullptr;
            return core_.reminders.upsert(id, in, wall, error) ? 200 : bad(error);
        }
        if (strcmp(end, "/action")) return 404;
        if (!POST) return 405;
        ReminderAction a;
        int snooze = in["snoozeMin"] | 10;
        if (!reminderActionFromName(in["action"], a)) return bad("action");
        if (snooze < 1 || snooze > 1440) return bad("snoozeMin");
        return core_.reminderAction(id, a, snooze) ? 200 : bad("action");
    }

    if (is("/productivity") && GET) { productivity(out.to<JsonObject>()); return 200; }
    if (is("/productivity/start") || is("/productivity/stop")) {
        if (!POST) return 405;
        const char* type = in["type"] | "pomodoro";
        bool start = is("/productivity/start");
        ProductivityEngine& p = core_.productivity;
        if (!strcmp(type, "pomodoro")) start ? p.startPomodoro(now) : p.stopPomodoro();
        else if (!strcmp(type, "stopwatch")) start ? p.startStopwatch(now) : p.stopStopwatch(now);
        else if (!strcmp(type, "stopwatchReset") && !start) p.resetStopwatch();
        else if (!strcmp(type, "focus")) p.setFocusMode(start);
        else if (!strcmp(type, "countdown")) {
            if (!start) p.stopCountdown();
            else if (!p.startCountdown(now, in["seconds"] | 0U)) return bad("seconds");
        } else return bad("type");
        if (start && strcmp(type, "focus")) core_.state.show(DisplayMode::Productivity, now, 15000);
        return 200;
    }

    if (is("/hydration/drink")) { if (!POST) return 405; core_.hydrationAnswer(true); return 200; }
    if (is("/hydration/snooze")) { if (!POST) return 405; core_.hydrationAnswer(false); return 200; }

    if (is("/sleep/now")) { if (!POST) return 405; core_.sleep.sleepNow(SleepReason::Manual); return 200; }
    if (is("/sleep/wake")) { if (!POST) return 405; core_.sleep.wake(now); return 200; }

    if (is("/cve") && GET) {
        JsonObject o = out.to<JsonObject>();
        o["enabled"] = core_.config.cve.enabled;
        o["syncing"] = core_.cve.syncing();
        o["lastSync"] = (int64_t)core_.cve.lastSync();
        o["error"] = core_.cve.lastError();
        o["truncated"] = core_.cve.truncated();
        o["unacknowledged"] = core_.cve.unacknowledged();
        core_.cve.write(o["items"].to<JsonArray>());
        return 200;
    }
    if (is("/cve/sync")) { if (!POST) return 405; core_.cve.requestSync(); return 202; }
    if (is("/cve/ack")) {
        if (!POST) return 405;
        if (in["all"] | false) { core_.cve.acknowledgeAll(); return 200; }
        return core_.cve.acknowledge(in["id"] | "") ? 200 : 404;
    }

    // Settings: /cve/config and /productivity/config, otherwise /<section>.
    const char* section = is("/cve/config") ? "cve" : is("/productivity/config") ? "productivity" : path + 1;
    if (!ConfigCodec::isSection(section)) return 404;
    if (GET) {
        JsonObject o = out.to<JsonObject>();
        ConfigCodec::write(core_.config, section, o, false);
        if (!strcmp(section, "personality")) {
            o["mood"] = expressionName(core_.personality.mood());
            o["expression"] = expressionName(core_.personality.current(now));
        } else if (!strcmp(section, "battery")) battery(o);
        else if (!strcmp(section, "clock")) {
            o["synced"] = ClockEngine::synced();
            o["lastSync"] = (int64_t)core_.clock.lastSync();
            o["now"] = (int64_t)wall;
        } else if (!strcmp(section, "sleep")) o["state"] = sleepReasonName(core_.sleep.reason());
        else if (!strcmp(section, "hydration")) {
            o["due"] = core_.hydration.due();
            o["secondsLeft"] = core_.hydration.secondsLeft();
        }
        return 200;
    }
    if (!PUT) return 405;
    Expression e = Expression::Happy;
    bool pick = !strcmp(section, "personality") && !in["expression"].isNull();
    if (pick && !expressionFromName(in["expression"], e)) return bad("expression");
    const char* error = nullptr;
    if (!ConfigCodec::read(core_.config, section, in, error)) return bad(error);
    if (pick) core_.personality.select(e, now);
    core_.configChanged(section);
    return 200;
}

void DashboardServer::status(JsonObject o) {
    uint32_t now = millis();
    char t[8];
    ClockEngine::formatTime(ClockEngine::now(), core_.config.clock.use24h, t, sizeof t);
    o["time"] = (int64_t)ClockEngine::now();
    o["localTime"] = t;
    o["synced"] = ClockEngine::synced();
    o["mood"] = expressionName(core_.personality.mood());
    o["expression"] = expressionName(core_.personality.current(now));
    o["sleep"] = sleepReasonName(core_.sleep.reason());
    o["focus"] = core_.productivity.focusing();
    battery(o["battery"].to<JsonObject>());
    JsonObject w = o["wifi"].to<JsonObject>();
    w["online"] = core_.net.online;
    w["ssid"] = core_.net.ssid;
    w["ip"] = core_.net.ip;
    w["rssi"] = core_.net.rssi;
    JsonObject c = o["cve"].to<JsonObject>();
    c["lastSync"] = (int64_t)core_.cve.lastSync();
    c["unacknowledged"] = core_.cve.unacknowledged();
    c["syncing"] = core_.cve.syncing();
    c["error"] = core_.cve.lastError();
    static const char* const N[] = {"", "Daily summary", "Pomodoro phase complete", "Countdown finished", "Hydration due",
        "Battery low", "High-severity CVE", "Reminder due", "Critical CVE", "Battery critical"};
    JsonArray a = o["notifications"].to<JsonArray>();
    for (uint8_t i = (uint8_t)Notice::Count - 1; i > 0; i--) if (core_.state.pending((Notice)i)) a.add(N[i]);
    if (const Reminder* r = core_.reminders.nextUpcoming()) {
        JsonObject n = o["nextReminder"].to<JsonObject>();
        n["title"] = r->title;
        n["at"] = (int64_t)(r->status == ReminderStatus::Snoozed ? r->snoozeUntil : r->scheduledAt);
    }
}

void DashboardServer::battery(JsonObject o) {
    const BatteryMonitor& b = core_.battery;
    bool known = b.state() != BatteryState::Unavailable;
    o["supported"] = b.supported();
    o["state"] = batteryStateName(b.state());
    if (known) {
        o["percent"] = b.percent();
        o["millivolts"] = b.millivolts();
        o["measuredAt"] = (int64_t)b.measuredAt();
    }
    o["charging"] = nullptr;                  // the board exposes no charge status signal
    JsonArray h = o["history"].to<JsonArray>();
    for (size_t i = 0; i < b.historyCount(); i++) {
        JsonObject s = h.add<JsonObject>();
        s["at"] = (int64_t)b.sample(i).at;
        s["percent"] = b.sample(i).pct;
    }
}

void DashboardServer::productivity(JsonObject o) {
    uint32_t now = millis();
    const ProductivityEngine& p = core_.productivity;
    ConfigCodec::write(core_.config, "productivity", o["config"].to<JsonObject>(), false);
    o["phase"] = phaseName(p.phase());
    o["waiting"] = p.waiting();
    o["phaseLeft"] = p.phaseLeft(now);
    o["cycle"] = p.cycle();
    o["stopwatchMs"] = p.stopwatchMs(now);
    o["stopwatchRunning"] = p.stopwatchRunning();
    o["countdownLeft"] = p.countdownLeft(now);
    o["focusMode"] = p.manualFocus();
    p.write(o["days"].to<JsonArray>());
}

void DashboardServer::system(JsonObject o) {
    o["firmware"] = FIRMWARE_VERSION;
    o["uptime"] = millis() / 1000;
    o["heapFree"] = ESP.getFreeHeap();
    o["heapMin"] = ESP.getMinFreeHeap();
    o["heapLargest"] = ESP.getMaxAllocHeap();
    o["fsUsed"] = LittleFS.usedBytes();
    o["fsTotal"] = LittleFS.totalBytes();
    o["rssi"] = core_.net.rssi;
    o["cpuMhz"] = getCpuFrequencyMhz();
    o["eventsDropped"] = core_.events.dropped();
}
