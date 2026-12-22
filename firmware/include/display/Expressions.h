#pragma once
#include <Adafruit_GFX.h>
#include "core/Types.h"

enum class EyeShape : uint8_t { Round, Happy, Angry, Closed, Hidden };
/** One procedurally drawn eye pose. No bitmaps are stored. */
struct EyePose {
    EyeShape left = EyeShape::Round, right = EyeShape::Round;
    int8_t dx = 0, dy = 0;          // offset of both eyes
    uint8_t openLeft = 24, openRight = 24;   // height in pixels
    int8_t lookX = 0, lookY = 0;    // pupil offset
};
/** `t` is milliseconds since the expression started. */
EyePose poseFor(Expression e, uint32_t t);
void drawEyes(Adafruit_GFX& g, const EyePose& p);
