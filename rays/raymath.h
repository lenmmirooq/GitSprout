#ifndef RAYMATH_H
#define RAYMATH_H

#include "raylib.h"
#include <cmath>

#ifndef RMAPI
    #ifdef __cplusplus
        #define RMAPI inline
    #else
        #define RMAPI static inline
    #endif
#endif

RMAPI float Clamp(float value, float min, float max) {
    float result = (value < min) ? min : value;
    if (result > max) result = max;
    return result;
}

RMAPI float Lerp(float start, float end, float amount) {
    return start + amount * (end - start);
}

RMAPI Vector2 Vector2Zero(void) {
    return { 0.0f, 0.0f };
}

RMAPI Vector2 Vector2Add(Vector2 v1, Vector2 v2) {
    return { v1.x + v2.x, v1.y + v2.y };
}

RMAPI Vector2 Vector2Subtract(Vector2 v1, Vector2 v2) {
    return { v1.x - v2.x, v1.y - v2.y };
}

RMAPI Vector2 Vector2Scale(Vector2 v, float scale) {
    return { v.x * scale, v.y * scale };
}

RMAPI float Vector2Length(Vector2 v) {
    return sqrtf((v.x * v.x) + (v.y * v.y));
}

RMAPI float Vector2LengthSqr(Vector2 v) {
    return (v.x * v.x) + (v.y * v.y);
}

RMAPI Vector2 Vector2Normalize(Vector2 v) {
    float length = sqrtf((v.x * v.x) + (v.y * v.y));
    if (length > 0.0f) {
        float ilength = 1.0f / length;
        return { v.x * ilength, v.y * ilength };
    }
    return { 0.0f, 0.0f };
}

RMAPI Vector2 Vector2Lerp(Vector2 v1, Vector2 v2, float amount) {
    return {
        v1.x + amount * (v2.x - v1.x),
        v1.y + amount * (v2.y - v1.y)
    };
}

#endif // RAYMATH_H
