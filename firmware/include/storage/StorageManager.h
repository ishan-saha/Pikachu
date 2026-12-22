#pragma once
#include <string>
#include "core/PikachuCore.h"

struct Credentials { char ssid[33]; char password[64]; };
struct AuthRecord { uint8_t salt[16]; uint8_t hash[32]; };

/** NVS holds settings and credentials; LittleFS holds records. */
class StorageManager {
public:
    bool begin();
    bool filesystemReady() const { return fs_; }

    void loadConfig(Config& c);
    bool saveConfig(const Config& c);
    void loadRecords(PikachuCore& core);
    /** Writes changed record files, at most once per 10 s, to limit flash wear. */
    void saveDirty(PikachuCore& core, uint32_t now, bool force = false);

    bool loadCredentials(Credentials& c);
    void saveCredentials(const Credentials& c);
    bool loadAuth(AuthRecord& a);
    void saveAuth(const AuthRecord& a);
    /** Random per-device setup password, created on first use. */
    void apPassword(char out[13]);

private:
    bool fs_ = false;
    bool pending_[3] = {};
    uint32_t lastWrite_ = 0;
    bool readFile(const char* path, JsonDocument& doc);
    bool writeFile(const char* path, const JsonDocument& doc);
};
void randomText(char* out, size_t chars);
