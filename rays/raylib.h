#ifndef RAYLIB_H
#define RAYLIB_H

#include <cmath>
#include <cstddef>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DEG2RAD
#define DEG2RAD (3.14159265358979323846f / 180.0f)
#endif

// Core Math Types
typedef struct Vector2 {
    float x;
    float y;
} Vector2;

typedef struct Rectangle {
    float x;
    float y;
    float width;
    float height;
} Rectangle;

typedef struct Color {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
} Color;

typedef struct Camera2D {
    Vector2 offset;
    Vector2 target;
    float rotation;
    float zoom;
} Camera2D;

// Common Colors
#define WHITE      (Color){ 255, 255, 255, 255 }
#define BLACK      (Color){ 0, 0, 0, 255 }
#define DARKGRAY   (Color){ 80, 80, 80, 255 }
#define LIGHTGRAY  (Color){ 200, 200, 200, 255 }

// Window & Input Constants
typedef enum {
    FLAG_WINDOW_RESIZABLE = 0x00000004,
    FLAG_MSAA_4X_HINT     = 0x00000020
} ConfigFlags;

typedef enum {
    MOUSE_BUTTON_LEFT   = 0,
    MOUSE_BUTTON_RIGHT  = 1,
    MOUSE_BUTTON_MIDDLE = 2
} MouseButton;

typedef enum {
    KEY_SPACE = 32,
    KEY_R     = 82
} KeyboardKey;

// Window & Timing API
void SetConfigFlags(unsigned int flags);
void InitWindow(int width, int height, const char *title);
bool WindowShouldClose(void);
void CloseWindow(void);
void SetTargetFPS(int fps);
float GetFrameTime(void);
int GetScreenWidth(void);
int GetScreenHeight(void);
int GetRandomValue(int min, int max);

// Drawing API
void BeginDrawing(void);
void EndDrawing(void);
void ClearBackground(Color color);
void BeginMode2D(Camera2D camera);
void EndMode2D(void);

// Shapes & Text API
void DrawLineEx(Vector2 startPos, Vector2 endPos, float thick, Color color);
void DrawCircleV(Vector2 center, float radius, Color color);
void DrawRectangleRounded(Rectangle rec, float roundness, int segments, Color color);
void DrawRectangleRoundedLinesEx(Rectangle rec, float roundness, int segments, float lineThick, Color color);
void DrawText(const char *text, int posX, int posY, int fontSize, Color color);
int MeasureText(const char *text, int fontSize);

// Input & Collision API
bool IsKeyPressed(int key);
bool IsMouseButtonDown(int button);
Vector2 GetMousePosition(void);
Vector2 GetMouseDelta(void);
float GetMouseWheelMove(void);
bool CheckCollisionPointRec(Vector2 point, Rectangle rec);

#ifdef __cplusplus
}
#endif

#endif // RAYLIB_H
