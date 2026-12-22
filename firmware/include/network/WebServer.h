#pragma once
#include <esp_http_server.h>
#include "core/PikachuCore.h"
#include "network/AuthManager.h"
#include "network/WiFiManager.h"

/** Dashboard files and REST API, on ESP-IDF's HTTP server task. */
class DashboardServer {
public:
    DashboardServer(PikachuCore& c, AuthManager& a, WiFiManager& w) : core_(c), auth_(a), wifi_(w) {}
    bool begin();
private:
    PikachuCore& core_;
    AuthManager& auth_;
    WiFiManager& wifi_;
    httpd_handle_t server_ = nullptr;

    static esp_err_t onApi(httpd_req_t* r);
    static esp_err_t onFile(httpd_req_t* r);
    esp_err_t api(httpd_req_t* r);
    /** Handles an authenticated request with the lock held. Returns the HTTP status. */
    int route(int method, char* path, JsonObjectConst in, JsonDocument& out);
    void status(JsonObject o);
    void battery(JsonObject o);
    void productivity(JsonObject o);
    void system(JsonObject o);
};
