#include "network/AuthManager.h"
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <string.h>

static bool sameBytes(const void* a, const void* b, size_t n) {   // constant time
    const volatile uint8_t *x = (const uint8_t*)a, *y = (const uint8_t*)b;
    uint8_t d = 0;
    while (n--) d |= *x++ ^ *y++;
    return !d;
}
static void token(char out[33]) {
    uint8_t b[16];
    esp_fill_random(b, sizeof b);
    for (int i = 0; i < 16; i++) snprintf(out + i * 2, 3, "%02x", b[i]);
}

bool AuthManager::derive(const char* pw, const uint8_t salt[16], uint8_t out[32]) {
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    bool ok = !mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) &&
              !mbedtls_pkcs5_pbkdf2_hmac(&ctx, (const uint8_t*)pw, strlen(pw), salt, 16, 4000, 32, out);
    mbedtls_md_free(&ctx);
    return ok;
}

bool AuthManager::setPassword(const char* pw) {
    size_t n = pw ? strlen(pw) : 0;
    if (n < MIN_PASSWORD || n > MAX_PASSWORD) return false;
    AuthRecord r;
    esp_fill_random(r.salt, sizeof r.salt);
    if (!derive(pw, r.salt, r.hash)) return false;
    record_ = r;
    has_ = true;
    memset(sessions_, 0, sizeof sessions_);
    failures_ = 0;
    locked_ = false;
    storage_.saveAuth(record_);
    return true;
}

uint32_t AuthManager::lockedFor(uint32_t now) const {
    return locked_ && !reached(now, lockUntil_) ? (lockUntil_ - now) / 1000 + 1 : 0;
}

AuthManager::Login AuthManager::login(const char* pw, uint32_t now, char sid[33], char csrf[33]) {
    if (lockedFor(now)) return Login::Locked;
    locked_ = false;
    uint8_t h[32];
    if (!has_ || !pw || strlen(pw) > MAX_PASSWORD || !derive(pw, record_.salt, h) || !sameBytes(h, record_.hash, 32)) {
        if (failures_ < 250) failures_++;
        if (failures_ >= 5) {                       // 30 s, doubling to 16 min
            uint8_t k = failures_ - 5;
            lockUntil_ = now + (30000UL << (k < 5 ? k : 5));
            locked_ = true;
        }
        return Login::Wrong;
    }
    failures_ = 0;
    Session* s = &sessions_[0];
    for (auto& x : sessions_) {                     // a free slot, else the least recently used
        if (!x.sid[0]) { s = &x; break; }
        if (now - x.used > now - s->used) s = &x;
    }
    token(s->sid);
    token(s->csrf);
    s->created = s->used = now;
    strcpy(sid, s->sid);
    strcpy(csrf, s->csrf);
    return Login::Ok;
}

const char* AuthManager::check(const char* sid, uint32_t now) {
    if (!sid || strlen(sid) != 32) return nullptr;
    for (auto& s : sessions_) {
        if (!s.sid[0] || !sameBytes(s.sid, sid, 32)) continue;
        if (now - s.used > IDLE_MS || now - s.created > MAX_MS) { s = {}; return nullptr; }
        s.used = now;
        return s.csrf;
    }
    return nullptr;
}
void AuthManager::logout(const char* sid) {
    for (auto& s : sessions_) if (s.sid[0] && sid && !strcmp(s.sid, sid)) s = {};
}
