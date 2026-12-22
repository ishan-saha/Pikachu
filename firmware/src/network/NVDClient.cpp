#include "network/NVDClient.h"
#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <memory>
#include "HardwareConfig.h"
#include "core/CoreLock.h"
#include "services/NvdParser.h"

static constexpr int PAGE_SIZE = 40, MAX_PAGES = 60, MAX_TRIES = 3;
static constexpr size_t MAX_BYTES = 6 * 1024 * 1024;      // per response; streamed, never stored
static constexpr uint32_t MAX_TIME = 180000;

bool NVDClient::begin() { return xTaskCreate(taskMain, "nvd", 9216, this, 1, nullptr) == pdPASS; }

void NVDClient::taskMain(void* self) {
    auto* c = static_cast<NVDClient*>(self);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        bool go;
        {
            CoreLock lock;
            const PikachuCore& k = c->core_;
            bool deferred = k.battery.state() == BatteryState::Critical ||
                            (k.sleep.asleep() && !k.config.sleep.allowCriticalCve);
            go = !deferred && k.cve.shouldSync(millis(), ClockEngine::now(), k.net.online);
        }
        if (go) c->sync();
    }
}

void NVDClient::onRecord(const CveRecord& r, void* self) {
    auto* c = static_cast<NVDClient*>(self);
    CoreLock lock;
    c->foundNew_ |= c->core_.cve.ingest(r, ClockEngine::now());
}

void NVDClient::sync() {
    SyncWindow w;
    {
        CoreLock lock;
        w = core_.cve.beginSync(ClockEngine::now());
        watchCount_ = core_.config.watchCount;
        memcpy(watch_, core_.config.watch, sizeof watch_);
        strcpy(apiKey_, core_.config.cve.apiKey);
    }
    foundNew_ = false;
    bool truncated = false;
    const char* error = nullptr;
    // NVD does not allow v3 and v4 severity filters in one request. Duplicates are merged by ID.
    for (const char* f : {"cvssV3Severity=CRITICAL", "cvssV4Severity=CRITICAL", "cvssV3Severity=HIGH", "cvssV4Severity=HIGH"})
        if ((error = fetchSeverity(f, w, truncated))) break;

    CoreLock lock;
    core_.cve.finishSync(!error, error ? error : "", w, truncated, millis(), ClockEngine::now());
    core_.cveSyncFinished(foundNew_);
}

const char* NVDClient::fetchSeverity(const char* filter, const SyncWindow& w, bool& truncated) {
    char from[28], to[28], url[320];
    formatIsoUtc(w.from, from, sizeof from);
    formatIsoUtc(w.to, to, sizeof to);
    int32_t total = 0;
    for (int page = 0; page == 0 || page * PAGE_SIZE < total; page++) {
        if (page == MAX_PAGES) { truncated = true; return nullptr; }
        snprintf(url, sizeof url,
                 "https://services.nvd.nist.gov/rest/json/cves/2.0?noRejected&%s&lastModStartDate=%s&lastModEndDate=%s"
                 "&resultsPerPage=%d&startIndex=%d", filter, from, to, PAGE_SIZE, page * PAGE_SIZE);
        const char* error = nullptr;
        for (int attempt = 0;; attempt++) {
            // Public limit is 5 requests per 30 s, or 50 with a key.
            uint32_t gap = (apiKey_[0] ? 1000 : 6500) + (attempt ? 10000UL << attempt : 0);
            uint32_t since = millis() - lastRequest_;
            if (lastRequest_ && since < gap) vTaskDelay(pdMS_TO_TICKS(gap - since));
            { CoreLock lock; if (!core_.net.online) return "Offline"; }
            Fetch r = fetchPage(url, total, error);
            lastRequest_ = millis();
            if (r == Fetch::Truncated) truncated = true;
            if (r == Fetch::Ok || r == Fetch::Truncated) break;
            if (r == Fetch::Fatal || attempt + 1 == MAX_TRIES) return error;
        }
    }
    return nullptr;
}

NVDClient::Fetch NVDClient::fetchPage(const char* url, int32_t& total, const char*& error) {
    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;       // full certificate validation
    cfg.timeout_ms = 20000;
    cfg.buffer_size = 2048;
    cfg.buffer_size_tx = 1024;
    cfg.user_agent = "pikachu-companion/" FIRMWARE_VERSION;
    cfg.disable_auto_redirect = true;
    std::unique_ptr<esp_http_client, esp_err_t (*)(esp_http_client_handle_t)> http(esp_http_client_init(&cfg), esp_http_client_cleanup);
    std::unique_ptr<NvdParser> parser(new (std::nothrow) NvdParser(watch_, watchCount_, onRecord, this));
    std::unique_ptr<char[]> buf(new (std::nothrow) char[1024]);
    if (!http || !parser || !buf) { error = "Out of memory"; return Fetch::Fatal; }
    if (apiKey_[0]) esp_http_client_set_header(http.get(), "apiKey", apiKey_);

    if (esp_http_client_open(http.get(), 0) != ESP_OK) { error = "Connection failed"; return Fetch::Retry; }
    if (esp_http_client_fetch_headers(http.get()) < 0) { error = "No response"; return Fetch::Retry; }
    int status = esp_http_client_get_status_code(http.get());
    if (status == 403 || status == 429) { error = "Rate limited or key refused"; return Fetch::Retry; }
    if (status >= 500) { error = "NVD unavailable"; return Fetch::Retry; }
    if (status != 200) { error = "NVD rejected the request"; return Fetch::Fatal; }

    size_t bytes = 0;
    uint32_t start = millis();
    for (;;) {
        int n = esp_http_client_read(http.get(), buf.get(), 1024);
        if (n < 0) { error = "Read failed"; return Fetch::Retry; }
        if (!n) break;
        if (!parser->feed(buf.get(), n)) { error = "Malformed response"; return Fetch::Retry; }
        bytes += n;
        if (bytes > MAX_BYTES || millis() - start > MAX_TIME) {
            if (parser->totalResults() < 0) { error = "Response too large"; return Fetch::Fatal; }
            total = parser->totalResults();
            return Fetch::Truncated;
        }
        vTaskDelay(1);
    }
    if (!parser->complete()) { error = "Incomplete response"; return Fetch::Retry; }
    total = parser->totalResults();
    return Fetch::Ok;
}
