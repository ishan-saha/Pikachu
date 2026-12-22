#include "display/Expressions.h"

static constexpr int EYE_W = 26, EYE_GAP = 22, CENTER_X = 64, CENTER_Y = 16;

/** Triangle wave from 0 to `amp` and back over `period` ms. */
static int wave(uint32_t t, uint32_t period, int amp) {
    uint32_t p = t % period, half = period / 2;
    return (p < half ? p : period - p) * amp / half;
}
/** Eye height for a blink that starts every `period` ms and lasts `len` ms. */
static uint8_t blink(uint32_t t, uint32_t period, uint32_t len, uint8_t open) {
    uint32_t p = t % period;
    if (p >= len) return open;
    uint32_t half = len / 2, d = p < half ? half - p : p - half;
    uint8_t h = open * d / half;
    return h < 2 ? 2 : h;
}

EyePose poseFor(Expression e, uint32_t t) {
    EyePose p;
    switch (e) {
        case Expression::Happy:
            p.left = p.right = t % 9000 < 3500 ? EyeShape::Happy : EyeShape::Round;
            p.openLeft = p.openRight = blink(t, 3700, 220, 24);
            if (t % 7000 < 900) p.dy = -wave(t % 7000, 450, 4);
            break;
        case Expression::Sleepy:
            p.openLeft = p.openRight = blink(t, 4200, 2200, 11);
            if (t % 9000 > 6500) p.left = p.right = EyeShape::Closed;
            p.dy = 3 + wave(t, 5000, 2);
            break;
        case Expression::Mischievous:
            p.dx = wave(t, 2600, 12) - 6;
            p.lookX = p.dx / 2;
            p.openLeft = p.openRight = 18;
            p.left = EyeShape::Angry;
            if (t % 2500 < 700) p.right = EyeShape::Closed;
            break;
        case Expression::Curious: {
            static const int8_t LOOK[][2] = {{0, 0}, {6, -2}, {6, 0}, {-6, -2}, {-6, 1}, {0, -4}};
            const int8_t* l = LOOK[t / 1100 % 6];
            p.lookX = l[0]; p.lookY = l[1];
            p.dx = l[0];
            p.openLeft = blink(t, 4900, 220, l[0] < 0 ? 26 : 21);
            p.openRight = blink(t, 4900, 220, l[0] > 0 ? 26 : 21);
            break;
        }
        case Expression::Grumpy:
            p.left = p.right = EyeShape::Angry;
            p.openLeft = p.openRight = blink(t, 5200, 260, 14);
            p.dy = 2;
            if (t % 6000 < 500) p.dx = (t / 60 & 1) ? 2 : -2;
            break;
        case Expression::Excited:
            p.openLeft = p.openRight = blink(t, 700, 180, 26);
            p.dy = -wave(t, 420, 5) + 2;
            break;
        case Expression::Shy:
            if (t % 4000 < 1400) p.left = p.right = EyeShape::Hidden;
            else { p.lookY = 4; p.lookX = -5; p.openLeft = p.openRight = 18; p.dy = 4; }
            break;
        case Expression::Playful: {
            static const Expression MIX[] = {Expression::Happy, Expression::Excited, Expression::Mischievous, Expression::Curious, Expression::Shy};
            uint32_t slot = t / 1800;
            return poseFor(MIX[(slot * 7 + slot / 3) % 5], t % 1800 + 400);
        }
        case Expression::Thinking:
            p.lookX = 5; p.lookY = -5;
            p.openLeft = blink(t, 3000, 220, 22);
            p.openRight = blink(t, 3000, 220, 16);
            break;
        case Expression::Connecting:
            p.lookX = wave(t, 1600, 14) - 7;
            p.dx = p.lookX / 2;
            p.openLeft = p.openRight = 20;
            break;
        case Expression::Alert:
            p.openLeft = p.openRight = t % 600 < 300 ? 28 : 24;
            break;
        case Expression::Celebration:
            p.left = p.right = t % 1200 < 800 ? EyeShape::Happy : EyeShape::Round;
            p.openLeft = p.openRight = blink(t, 600, 160, 24);
            p.dy = -wave(t, 360, 6) + 3;
            break;
        default: break;
    }
    return p;
}

static void drawEye(Adafruit_GFX& g, int cx, int cy, EyeShape shape, int h, int lookX, int lookY, bool isLeft) {
    int x = cx - EYE_W / 2, y = cy - h / 2;
    switch (shape) {
        case EyeShape::Hidden:
            g.fillRect(x + 4, 28, EYE_W - 8, 2, 1);
            return;
        case EyeShape::Closed:
            g.fillRoundRect(x, cy + 1, EYE_W, 3, 1, 1);
            return;
        case EyeShape::Happy:                              // upward arc
            for (int i = 0; i < 4; i++) g.drawCircleHelper(cx, cy + 6 + (i & 1), 12 - i, 1 | 2, 1);
            return;
        default: break;
    }
    if (h <= 4) { g.fillRoundRect(x, cy - 1, EYE_W, 3, 1, 1); return; }
    g.fillRoundRect(x, y, EYE_W, h, h < 16 ? h / 2 : 8, 1);
    if (h >= 10) {
        int px = cx + lookX, py = cy + lookY;
        g.fillCircle(px, py, 4, 0);
        g.drawPixel(px + 1, py - 2, 1);                    // highlight
        g.drawPixel(px + 2, py - 2, 1);
    }
    if (shape == EyeShape::Angry) {                        // slanted lid, low toward the nose
        if (isLeft) g.fillTriangle(x, y - 1, x + EYE_W, y - 1, x + EYE_W, y + 8, 0);
        else g.fillTriangle(x, y - 1, x + EYE_W, y - 1, x, y + 8, 0);
    }
}

void drawEyes(Adafruit_GFX& g, const EyePose& p) {
    int off = (EYE_W + EYE_GAP) / 2, cy = CENTER_Y + p.dy;
    drawEye(g, CENTER_X - off + p.dx, cy, p.left, p.openLeft, p.lookX, p.lookY, true);
    drawEye(g, CENTER_X + off + p.dx, cy, p.right, p.openRight, p.lookX, p.lookY, false);
}
