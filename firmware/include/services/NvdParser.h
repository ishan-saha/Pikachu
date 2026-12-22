#pragma once
#include "services/CVEMonitor.h"

/**
 * Streaming parser for NVD CVE API 2.0 responses. A single record can run to hundreds
 * of kilobytes of CPE data, so nothing is buffered: characters are fed one by one and only the
 * needed fields are kept. Memory use is fixed regardless of the response size.
 */
class NvdParser {
public:
    using Sink = void (*)(const CveRecord&, void*);
    NvdParser(const WatchItem* list, size_t n, Sink sink, void* ctx) : list_(list), n_(n), sink_(sink), ctx_(ctx) {}
    /** Returns false once the document is known to be malformed. */
    bool feed(const char* data, size_t len);
    bool complete() const { return ok_ && started_ && depth_ == 0 && total_ >= 0; }
    int32_t totalResults() const { return total_; }
    uint32_t records() const { return records_; }

private:
    static constexpr uint8_t MAX_DEPTH = 16;
    struct Level { bool array; char key[20]; };
    const WatchItem* list_; size_t n_; Sink sink_; void* ctx_;
    Level stack_[MAX_DEPTH]; uint8_t depth_ = 0;
    char token_[640]; size_t len_ = 0;
    bool inString_ = false, escape_ = false, inLiteral_ = false, expectKey_ = false, ok_ = true, started_ = false;
    uint8_t unicode_ = 0; uint16_t code_ = 0;
    int32_t total_ = -1; uint32_t records_ = 0;

    CveRecord rec_{}; char desc_[640] = ""; bool english_ = false, rejected_ = false, vulnerable_ = true;
    int cpeHit_ = -1;

    bool step(char c);
    void put(char c) { if (len_ < sizeof(token_) - 1) token_[len_++] = c; }
    void putCode(uint16_t c);
    bool push(bool array);
    bool pop(bool array);
    void value(bool isString);
    bool at(uint8_t level, const char* key) const { return level < depth_ && !strcmp(stack_[level].key, key); }
    void finishRecord();
};
/** Parses "2026-12-22T10:15:00.000" as UTC; returns 0 when malformed. */
time_t parseIsoUtc(const char* s);
void formatIsoUtc(time_t t, char* out, size_t size);
