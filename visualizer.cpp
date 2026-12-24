#include "raylib.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <rays>

// --- Data Structures ---

struct CommitEvent {
    long long timestamp;
    std::string author;
    char action; // 'A' (Add), 'M' (Modify), 'D' (Delete)
    std::string filepath;
};

struct Node {
    std::string id;
    std::string name;
    std::string extension;
    std::string parentId;
    bool isDir;
    Vector2 pos;
    Vector2 vel;
    Color color;
    float radius;
    float glowAlpha;
    bool active;
};

struct Contributor {
    std::string name;
    Vector2 pos;
    Vector2 targetPos;
    Color color;
    float activeTimer;
};

// --- Helper Functions ---

std::string GetFileExtension(const std::string& filename) {
    size_t dotPos = filename.find_last_of('.');
    if (dotPos == std::string::npos || dotPos == 0) {
        // Handle special extensionless files like Makefile, Dockerfile, LICENSE
        std::string lower = filename;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        if (lower == "makefile" || lower == "dockerfile" || lower == "license") {
            return filename;
        }
        return "other";
    }
    return filename.substr(dotPos); // Includes the dot, e.g., ".cpp"
}

Color GetColorForExtension(const std::string& ext) {
    static const std::unordered_map<std::string, Color> palette = {
        {".cpp",  {86, 156, 214, 255}},  // Soft Blue
        {".h",    {156, 220, 254, 255}}, // Ice Blue
        {".c",    {100, 149, 237, 255}}, // Cornflower
        {".py",   {255, 212, 59, 255}},  // Python Yellow
        {".js",   {247, 223, 30, 255}},  // JS Gold
        {".ts",   {49, 120, 198, 255}},  // TS Blue
        {".go",   {0, 173, 216, 255}},   // Go Cyan
        {".rs",   {222, 165, 132, 255}}, // Rust Terracotta
        {".html", {227, 79, 38, 255}},   // HTML Orange
        {".css",  {86, 61, 124, 255}},   // CSS Purple
        {".json", {166, 226, 46, 255}},  // Lime Green
        {".md",   {180, 180, 190, 255}}, // Muted Silver
        {"Makefile", {230, 126, 34, 255}}
    };

    auto it = palette.find(ext);
    if (it != palette.end()) return it->second;

    // Deterministic pastel hash for unknown extensions
    unsigned int hash = 2166136261u;
    for (char c : ext) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 16777619u;
    }
    unsigned char r = 100 + (hash & 0x7F);
    unsigned char g = 100 + ((hash >> 8) & 0x7F);
    unsigned char b = 100 + ((hash >> 16) & 0x7F);
    return {r, g, b, 255};
}

// --- Core Visualizer Engine ---

class GitSproutEngine {
public:
    std::vector<CommitEvent> events;
    std::unordered_map<std::string, Node> nodes;
    std::unordered_map<std::string, Contributor> contributors;
    size_t currentEventIdx = 0;
    double simTimer = 0.0;
    float eventsPerSecond = 8.0f;
    bool paused = false;

    GitSproutEngine() {
        // Create root repository node
        nodes["/"] = {"/", "root", "", "", true, {0, 0}, {0, 0}, {240, 240, 245, 255}, 9.0f, 0.0f, true};
    }

    void LoadSampleOrFile(const std::string& logPath) {
        std::ifstream file(logPath);
        if (!file.is_open()) {
            // Fallback demo sequence if no log file is provided
            events = {
                {1700000100, "Alice", 'A', "README.md"},
                {1700000200, "Alice", 'A', "Makefile"},
                {1700000300, "Alice", 'A', "src/main.cpp"},
                {1700000400, "Bob",   'A', "src/engine/physics.cpp"},
                {1700000500, "Bob",   'A', "src/engine/physics.h"},
                {1700000600, "Clara", 'A', "web/index.html"},
                {1700000700, "Clara", 'A', "web/style.css"},
                {1700000800, "Clara", 'A', "web/app.js"},
                {1700000900, "Alice", 'M', "src/main.cpp"},
                {1700001000, "Bob",   'A', "scripts/parse.py"},
                {1700001100, "Alice", 'A', "config/settings.json"}
            };
            return;
        }

        std::string line;
        while (std::getline(file, line)) {
            if (line.empty()) continue;
            std::stringstream ss(line);
            std::string tsStr, author, actionStr, path;
            if (std::getline(ss, tsStr, '|') &&
                std::getline(ss, author, '|') &&
                std::getline(ss, actionStr, '|') &&
                std::getline(ss, path)) {
                events.push_back({std::stoll(tsStr), author, actionStr[0], path});
            }
        }
        std::sort(events.begin(), events.end(), [](const CommitEvent& a, const CommitEvent& b) {
            return a.timestamp < b.timestamp;
        });
    }

    void EnsureDirectoryPath(const std::string& filepath, std::string& outParentId, std::string& outFileName) {
        std::stringstream ss(filepath);
        std::string segment;
        std::vector<std::string> parts;
        while (std::getline(ss, segment, '/')) {
            if (!segment.empty()) parts.push_back(segment);
        }

        if (parts.empty()) return;
        outFileName = parts.back();
        parts.pop_back();

        std::string currentPath = "/";
        for (const auto& dir : parts) {
            std::string nextPath = (currentPath == "/") ? ("/" + dir) : (currentPath + "/" + dir);
            if (nodes.find(nextPath) == nodes.end()) {
                Vector2 parentPos = nodes[currentPath].pos;
                float angle = static_cast<float>(GetRandomValue(0, 360)) * DEG2RAD;
                Vector2 spawnPos = Vector2Add(parentPos, {cosf(angle) * 45.0f, sinf(angle) * 45.0f});
                nodes[nextPath] = {nextPath, dir, "", currentPath, true, spawnPos, {0, 0}, {130, 140, 160, 220}, 6.0f, 0.5f, true};
            }
            nodes[nextPath].active = true;
            currentPath = nextPath;
        }
        outParentId = currentPath;
    }

    void ApplyEvent(const CommitEvent& ev) {
        std::string parentId, fileName;
        EnsureDirectoryPath(ev.filepath, parentId, fileName);
        std::string fullId = (parentId == "/") ? ("/" + fileName) : (parentId + "/" + fileName);

        if (ev.action == 'D') {
            if (nodes.count(fullId)) nodes[fullId].active = false;
            return;
        }

        if (nodes.find(fullId) == nodes.end()) {
            Vector2 parentPos = nodes[parentId].pos;
            float angle = static_cast<float>(GetRandomValue(0, 360)) * DEG2RAD;
            Vector2 spawnPos = Vector2Add(parentPos, {cosf(angle) * 30.0f, sinf(angle) * 30.0f});
            std::string ext = GetFileExtension(fileName);
            nodes[fullId] = {fullId, fileName, ext, parentId, false, spawnPos, {0, 0}, GetColorForExtension(ext), 5.0f, 1.0f, true};
        } else {
            nodes[fullId].active = true;
            nodes[fullId].glowAlpha = 1.0f;
        }

        // Update contributor beam target
        if (contributors.find(ev.author) == contributors.end()) {
            contributors[ev.author] = {ev.author, {0, -250}, nodes[fullId].pos, GetColorForExtension(ev.author), 1.5f};
        } else {
            contributors[ev.author].targetPos = nodes[fullId].pos;
            contributors[ev.author].activeTimer = 1.5f;
        }
    }

    void Update(float dt) {
        if (!paused && currentEventIdx < events.size()) {
            simTimer += dt * eventsPerSecond;
            while (simTimer >= 1.0 && currentEventIdx < events.size()) {
                ApplyEvent(events[currentEventIdx++]);
                simTimer -= 1.0;
            }
        }

        // Spring-force layout physics
        const float repulsion = 1800.0f;
        const float springK = 4.5f;
        const float idealLength = 42.0f;
        const float damping = 0.85f;

        for (auto& [idA, nodeA] : nodes) {
            if (!nodeA.active || idA == "/") continue;
            Vector2 force = {0, 0};

            // Repulsion between nearby active nodes
            for (const auto& [idB, nodeB] : nodes) {
                if (!nodeB.active || idA == idB) continue;
                Vector2 diff = Vector2Subtract(nodeA.pos, nodeB.pos);
                float distSq = Vector2LengthSqr(diff);
                if (distSq > 0.01f && distSq < 14000.0f) {
                    float dist = sqrtf(distSq);
                    Vector2 dir = Vector2Scale(diff, 1.0f / dist);
                    force = Vector2Add(force, Vector2Scale(dir, repulsion / distSq));
                }
            }

            // Spring attraction to parent directory
            if (nodes.count(nodeA.parentId)) {
                Vector2 diff = Vector2Subtract(nodes[nodeA.parentId].pos, nodeA.pos);
                float dist = Vector2Length(diff);
                if (dist > 0.01f) {
                    float displacement = dist - idealLength;
                    Vector2 dir = Vector2Scale(diff, 1.0f / dist);
                    force = Vector2Add(force, Vector2Scale(dir, springK * displacement));
                }
            }

            nodeA.vel = Vector2Scale(Vector2Add(nodeA.vel, Vector2Scale(force, dt)), damping);
            nodeA.pos = Vector2Add(nodeA.pos, Vector2Scale(nodeA.vel, dt));
            nodeA.glowAlpha = std::max(0.0f, nodeA.glowAlpha - dt * 1.4f);
        }

        for (auto& [name, dev] : contributors) {
            dev.pos = Vector2Lerp(dev.pos, dev.targetPos, dt * 5.0f);
            dev.activeTimer = std::max(0.0f, dev.activeTimer - dt);
        }
    }

    void DrawWorld(const std::string& hoveredExt) {
        // 1. Draw branches
        for (const auto& [id, node] : nodes) {
            if (!node.active || node.parentId.empty() || !nodes.count(node.parentId)) continue;
            Vector2 pPos = nodes.at(node.parentId).pos;
            Color lineCol = {90, 100, 120, 110};
            DrawLineEx(pPos, node.pos, 1.5f, lineCol);
        }

// Right-aligned count + percentage
int pct = (totalFiles > 0) ? static_cast(std::round((count * 100.0f) / totalFiles)) : 0;
std::string statText = std::to_string(count) + " (" + std::to_string(pct) + "%)";
int textW = MeasureText(statText.c_str(), 12);
DrawText(statText.c_str(), panelX + panelWidth - padding - textW, rowY + 4, 12, {135, 145, 165, 255});
}
return hoveredExt;
}
};
// --- Main Entry Point ---
int main(int argc, char* argv[]) {
const int screenWidth = 1280;
const int screenHeight = 800;
SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
InitWindow(screenWidth, screenHeight, "GitSprout — Interactive Repository File Map");
SetTargetFPS(60);
GitSproutEngine engine;
std::string logFile = (argc > 1) ? argv[1] : "gource.log";
engine.LoadSampleOrFile(logFile);
Camera2D camera = {0};
camera.target = {0.0f, 0.0f};
camera.offset = {screenWidth / 2.0f, screenHeight / 2.0f};
camera.zoom = 1.0f;
std::string hoveredExtension = "";
while (!WindowShouldClose()) {
float dt = GetFrameTime();
camera.offset = {GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};
// Camera Pan & Zoom
if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && hoveredExtension.empty()) {
Vector2 delta = Vector2Scale(GetMouseDelta(), -1.0f / camera.zoom);
camera.target = Vector2Add(camera.target, delta);
}
float wheel = GetMouseWheelMove();
if (wheel != 0.0f) {
camera.zoom = Clamp(camera.zoom + wheel * 0.12f * camera.zoom, 0.2f, 4.0f);
}
// Playback Controls
if (IsKeyPressed(KEY_SPACE)) engine.paused = !engine.paused;
if (IsKeyPressed(KEY_R)) {
engine = GitSproutEngine();
engine.LoadSampleOrFile(logFile);
}
engine.Update(dt);
BeginDrawing();
ClearBackground({13, 17, 23, 255}); // Deep GitHub-dark canvas
BeginMode2D(camera);
engine.DrawWorld(hoveredExtension);
EndMode2D();
// Draw HUD & Cleaner File Extension Key
hoveredExtension = engine.DrawExtensionKey(GetScreenHeight());
DrawText("Drag: Pan | Scroll: Zoom | Space: Pause | R: Replay | Hover Key: Filter Extension", 18, 16, 13, {120, 130, 150, 255});
EndDrawing();
}
CloseWindow();
return 0;
}
