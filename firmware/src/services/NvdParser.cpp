#include "services/NvdParser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

time_t parseIsoUtc(const char* s) {
    int y, mo, d, h, mi, sec;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &sec) != 6) return 0;
    if (y < 1990 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || sec > 60) return 0;
    y -= mo <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t days = (int64_t)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return (time_t)(days * 86400 + h * 3600 + mi * 60 + sec);
}
void formatIsoUtc(time_t t, char* out, size_t size) {
    struct tm g;
    gmtime_r(&t, &g);
    strftime(out, size, "%Y-%m-%dT%H:%M:%S.000", &g);
}

// Level layout: 0 {root} 1 [vulnerabilities] 2 {item} 3 {cve} 4.. contents of the CVE.
// stack_[n].key is the key currently being read at level n.

bool NvdParser::feed(const char* data, size_t len) {
    for (size_t i = 0; i < len && ok_; i++) ok_ = step(data[i]);
    return ok_;
}

void NvdParser::putCode(uint16_t c) {
    if (c < 0x20) put(' ');
    else if (c < 0x80) put((char)c);
    else if (c < 0x800) { put(0xC0 | c >> 6); put(0x80 | (c & 0x3F)); }
    else if (c >= 0xD800 && c < 0xE000) put('?');
    else { put(0xE0 | c >> 12); put(0x80 | (c >> 6 & 0x3F)); put(0x80 | (c & 0x3F)); }
}

bool NvdParser::step(char c) {
    if (inString_) {
        if (unicode_) {
            int v = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
            if (v < 0) return false;
            code_ = code_ << 4 | v;
            if (!--unicode_) putCode(code_);
        } else if (escape_) {
            escape_ = false;
            if (c == 'u') { unicode_ = 4; code_ = 0; }
            else put(c == 'n' || c == 't' || c == 'r' || c == 'b' || c == 'f' ? ' ' : c);
        } else if (c == '\\') {
            escape_ = true;
        } else if (c == '"') {
            inString_ = false;
            token_[len_] = 0;
            if (expectKey_) copyText(stack_[depth_ - 1].key, sizeof stack_[0].key, token_);
            else value(true);
        } else {
            put(c);
        }
        return true;
    }
    if (inLiteral_) {
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '.' || c == '-' || c == '+' || c == 'E') { put(c); return true; }
        inLiteral_ = false;
        token_[len_] = 0;
        value(false);
    }
    switch (c) {
        case ' ': case '\t': case '\r': case '\n': return true;
        case '{': return push(false);
        case '[': return push(true);
        case '}': return pop(false);
        case ']': return pop(true);
        case ':': if (!depth_ || !expectKey_) return false; expectKey_ = false; return true;
        case ',': if (!depth_) return false; expectKey_ = !stack_[depth_ - 1].array; return true;
        case '"': if (!depth_) return false; inString_ = true; len_ = 0; return true;
        default:
            if (!depth_ || expectKey_) return false;
            if (c != '-' && !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z')) return false;
            inLiteral_ = true; len_ = 0; put(c);
            return true;
    }
}

bool NvdParser::push(bool array) {
    if (depth_ == MAX_DEPTH || (started_ && !depth_)) return false;
    if (depth_ == 3 && at(0, "vulnerabilities") && at(2, "cve")) {
        rec_ = {}; desc_[0] = 0; rejected_ = false; cpeHit_ = -1;
    }
    started_ = true;
    stack_[depth_].array = array;
    stack_[depth_].key[0] = 0;
    depth_++;
    if (depth_ == 6 && at(3, "descriptions")) english_ = false;
    expectKey_ = !array;
    return true;
}

bool NvdParser::pop(bool array) {
    if (!depth_ || stack_[depth_ - 1].array != array) return false;
    depth_--;
    expectKey_ = false;
    if (depth_ == 3 && at(0, "vulnerabilities") && at(2, "cve")) finishRecord();
    return true;
}

void NvdParser::value(bool isString) {
    if (depth_ == 1 && !isString && at(0, "totalResults")) { total_ = atoi(token_); return; }
    if (depth_ < 4 || !at(0, "vulnerabilities") || !at(2, "cve")) return;
    const char* key = stack_[depth_ - 1].key;

    if (depth_ == 4) {
        if (!strcmp(key, "id")) copyText(rec_.id, sizeof rec_.id, token_);
        else if (!strcmp(key, "published")) rec_.published = parseIsoUtc(token_);
        else if (!strcmp(key, "lastModified")) rec_.modified = parseIsoUtc(token_);
        else if (!strcmp(key, "vulnStatus")) rejected_ = !strcmp(token_, "Rejected");
    } else if (at(3, "descriptions") && depth_ == 6) {
        if (!strcmp(key, "lang")) english_ = !strcmp(token_, "en");
        else if (!strcmp(key, "value") && english_ && !desc_[0]) copyText(desc_, sizeof desc_, token_);
    } else if (at(3, "metrics") && depth_ >= 6) {
        // CVSS v2 has no Critical rating, so only v3.x and v4 are considered.
        if (strncmp(stack_[4].key, "cvssMetricV", 11) || stack_[4].key[11] == '2') return;
        if (!strcmp(key, "baseScore")) {
            int s = (int)(atof(token_) * 10 + 0.5);
            if (s > rec_.score10 && s <= 100) rec_.score10 = s;
        } else if (!strcmp(key, "baseSeverity")) {
            Severity s = !strcmp(token_, "CRITICAL") ? Severity::Critical : !strcmp(token_, "HIGH") ? Severity::High : Severity::None;
            if (s > rec_.severity) rec_.severity = s;
        }
    } else if (at(3, "configurations") && cpeHit_ < 0) {
        // "vulnerable" precedes "criteria"; false marks a platform the product merely runs on.
        if (!strcmp(key, "vulnerable")) vulnerable_ = token_[0] == 't';
        else if (!strcmp(key, "criteria") && vulnerable_) cpeHit_ = CveMatcher::matchCpe(list_, n_, token_);
    }
}

void NvdParser::finishRecord() {
    records_++;
    if (rejected_ || strncmp(rec_.id, "CVE-", 4) || rec_.severity == Severity::None) return;
    int hit = cpeHit_;
    rec_.match = MatchType::Cpe;
    if (hit < 0) {
        hit = CveMatcher::matchKeyword(list_, n_, desc_);
        rec_.match = MatchType::Keyword;
    }
    if (hit < 0) return;
    copyText(rec_.product, sizeof rec_.product, list_[hit].name);
    copyText(rec_.summary, sizeof rec_.summary, desc_);
    sink_(rec_, ctx_);
}
