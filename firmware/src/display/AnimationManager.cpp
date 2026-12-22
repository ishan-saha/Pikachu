#include "display/AnimationManager.h"
#include <string.h>

bool AnimationManager::frameDue(uint32_t now, uint8_t fps) {
    if (now - last_ < 1000u / fps) return false;
    last_ = now;
    return true;
}

uint32_t AnimationManager::elapsed(uint16_t key, uint32_t now) {
    if (key != key_) { key_ = key; start_ = now; }
    return now - start_;
}

void AnimationManager::confetti(Adafruit_GFX& g, uint32_t t) {
    for (uint32_t i = 0; i < 26; i++) {
        uint32_t seed = i * 2654435761u;
        int x = (seed >> 8) % 128, speed = 14 + (seed >> 20) % 22;
        int y = (t * speed / 1000 + (seed >> 14) % 40) % 40 - 4;
        x += (t / 160 + i) % 4 - 1;
        if (i & 1) g.drawPixel(x, y, 2); else g.fillRect(x, y, 2, 2, 2);   // 2 = invert, visible over the eyes
    }
}

void AnimationManager::waterDrop(Adafruit_GFX& g, int x, uint32_t t) {
    uint32_t p = t % 1600;
    if (p < 1000) {
        int y = 4 + p * 14 / 1000;
        g.fillCircle(x, y + 5, 5, 1);
        g.fillTriangle(x - 5, y + 3, x + 5, y + 3, x, y - 5, 1);
        g.drawPixel(x - 2, y + 5, 0);
        g.drawPixel(x - 2, y + 6, 0);
    } else {
        int r = (p - 1000) / 55;
        g.drawFastHLine(x - r, 28, r * 2, 1);
        g.drawPixel(x - r / 2, 25 - r / 3, 1);
        g.drawPixel(x + r / 2, 25 - r / 3, 1);
    }
}

void AnimationManager::sleepZ(Adafruit_GFX& g, uint32_t t) {
    for (int i = 0; i < 3; i++) {
        uint32_t p = (t + i * 1300) % 3900;
        g.setTextSize(1);
        g.setCursor(102 + p / 260, 20 - (int)(p / 200));
        g.print(p < 1800 ? 'z' : 'Z');
    }
}

void AnimationManager::scrollText(Adafruit_GFX& g, const char* text, int x, int y, int w, uint32_t t) {
    int chars = w / 6, len = strlen(text), offset = 0;
    if (len > chars) {
        uint32_t steps = len - chars, cycle = steps * 180 + 3000, p = t % cycle;   // pause 1.5 s at both ends
        offset = p < 1500 ? 0 : (p - 1500) / 180;
        if (offset > (int)steps) offset = steps;
    }
    g.setTextSize(1);
    g.setTextWrap(false);
    g.setCursor(x, y);
    for (int i = 0; i < chars && text[offset + i]; i++) {
        unsigned char c = text[offset + i];
        g.print((char)(c < 0x80 ? c : '?'));               // the built-in font is ASCII only
    }
}
