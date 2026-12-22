#pragma once
#include "storage/StorageManager.h"

/** Dashboard password (salted PBKDF2-SHA256), sessions and login throttling. Used by the web server task. */
class AuthManager {
public:
    static constexpr size_t MIN_PASSWORD = 8, MAX_PASSWORD = 64;
    explicit AuthManager(StorageManager& s) : storage_(s) {}
    void begin() { has_ = storage_.loadAuth(record_); }
    bool hasPassword() const { return has_; }
    bool setPassword(const char* password);       // ends every session
    enum class Login : uint8_t { Ok, Wrong, Locked };
    Login login(const char* password, uint32_t now, char sid[33], char csrf[33]);
    /** Returns the session's CSRF token, or nullptr when the session is unknown or expired. */
    const char* check(const char* sid, uint32_t now);
    void logout(const char* sid);
    uint32_t lockedFor(uint32_t now) const;       // seconds

private:
    static constexpr uint32_t IDLE_MS = 30UL * 60000, MAX_MS = 12UL * 3600000;
    struct Session { char sid[33]; char csrf[33]; uint32_t created, used; };
    StorageManager& storage_;
    AuthRecord record_ = {};
    bool has_ = false, locked_ = false;
    Session sessions_[4] = {};
    uint8_t failures_ = 0;
    uint32_t lockUntil_ = 0;
    static bool derive(const char* password, const uint8_t salt[16], uint8_t out[32]);
};
