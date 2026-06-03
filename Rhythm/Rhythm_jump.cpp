#include <windows.h>
#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <cmath>
#include <conio.h>
#include <algorithm>
#include <stdexcept>
#include "chapter_2.h"
#include "CommonTypes.h"
#pragma comment(lib, "winmm.lib")

using namespace std;
using Clock = chrono::high_resolution_clock;

namespace JumpStage{

constexpr int SCREEN_W = 120;
constexpr int SCREEN_H = 36;
constexpr int VIRTUAL_W = 120;
constexpr int VIRTUAL_H = 72;

// ============================================================
// 반 셀 렌더링 + 더블 버퍼링
// ============================================================
struct HalfPixel
{
    bool on = false;
    WORD color = 0;
};

class HalfBlockConsoleBuffer
{
public:
    vector<CHAR_INFO> outBuffer;
public:
    HalfBlockConsoleBuffer()
    {
        for (int i = 0; i < 2; ++i)
        {
            buffers[i] = CreateConsoleScreenBuffer(
                GENERIC_READ | GENERIC_WRITE,
                0,
                nullptr,
                CONSOLE_TEXTMODE_BUFFER,
                nullptr
            );

            if (buffers[i] == INVALID_HANDLE_VALUE)
                throw runtime_error("CreateConsoleScreenBuffer failed");

            COORD size = { (SHORT)SCREEN_W, (SHORT)SCREEN_H };
            SMALL_RECT rect = { 0, 0, (SHORT)(SCREEN_W - 1), (SHORT)(SCREEN_H - 1) };

            SetConsoleScreenBufferSize(buffers[i], size);
            SetConsoleWindowInfo(buffers[i], TRUE, &rect);

            CONSOLE_CURSOR_INFO cursorInfo;
            cursorInfo.dwSize = 1;
            cursorInfo.bVisible = FALSE;
            SetConsoleCursorInfo(buffers[i], &cursorInfo);
        }

        frontIndex = 0;
        backIndex = 1;
        pixels.resize(VIRTUAL_W * VIRTUAL_H);

        outBuffer.resize(SCREEN_W * SCREEN_H);   

        Clear();

        SetConsoleActiveScreenBuffer(buffers[frontIndex]);
    }

    ~HalfBlockConsoleBuffer()
    {
        for (int i = 0; i < 2; ++i)
        {
            if (buffers[i] != INVALID_HANDLE_VALUE)
                CloseHandle(buffers[i]);
        }
    }

    void Clear()
    {
        for (auto& p : pixels)
        {
            p.on = false;
            p.color = 0;
        }
        textOverlay.clear();
    }

    void Pixel(int x, int y, WORD color)
    {
        if (x < 0 || x >= VIRTUAL_W || y < 0 || y >= VIRTUAL_H) return;
        pixels[y * VIRTUAL_W + x] = { true, color };
    }

    void Rect(int x, int y, int w, int h, WORD color)
    {
        for (int yy = 0; yy < h; ++yy)
            for (int xx = 0; xx < w; ++xx)
                Pixel(x + xx, y + yy, color);
    }

    void Text(int x, int y, const wstring& s, WORD color)
    {
        int cy = y / 2;
        if (cy < 0 || cy >= SCREEN_H) return;

        for (int i = 0; i < (int)s.size(); ++i)
        {
            int cx = x + i;
            if (cx < 0 || cx >= SCREEN_W) continue;
            textOverlay.push_back({ cx, cy, s[i], color });
        }
    }

    void Line(int x0, int y0, int x1, int y1, WORD color)
    {
        int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
        int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;

        while (true)
        {
            Pixel(x0, y0, color);
            if (x0 == x1 && y0 == y1) break;

            int e2 = err * 2;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    void Present()
    {
        auto& out = outBuffer;

        for (int cy = 0; cy < SCREEN_H; ++cy)
        {
            for (int cx = 0; cx < SCREEN_W; ++cx)
            {
                int topY = cy * 2;
                int botY = cy * 2 + 1;

                const HalfPixel& top = pixels[topY * VIRTUAL_W + cx];
                const HalfPixel& bot = pixels[botY * VIRTUAL_W + cx];

                wchar_t ch = L' ';
                WORD attr = 0;

                if (top.on && bot.on)
                {
                    if (top.color == bot.color)
                    {
                        ch = L'█';
                        attr = top.color;
                    }
                    else
                    {
                        ch = L'▀';
                        attr = top.color | (bot.color << 4);
                    }
                }
                else if (top.on)
                {
                    ch = L'▀';
                    attr = top.color;
                }
                else if (bot.on)
                {
                    ch = L'▄';
                    attr = bot.color;
                }

                out[cy * SCREEN_W + cx].Char.UnicodeChar = ch;
                out[cy * SCREEN_W + cx].Attributes = attr;
            }
        }

        for (const auto& t : textOverlay)
        {
            if (t.x < 0 || t.x >= SCREEN_W || t.y < 0 || t.y >= SCREEN_H) continue;
            out[t.y * SCREEN_W + t.x].Char.UnicodeChar = t.ch;
            out[t.y * SCREEN_W + t.x].Attributes = t.color;
        }

        COORD bufferSize = { (SHORT)SCREEN_W, (SHORT)SCREEN_H };
        COORD bufferCoord = { 0, 0 };
        SMALL_RECT region = { 0, 0, (SHORT)(SCREEN_W - 1), (SHORT)(SCREEN_H - 1) };

        WriteConsoleOutputW(buffers[backIndex], out.data(), bufferSize, bufferCoord, &region);
        SetConsoleActiveScreenBuffer(buffers[backIndex]);
        swap(frontIndex, backIndex);
    }

private:
    struct TextItem
    {
        int x, y;
        wchar_t ch;
        WORD color;
    };

    HANDLE buffers[2] = { INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE };
    int frontIndex = 0;
    int backIndex = 1;
    vector<HalfPixel> pixels;
    vector<TextItem> textOverlay;
};

WORD C(WORD fg, bool intense = false)
{
    WORD c = fg;
    if (intense) c |= FOREGROUND_INTENSITY;
    return c;
}



// ============================================================
// 유틸
// ============================================================
double NowSec(const Clock::time_point& start)
{
    return chrono::duration<double>(Clock::now() - start).count();
}

double Clamp(double v, double lo, double hi)
{
    return max(lo, min(hi, v));
}

double Lerp(double a, double b, double t)
{
    return a + (b - a) * t;
}

double EaseOutExpo(double t)
{
    if (t >= 1.0) return 1.0;
    return 1.0 - pow(2.0, -10.0 * t);
}

double EaseOutBack(double t)
{
    const double c1 = 1.70158;
    const double c3 = c1 + 1.0;
    return 1.0 + c3 * pow(t - 1.0, 3) + c1 * pow(t - 1.0, 2);
}

int ArcY(int startY, int peakY, int endY, double t)
{
    double u = 1.0 - t;
    double y = u * u * startY + 2.0 * u * t * peakY + t * t * endY;
    return (int)round(y);
}

constexpr int BASE_GROUND_Y = 56;

// 캐릭터를 화면 안에서 붙잡아둘 기준 위치
constexpr double CAMERA_ANCHOR_X = 18.0;
constexpr double CAMERA_ANCHOR_Y = 50.0;




void SetupConsole()
{
    SetConsoleOutputCP(CP_UTF8);

    HANDLE hStdOut = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD size = { (SHORT)SCREEN_W, (SHORT)SCREEN_H };
    SMALL_RECT rect = { 0, 0, (SHORT)(SCREEN_W - 1), (SHORT)(SCREEN_H - 1) };

    SetConsoleScreenBufferSize(hStdOut, size);
    SetConsoleWindowInfo(hStdOut, TRUE, &rect);
}

// ============================================================
// 타입
// ============================================================
enum class PlayerState
{
    Idle,
    HitWindup,
    HitStrike,
    AdvanceDash,
    Recover
};

enum class NodeKind
{
    GroundLow,
    GroundHigh,
    AirLow,
    AirHigh
};

struct ObstacleNode
{
    double worldX = 0.0;
    int groundY = 56;
    NodeKind kind = NodeKind::GroundLow;
    bool destroyed = false;

    int hp = 1;
    int maxHp = 1;

    std::vector<double> hitTimes; // 1타 장애물은 1개, 2타 장애물은 2개
    int hitIndex = 0;             // 현재 몇 번째 타를 기다리는지
    double ringLeadTime = 0.85;  // 링이 targetTime 전에 나타나는 시간
    double hitFlashEnd = 0.0;
};

struct Shard
{
    bool active = false;
    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double gravity = 0.0;
    double endTime = 0.0;
    WORD color = 0;
};

struct Dust
{
    bool active = false;
    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double gravity = 0.0;
    double endTime = 0.0;
};

struct AfterImage
{
    bool active = false;
    int x = 0;
    int y = 0;
    int frame = 0;
    WORD tint = 0;
    double endTime = 0.0;
};

struct ImpactFlash
{
    bool active = false;
    int x = 0;
    int y = 0;
    double endTime = 0.0;
};

struct Player
{
    double worldX = 12.0;
    double screenX = 12.0;
    int y = 32;
    int w = 18;
    int h = 24;
    int groundY = 56;

    PlayerState state = PlayerState::Idle;

    double actionStart = 0.0;
    double actionDuration = 0.0;

    double startX = 0.0;
    double targetX = 0.0;
    int startGroundY = 56;
    int targetGroundY = 56;
    int peakGroundY = 56;

    int currentTarget = -1;

    int attackTargetIndex = -1;
    bool strikeApplied = false;
};

struct Banner
{
    wstring text;
    double endTime = 0.0;
};

struct GameState
{
    HalfBlockConsoleBuffer g;

    vector<ObstacleNode> nodes;
    vector<Shard> shards;
    vector<Dust> dusts;
    vector<AfterImage> afters;
    vector<ImpactFlash> flashes;

    Player player;
    Banner banner;

    double cameraX = 0.0;
    double cameraY = 0.0;

    double bgFarX = 0.0;
    double bgMidX = 0.0;
    double bgNearX = 0.0;

    bool prevSpaceDown = false;
    bool finished = false;
    bool prevADown = false;
    bool bufferedAttack = false;
    double bufferedAttackExpire = 0.0;

    int missCount = 0;
    const int maxMiss = 6;
    bool gameOver = false;

    int perfectCount = 0;
    int goodCount = 0;

    int attempt = 1;
    int combo = 0;
    int maxCombo = 0;
    int destroyedCount = 0;
};

int FindNextNode(const GameState& s);
void StartHitAction(GameState& s, int nodeIndex, double now);

void ConsumeBufferedAttack(GameState& s, double now)
{
    if (!s.bufferedAttack) return;

    if (now > s.bufferedAttackExpire)
    {
        s.bufferedAttack = false;
        return;
    }

    if (!(s.player.state == PlayerState::Idle || s.player.state == PlayerState::Recover))
        return;

    int idx = FindNextNode(s);
    if (idx < 0) return;
    if (s.nodes[idx].destroyed) return;

    StartHitAction(s, idx, now);
    s.bufferedAttack = false;
}

int ToScreenY(const GameState& s, int worldY)
{
    return worldY - (int)round(s.cameraY);
}

// ============================================================
// 배경
// ============================================================
void DrawSkyGradient(HalfBlockConsoleBuffer& g)
{
    for (int y = 0; y < 58; ++y)
    {
        float t = (float)y / 57.0f;
        WORD color = 0;

        if (t < 0.20f) color = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
        else if (t < 0.45f) color = C(FOREGROUND_RED | FOREGROUND_GREEN);
        else if (t < 0.75f) color = C(FOREGROUND_RED);
        else color = C(FOREGROUND_RED | FOREGROUND_BLUE);

        for (int x = 0; x < VIRTUAL_W; ++x)
            g.Pixel(x, y, color);
    }
}

void DrawAngularBands(HalfBlockConsoleBuffer& g, double offset)
{
    WORD a = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD b = C(FOREGROUND_RED | FOREGROUND_BLUE);
    WORD c = C(FOREGROUND_RED);

    for (int i = -3; i < 12; ++i)
    {
        int base = (int)(i * 18 - fmod(offset, 18.0));
        g.Line(base + 0, 0, base + 22, 20, a);
        g.Line(base + 6, 0, base + 28, 24, b);
        g.Line(base + 12, 0, base + 34, 28, c);
    }
}

void DrawBlueColumn(HalfBlockConsoleBuffer& g, int x)
{
    WORD c1 = C(FOREGROUND_BLUE, true);
    WORD c2 = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    for (int y = 8; y < 58; ++y)
    {
        int w = 8 + (int)(sin(y * 0.18) * 1.5);
        g.Rect(x, y, w, 1, (y % 3 == 0) ? c2 : c1);
    }
}

void DrawDiamond(HalfBlockConsoleBuffer& g, int x, int y, WORD c)
{
    g.Pixel(x, y - 1, c);
    g.Pixel(x - 1, y, c);
    g.Pixel(x, y, c);
    g.Pixel(x + 1, y, c);
    g.Pixel(x, y + 1, c);
}

void DrawRepeatingBlueColumns(HalfBlockConsoleBuffer& g, double bgMidX)
{
    const int spacing = 42;
    const int start = -spacing * 2;
    const int end = VIRTUAL_W + spacing * 2;

    int offset = (int)fmod(bgMidX, (double)spacing);
    if (offset < 0) offset += spacing;

    for (int x = start - offset; x <= end; x += spacing)
    {
        DrawBlueColumn(g, x);
    }
}

void DrawBackground(HalfBlockConsoleBuffer& g, const GameState& s)
{
    DrawSkyGradient(g);
    DrawAngularBands(g, s.bgFarX);

    DrawRepeatingBlueColumns(g, s.bgMidX);

    for (int i = 0; i < 8; ++i)
    {
        int x = ((i * 19 + 11) - (int)s.bgNearX) % 132;
        if (x < 0) x += 132;
        int y = 10 + (i * 7) % 36;
        DrawDiamond(g, x, y, C(FOREGROUND_RED | FOREGROUND_GREEN, true));
    }
}


// ============================================================
// 지형 / 바닥
// ============================================================
void DrawGroundBand(HalfBlockConsoleBuffer& g, int y)
{
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD blue = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD black = 0;

    g.Rect(0, y, VIRTUAL_W, 2, white);
    g.Rect(0, y + 2, VIRTUAL_W, 1, blue);
    g.Rect(0, y + 3, VIRTUAL_W, 1, mag);
    g.Rect(0, y + 4, VIRTUAL_W, 14, black);
}

void DrawGroundSegment(HalfBlockConsoleBuffer& g, int x0, int x1, int y)
{
    if (x1 < x0) return;

    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD blue = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD black = 0;

    int sx0 = max(0, x0);
    int sx1 = min(VIRTUAL_W - 1, x1);
    if (sx1 < sx0) return;

    int w = sx1 - sx0 + 1;

    g.Rect(sx0, y, w, 2, white);
    g.Rect(sx0, y + 2, w, 1, blue);
    g.Rect(sx0, y + 3, w, 1, mag);
    g.Rect(sx0, y + 4, w, 14, black);
}

bool IsGroundNode(const ObstacleNode& n)
{
    return (n.kind == NodeKind::GroundLow || n.kind == NodeKind::GroundHigh);
}

void DrawSlopeSegment(HalfBlockConsoleBuffer& g, int x0, int gy0, int x1, int gy1)
{
    WORD rail = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD under = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);

    for (int x = x0; x <= x1; ++x)
    {
        double t = (x1 == x0) ? 0.0 : (double)(x - x0) / (double)(x1 - x0);
        int gy = (int)round(Lerp((double)gy0, (double)gy1, t));

        g.Rect(x, gy, 1, 2, rail);
        g.Rect(x, gy + 2, 1, 1, under);
        g.Rect(x, gy + 3, 1, 1, mag);
    }
}

void DrawAirPlatform(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD blue = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);

    g.Rect(x - 10, y, 28, 2, white);
    g.Rect(x - 10, y + 2, 28, 1, blue);
    g.Rect(x - 10, y + 3, 28, 1, mag);
}

// ============================================================
// SD 캐릭터
// ============================================================
void DrawBirdCompanion(HalfBlockConsoleBuffer& g, int x, int y, bool flapUp)
{
    WORD yellow = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD orange = C(FOREGROUND_RED | FOREGROUND_GREEN);
    WORD black = 0;

    g.Rect(x + 1, y + 2, 4, 3, yellow);
    g.Rect(x + 2, y + 1, 2, 1, yellow);
    g.Rect(x + 4, y + 1, 2, 2, yellow);
    g.Pixel(x + 6, y + 2, orange);
    g.Pixel(x + 5, y + 2, black);

    if (flapUp) g.Rect(x + 1, y + 0, 2, 2, yellow);
    else g.Rect(x + 0, y + 3, 2, 2, yellow);

    g.Pixel(x + 2, y + 5, orange);
    g.Pixel(x + 4, y + 5, orange);
}

void DrawCuteRunnerIdle(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD pink = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD pinkD = C(FOREGROUND_RED | FOREGROUND_BLUE);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD cyanD = C(FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD black = 0;
    WORD red = C(FOREGROUND_RED, true);

    DrawBirdCompanion(g, x - 7, y + 8, false);

    g.Rect(x + 4, y + 0, 10, 2, pink);
    g.Rect(x + 3, y + 2, 12, 5, pink);
    g.Rect(x + 4, y + 7, 10, 2, pink);
    g.Rect(x + 2, y + 3, 2, 4, pink);
    g.Rect(x + 13, y + 3, 2, 4, pink);
    g.Rect(x + 5, y + 2, 7, 2, pinkD);

    g.Rect(x + 6, y + 4, 5, 4, skin);
    g.Pixel(x + 7, y + 5, black);
    g.Pixel(x + 10, y + 5, black);
    g.Pixel(x + 8, y + 7, red);

    g.Rect(x + 5, y + 9, 8, 5, cyan);
    g.Rect(x + 4, y + 11, 10, 3, cyan);
    g.Rect(x + 4, y + 14, 10, 3, cyan);
    g.Line(x + 4, y + 16, x + 1, y + 20, cyan);
    g.Line(x + 13, y + 16, x + 16, y + 20, cyan);
    g.Rect(x + 5, y + 17, 8, 2, cyanD);

    g.Rect(x + 3, y + 10, 2, 3, skin);
    g.Rect(x + 13, y + 10, 2, 3, skin);

    g.Rect(x + 7, y + 19, 2, 4, white);
    g.Rect(x + 10, y + 19, 2, 4, white);
}

void DrawCuteRunnerDash(HalfBlockConsoleBuffer& g, int x, int y, bool frameA)
{
    WORD pink = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD pinkD = C(FOREGROUND_RED | FOREGROUND_BLUE);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD cyanD = C(FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD black = 0;
    WORD red = C(FOREGROUND_RED, true);

    DrawBirdCompanion(g, x - 8, y + 8, frameA);

    g.Rect(x + 4, y + 0, 10, 2, pink);
    g.Rect(x + 3, y + 2, 12, 5, pink);
    g.Rect(x + 4, y + 7, 10, 2, pink);
    g.Rect(x + 12, y + 8, 3, 2, pinkD);

    g.Rect(x + 6, y + 4, 5, 4, skin);
    g.Pixel(x + 7, y + 5, black);
    g.Pixel(x + 10, y + 5, black);
    g.Pixel(x + 8, y + 7, red);

    g.Rect(x + 5, y + 9, 8, 5, cyan);
    g.Rect(x + 4, y + 11, 10, 3, cyan);
    g.Rect(x + 4, y + 14, 10, 3, cyan);
    g.Line(x + 4, y + 16, x + 1, y + 19, cyan);
    g.Line(x + 13, y + 16, x + 16, y + 20, cyan);
    g.Rect(x + 5, y + 17, 8, 2, cyanD);

    g.Rect(x + 2, y + 10, 2, 3, skin);
    g.Rect(x + 13, y + 9, 2, 3, skin);

    if (frameA)
    {
        g.Rect(x + 6, y + 19, 2, 5, white);
        g.Rect(x + 11, y + 18, 2, 4, white);
    }
    else
    {
        g.Rect(x + 7, y + 18, 2, 4, white);
        g.Rect(x + 10, y + 19, 2, 5, white);
    }
}

void DrawCuteRunnerImpact(HalfBlockConsoleBuffer& g, int x, int y)
{
    DrawCuteRunnerDash(g, x + 1, y, true);
}

void DrawCuteRunnerShadow(HalfBlockConsoleBuffer& g, int x, int groundY, bool moving)
{
    WORD shadow = C(FOREGROUND_RED | FOREGROUND_GREEN);
    int w = moving ? 5 : 7;
    int sx = x + 5;
    for (int i = 0; i < w; ++i)
        g.Pixel(sx + i, groundY + 1, shadow);
}

void DrawImpactBurst(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD c1 = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD c2 = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD c3 = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

    // 중심 충격점
    g.Rect(x - 1, y - 1, 3, 3, c1);

    // 앞으로 퍼지는 충격파
    g.Line(x + 2, y, x + 9, y, c1);
    g.Line(x + 2, y - 1, x + 6, y - 4, c2);
    g.Line(x + 2, y + 1, x + 6, y + 4, c2);

    // 짧은 파편 느낌
    g.Line(x - 2, y - 2, x - 5, y - 4, c3);
    g.Line(x - 2, y + 2, x - 5, y + 4, c3);
}

bool CurrentAttackIsHigh(const GameState& s)
{ //현재 공격 자세가 high인가를 판단
    int idx = s.player.attackTargetIndex;
    if (idx < 0 || idx >= (int)s.nodes.size()) return false;

    const auto& n = s.nodes[idx];
    return (n.kind == NodeKind::GroundHigh || n.kind == NodeKind::AirHigh);
}

void DrawCuteRunnerHitHigh(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD pink = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD pinkD = C(FOREGROUND_RED | FOREGROUND_BLUE);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD black = 0;
    WORD red = C(FOREGROUND_RED, true);

    DrawBirdCompanion(g, x - 10, y + 7, true);

    // 회전 때문에 머리와 상체가 살짝 뒤로 빠졌다가 돌아오는 느낌
    g.Rect(x + 5, y + 1, 10, 2, pink);
    g.Rect(x + 4, y + 3, 12, 5, pink);
    g.Rect(x + 5, y + 8, 10, 2, pink);
    g.Rect(x + 3, y + 4, 2, 4, pink);
    g.Rect(x + 14, y + 4, 2, 4, pink);
    g.Rect(x + 6, y + 3, 7, 2, pinkD);

    g.Rect(x + 7, y + 5, 5, 4, skin);
    g.Pixel(x + 8, y + 6, black);
    g.Pixel(x + 11, y + 6, black);
    g.Pixel(x + 9, y + 8, red);

    // 몸통을 틀어 회전하는 느낌
    g.Rect(x + 8, y + 11, 7, 4, cyan);
    g.Rect(x + 9, y + 15, 6, 3, cyan);
    g.Rect(x + 10, y + 18, 5, 2, pinkD);

    // 보조 팔
    g.Rect(x + 6, y + 11, 2, 3, skin);

    // 회전축이 되는 다리
    g.Rect(x + 9, y + 20, 2, 4, white);

    // 크게 휘두르는 돌려차기 다리
    g.Line(x + 12, y + 18, x + 17, y + 12, skin);
    g.Line(x + 17, y + 12, x + 23, y + 5, skin);
    g.Rect(x + 23, y + 4, 3, 2, white);

    // 회전 궤적
    g.Line(x + 16, y + 13, x + 24, y + 4, cyan);
    g.Line(x + 15, y + 14, x + 22, y + 8, white);
    g.Line(x + 17, y + 11, x + 25, y + 2, white);
}

void DrawCuteRunnerHitLow(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD pink = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD pinkD = C(FOREGROUND_RED | FOREGROUND_BLUE);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD black = 0;
    WORD red = C(FOREGROUND_RED, true);

    // 새 동작에서는 몸 전체가 앞으로 기울어짐
    DrawBirdCompanion(g, x - 9, y + 9, true);

    // 머리카락/머리 약간 앞으로
    g.Rect(x + 6, y + 1, 10, 2, pink);
    g.Rect(x + 5, y + 3, 12, 5, pink);
    g.Rect(x + 6, y + 8, 10, 2, pink);
    g.Rect(x + 4, y + 4, 2, 4, pink);
    g.Rect(x + 15, y + 4, 2, 4, pink);
    g.Rect(x + 7, y + 3, 7, 2, pinkD);

    // 얼굴도 전진
    g.Rect(x + 8, y + 5, 5, 4, skin);
    g.Pixel(x + 9, y + 6, black);
    g.Pixel(x + 12, y + 6, black);
    g.Pixel(x + 10, y + 8, red);

    // 상체를 앞으로 숙임
    g.Rect(x + 8, y + 10, 8, 4, cyan);
    g.Rect(x + 10, y + 14, 7, 3, cyan);
    g.Rect(x + 11, y + 17, 6, 2, pinkD);

    // 뒤쪽 팔(접힘)
    g.Rect(x + 7, y + 11, 2, 3, skin);

    // 주먹 내지르는 주 팔
    g.Rect(x + 16, y + 11, 6, 2, skin);
    g.Rect(x + 22, y + 10, 3, 3, white);

    // 하체는 뒤에서 밀어주는 자세
    g.Line(x + 11, y + 18, x + 8, y + 23, white);
    g.Line(x + 15, y + 18, x + 14, y + 23, white);

    // 펀치 충격선
    g.Line(x + 25, y + 11, x + 30, y + 11, cyan);
    g.Line(x + 25, y + 10, x + 29, y + 7, white);
    g.Line(x + 25, y + 12, x + 29, y + 15, white);
}

void DrawCuteRunner(HalfBlockConsoleBuffer& g, const GameState& s, double now, int px)
{
    const Player& p = s.player;
    bool moving = (p.state == PlayerState::AdvanceDash);

    int screenGroundY = ToScreenY(s, p.groundY);
    int screenY = ToScreenY(s, p.y);

    DrawCuteRunnerShadow(g, px, screenGroundY, moving);

    if (p.state == PlayerState::AdvanceDash)
    {
        bool frameA = ((int)(now * 18.0) % 2) == 0;
        DrawCuteRunnerDash(g, px, screenY - 3, frameA);
        return;
    }

    if (p.state == PlayerState::HitWindup)
    {
        DrawCuteRunnerIdle(g, px - 3, screenY - 3);
        return;
    }

    if (p.state == PlayerState::HitStrike)
    {
        if (CurrentAttackIsHigh(s))
        {
            DrawCuteRunnerHitHigh(g, px, screenY);
            DrawImpactBurst(g, px + 24, screenY + 7);
        }
        else
        {
            DrawCuteRunnerHitLow(g, px, screenY);
            DrawImpactBurst(g, px + 26, screenY + 11);
        }
        return;
    }

    DrawCuteRunnerIdle(g, px - 1, screenY - 3);
}



// ============================================================
// 장애물
// ============================================================

void DrawTimingRing(HalfBlockConsoleBuffer& g, int cx, int cy, double progress, WORD color)
{
    double r = Lerp(10.0, 1.0, Clamp(progress, 0.0, 1.0));

    for (int i = 0; i < 24; ++i)
    {
        double ang = (6.28318530718 * i) / 24.0;
        int x = (int)round(cx + cos(ang) * r);
        int y = (int)round(cy + sin(ang) * r);
        g.Pixel(x, y, color);
    }
}

void DrawNodeLow(HalfBlockConsoleBuffer& g, int x, int groundY)
{
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD blue = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);

    g.Rect(x - 1, groundY - 7, 12, 1, blue);
    g.Rect(x - 1, groundY - 6, 12, 6, white);
    g.Rect(x - 1, groundY - 1, 12, 1, mag);

    g.Rect(x + 3, groundY - 5, 4, 3, cyan); // 중앙 코어
}

void DrawNodeHigh(HalfBlockConsoleBuffer& g, int x, int groundY)
{
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD blue = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);

    g.Rect(x - 1, groundY - 13, 12, 1, blue);
    g.Rect(x - 1, groundY - 12, 12, 12, white);
    g.Rect(x - 1, groundY - 1, 12, 1, mag);

    g.Rect(x + 3, groundY - 9, 4, 5, cyan); // 중앙 코어
}

void DrawNodeLockMarker(HalfBlockConsoleBuffer& g, int x, int groundY)
{
    WORD c = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    g.Line(x + 4, groundY - 18, x + 4, groundY - 2, c);
    g.Text(x + 1, groundY - 22, L"NEXT", c);
}

// ============================================================
// 이펙트
// ============================================================
void SpawnBreakShards(GameState& s, double x, double y, bool strong, double now)
{
    WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD blue = C(FOREGROUND_BLUE, true);
    WORD mag = C(FOREGROUND_RED | FOREGROUND_BLUE, true);

    for (int i = 0; i < 8; ++i)
    {
        Shard sh;
        sh.active = true;
        sh.x = x;
        sh.y = y;
        sh.vx = -2.7 + 0.36 * i;
        sh.vy = strong ? (-3.0 - (i % 4) * 0.32) : (-2.0 - (i % 3) * 0.22);
        sh.gravity = 0.11;
        sh.endTime = now + (strong ? 0.62 : 0.46);
        sh.color = (i % 3 == 0) ? white : (i % 3 == 1 ? blue : mag);
        s.shards.push_back(sh);
    }
}

void SpawnDust(GameState& s, double x, double y, double now)
{
    for (int i = 0; i < 5; ++i)
    {
        Dust d;
        d.active = true;
        d.x = x;
        d.y = y;
        d.vx = -0.9 + 0.20 * i;
        d.vy = -0.18 - 0.04 * (i % 3);
        d.gravity = 0.03;
        d.endTime = now + 0.30 + i * 0.015;
        s.dusts.push_back(d);
    }
}

void SpawnAfterImages(GameState& s, int x, int y, double now)
{
    WORD t1 = C(FOREGROUND_BLUE, true);
    WORD t2 = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);

    for (int i = 0; i < 2; ++i)
    {
        AfterImage a;
        a.active = true;
        a.x = x - i * 4;
        a.y = y + (i % 2);
        a.frame = i % 2;
        a.tint = (i % 2 == 0) ? t1 : t2;
        a.endTime = now + 0.10 + i * 0.02;
        s.afters.push_back(a);
    }
}

void SpawnFlash(GameState& s, int x, int y, double now)
{
    ImpactFlash f;
    f.active = true;
    f.x = x;
    f.y = y;
    f.endTime = now + 0.10;
    s.flashes.push_back(f);
}

void DrawShard(HalfBlockConsoleBuffer& g, const Shard& s)
{
    g.Pixel((int)round(s.x), (int)round(s.y), s.color);
}

void DrawDust(HalfBlockConsoleBuffer& g, const Dust& d)
{
    g.Pixel((int)round(d.x), (int)round(d.y), C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE));
}

// ============================================================
// 레벨
// ============================================================
void AddNode(vector<ObstacleNode>& nodes, double x, int groundY, NodeKind kind)
{
    ObstacleNode n;
    n.worldX = x;
    n.groundY = groundY;
    n.kind = kind;
    nodes.push_back(n);
}


bool IsStrongNode(const ObstacleNode& n)
{
    return (n.kind == NodeKind::GroundHigh || n.kind == NodeKind::AirHigh);
}


void BuildLevel(GameState& s)
{
    s.nodes.clear();

    // 0~5초 : 지상 도입
    AddNode(s.nodes, 44, BASE_GROUND_Y, NodeKind::GroundLow);   // 1
    AddNode(s.nodes, 78, BASE_GROUND_Y, NodeKind::GroundLow);   // 2
    AddNode(s.nodes, 112, BASE_GROUND_Y, NodeKind::GroundHigh);  // 3
    AddNode(s.nodes, 148, BASE_GROUND_Y, NodeKind::GroundLow);   // 4
    AddNode(s.nodes, 184, BASE_GROUND_Y, NodeKind::GroundHigh);  // 5

    // 5~10초 : 첫 공중 구간
    AddNode(s.nodes, 228, 40, NodeKind::AirLow);                 // 6
    AddNode(s.nodes, 270, 30, NodeKind::AirHigh);                // 7
    AddNode(s.nodes, 314, 40, NodeKind::AirLow);                 // 8
    AddNode(s.nodes, 356, BASE_GROUND_Y, NodeKind::GroundLow);   // 9
    AddNode(s.nodes, 396, BASE_GROUND_Y, NodeKind::GroundHigh);  // 10

    // 10~15초 : 다시 지상, 약간 느려짐
    AddNode(s.nodes, 440, BASE_GROUND_Y, NodeKind::GroundLow);   // 11
    AddNode(s.nodes, 484, BASE_GROUND_Y, NodeKind::GroundHigh);  // 12
    AddNode(s.nodes, 530, 38, NodeKind::AirLow);                 // 13
    AddNode(s.nodes, 574, 28, NodeKind::AirHigh);                // 14
    AddNode(s.nodes, 620, 38, NodeKind::AirLow);                 // 15

    // 15~20초 : 빠른 몰아침
    AddNode(s.nodes, 666, BASE_GROUND_Y, NodeKind::GroundLow);   // 16
    AddNode(s.nodes, 700, BASE_GROUND_Y, NodeKind::GroundLow);   // 17
    AddNode(s.nodes, 734, 40, NodeKind::AirLow);                 // 18
    AddNode(s.nodes, 768, 30, NodeKind::AirHigh);                // 19
    AddNode(s.nodes, 804, BASE_GROUND_Y, NodeKind::GroundHigh);  // 20
    AddNode(s.nodes, 840, BASE_GROUND_Y, NodeKind::GroundLow);   // 21

    // 20~25초 : 마무리, 다시 여유 + 끝은 지상
    AddNode(s.nodes, 888, BASE_GROUND_Y, NodeKind::GroundHigh);  // 22
    AddNode(s.nodes, 938, 38, NodeKind::AirLow);                 // 23
    AddNode(s.nodes, 990, BASE_GROUND_Y, NodeKind::GroundLow);   // 24
    AddNode(s.nodes, 1046, BASE_GROUND_Y, NodeKind::GroundHigh); // 25
    AddNode(s.nodes, 1106, BASE_GROUND_Y, NodeKind::GroundLow);  // 26 마지막

    vector<vector<double>> chart =
    {
        // 0~5초 : 도입, 중간 템포
        { 1.20 },            // 1  1타
        { 1.95 },            // 2  1타
        { 2.75, 3.15 },      // 3  2타
        { 3.95 },            // 4  1타
        { 4.85, 5.25 },      // 5  2타

        // 5~10초 : 첫 공중 구간, 약간 빨라짐
        { 6.00 },            // 6  1타
        { 6.55 },            // 7  1타
        { 7.10 },            // 8  1타
        { 7.85, 8.20 },      // 9  2타
        { 9.05, 9.45 },      // 10 2타

        // 10~15초 : 다시 여유, 2타 비중 증가
        { 10.45, 10.82 },    // 11 2타
        { 11.80 },           // 12 1타
        { 12.75, 13.10 },    // 13 2타
        { 14.00 },           // 14 1타
        { 14.95, 15.35 },    // 15 2타

        // 15~20초 : 수정본, 너무 빠르지 않게 완화
        { 16.20 },           // 16 1타
        { 16.85 },           // 17 1타
        { 17.60, 17.98 },    // 18 2타
        { 18.85 },           // 19 1타
        { 19.65, 20.05 },    // 20 2타
        { 20.95 },           // 21 1타

        // 20~25초 : 마무리, 여유 있게
        { 21.95, 22.35 },    // 22 2타
        { 23.20 },           // 23 1타
        { 24.10, 24.50 },    // 24 2타
        { 25.35 },           // 25 1타
        { 26.30, 26.72 }     // 26 마지막 2타
    };

    for (int i = 0; i < (int)s.nodes.size() && i < (int)chart.size(); ++i)
    {
        s.nodes[i].hitTimes = chart[i];
        s.nodes[i].ringLeadTime = IsStrongNode(s.nodes[i]) ? 0.95 : 0.80;
        s.nodes[i].maxHp = (int)chart[i].size();
        s.nodes[i].hp = s.nodes[i].maxHp;
        s.nodes[i].hitIndex = 0;
    }
}

// ============================================================
// 상태 / 찾기
// ============================================================

bool IsAirNode(const ObstacleNode& n)
{
    return (n.kind == NodeKind::AirLow || n.kind == NodeKind::AirHigh);
}

double GetCurrentHitTime(const ObstacleNode& n)
{
    if (n.hitTimes.empty()) return 0.0;

    int idx = n.hitIndex;
    if (idx < 0) idx = 0;
    if (idx >= (int)n.hitTimes.size()) idx = (int)n.hitTimes.size() - 1;

    return n.hitTimes[idx];
}

double GetRingProgress(const ObstacleNode& n, double now)
{
    double target = GetCurrentHitTime(n);
    double start = target - n.ringLeadTime;
    double t = (now - start) / n.ringLeadTime;
    return Clamp(t, 0.0, 1.0);
}

wstring JudgeTiming(const ObstacleNode& n, double now)
{
    double target = GetCurrentHitTime(n);
    double diff = fabs(now - target);

    if (diff <= 0.12) return L"PERFECT";
    if (diff <= 0.23) return L"GOOD";
    return L"MISS";
}

int FindNextNode(const GameState& s)
{
    int best = -1;
    double bestDist = 1e18;

    for (int i = 0; i < (int)s.nodes.size(); ++i)
    {
        const auto& n = s.nodes[i];

        // 아직 플레이어가 지나가지 않은 가장 가까운 노드
        if (n.worldX + 10.0 <= s.player.worldX) continue;

        double d = n.worldX - s.player.worldX;
        if (d < bestDist)
        {
            bestDist = d;
            best = i;
        }
    }

    return best;
}

vector<int> FindPreviewNodes(const GameState& s, int count)
{
    vector<pair<double, int>> cand;

    for (int i = 0; i < (int)s.nodes.size(); ++i)
    {
        const auto& n = s.nodes[i];
        if (n.worldX + 10.0 <= s.player.worldX) continue;

        cand.push_back({ n.worldX - s.player.worldX, i });
    }

    sort(cand.begin(), cand.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });

    vector<int> result;
    for (int i = 0; i < (int)cand.size() && i < count; ++i)
        result.push_back(cand[i].second);

    return result;
}

void ResetRun(GameState& s)
{
    s.missCount = 0;
    s.gameOver = false;
    s.cameraX = 0.0;
    s.cameraY = 0.0;
    s.bgFarX = 0.0;
    s.bgMidX = 0.0;
    s.bgNearX = 0.0;
    s.finished = false;
    s.prevSpaceDown = false;
    s.prevADown = false;

    s.perfectCount = 0;
    s.goodCount = 0;

    s.player.worldX = 12.0;
    s.player.screenX = 12.0;
    s.player.groundY = 56;
    s.player.y = 56 - 24;
    s.player.w = 18;
    s.player.h = 24;
    s.player.state = PlayerState::Idle;
    s.player.currentTarget = -1;
    s.player.attackTargetIndex = -1;
    s.player.strikeApplied = false;

    s.combo = 0;
    s.maxCombo = 0;
    s.destroyedCount = 0;

    s.banner.text.clear();
    s.banner.endTime = 0.0;

    s.shards.clear();
    s.dusts.clear();
    s.afters.clear();
    s.flashes.clear();

    for (auto& n : s.nodes)
    {
        n.destroyed = false;
        n.hp = n.maxHp;
        n.hitIndex = 0;
        n.hitFlashEnd = 0.0;
    }
}

bool AllDestroyed(const GameState& s)
{
    for (const auto& n : s.nodes)
        if (!n.destroyed) return false;
    return true;
}




// ============================================================
// 액션
// ============================================================



void StartAdvanceDash(GameState& s, int nodeIndex, double now)
{
    auto& p = s.player;
    const auto& n = s.nodes[nodeIndex];

    p.currentTarget = nodeIndex;
    p.actionStart = now;

    p.startX = p.worldX;
    p.startGroundY = p.groundY;

    p.targetX = n.worldX + 16.0;
    p.targetGroundY = n.groundY;

    double dist = p.targetX - p.startX;
    p.actionDuration = Clamp(0.10 + dist / 220.0, 0.10, 0.22);

    int peakLift = 0;
    if (IsAirNode(n))
        peakLift = 16 + abs(p.targetGroundY - p.startGroundY) / 2;
    else
        peakLift = 6 + abs(p.targetGroundY - p.startGroundY) / 3;

    p.peakGroundY = min(p.startGroundY, p.targetGroundY) - peakLift;
    p.state = PlayerState::AdvanceDash;

    SpawnAfterImages(s, (int)round(p.screenX), p.y, now);
}

void StartHitAction(GameState& s, int nodeIndex, double now)
{
    auto& p = s.player;

    if (!(p.state == PlayerState::Idle || p.state == PlayerState::Recover))
        return;

    p.attackTargetIndex = nodeIndex;
    p.state = PlayerState::HitWindup;
    p.actionStart = now;
    p.actionDuration = 0.03;
    p.strikeApplied = false;

    SpawnAfterImages(s, (int)round(p.screenX), p.y, now);
}

void ApplyStrikeToNode(GameState& s, int idx, double now)
{
    if (idx < 0 || idx >= (int)s.nodes.size()) return;

    auto& n = s.nodes[idx];
    if (n.destroyed) return;

    wstring judge = JudgeTiming(n, now);
    bool isMiss = (judge == L"MISS");

    if (isMiss)
    {
        s.combo = 0;
        s.banner.text = L"MISS";
        s.banner.endTime = now + 0.25;

        s.missCount++;
        if (s.missCount >= s.maxMiss)
            s.gameOver = true;

    }
    else {
        if (judge == L"PERFECT")
            s.perfectCount++;
        else if (judge == L"GOOD")
            s.goodCount++;

    }

    // MISS여도 타격은 들어감
    n.hp--;
    n.hitFlashEnd = now + 0.10;

    SpawnDust(s, n.worldX + 4.0, n.groundY - 2.0, now);
    SpawnFlash(s, (int)round(n.worldX - s.cameraX + 4), n.groundY - 8, now);

    // 아직 안 부서졌으면 다음 타이밍으로 넘김
    if (n.hp > 0)
    {
        n.hitIndex++;
        if (n.hitIndex >= (int)n.hitTimes.size())
            n.hitIndex = (int)n.hitTimes.size() - 1;

        if (!isMiss)
        {
            s.combo++;
            s.maxCombo = max(s.maxCombo, s.combo);

            s.banner.text = (judge == L"PERFECT") ? L"PERFECT HIT" : L"GOOD HIT";
            s.banner.endTime = now + 0.24;
        }
        else
        {
            s.banner.text = L"MISS HIT";
            s.banner.endTime = now + 0.22;
        }

        return;
    }

    // 여기부터는 최종 파괴
    n.destroyed = true;
    s.destroyedCount++;

    bool strong = IsStrongNode(n);
    SpawnBreakShards(s, n.worldX + 4.0, n.groundY - 6.0, strong, now);

    if (isMiss)
    {
        s.banner.text = L"BREAK (MISS)";
        s.banner.endTime = now + 0.30;
    }
    else
    {
        s.combo++;
        s.maxCombo = max(s.maxCombo, s.combo);

        s.banner.text = (judge == L"PERFECT") ? L"BREAK! PERFECT" : L"BREAK! GOOD";
        s.banner.endTime = now + 0.32;
    }
}

void UpdateHitAction(GameState& s, double now)
{
    auto& p = s.player;

    if (p.state == PlayerState::HitWindup)
    {
        double t = (now - p.actionStart) / p.actionDuration;
        if (t >= 1.0)
        {
            p.state = PlayerState::HitStrike;
            p.actionStart = now;
            p.actionDuration = 0.05;
            p.strikeApplied = false;

            SpawnAfterImages(s, (int)round(p.screenX + 2), p.y - 1, now);
        }
        return;
    }

    if (p.state == PlayerState::HitStrike)
    {
        double t = (now - p.actionStart) / p.actionDuration;

        // 공격 중간 프레임에서 실제 판정
        if (!p.strikeApplied && t >= 0.25)
        {
            ApplyStrikeToNode(s, p.attackTargetIndex, now);
            p.strikeApplied = true;
        }

        if (t >= 1.0)
        {
            p.state = PlayerState::Recover;
            p.actionStart = now;
            p.actionDuration = 0.06;
            p.attackTargetIndex = -1;
        }
    }
}



void UpdateAdvanceDash(GameState& s, double now)
{
    auto& p = s.player;
    if (p.state != PlayerState::AdvanceDash) return;

    double t = (now - p.actionStart) / p.actionDuration;
    t = Clamp(t, 0.0, 1.0);

    double k = EaseOutExpo(t);
    p.worldX = Lerp(p.startX, p.targetX, k);

    // 이동 중에는 포물선
    int footY = ArcY(p.startGroundY, p.peakGroundY, p.targetGroundY, k);

    // 도착 직전에는 목표 높이에 확실히 붙여서 어긋남 제거
    if (t >= 0.88)
        footY = p.targetGroundY;

    p.groundY = footY;
    p.y = p.groundY - p.h;

    if (((int)(now * 30.0) % 2) == 0)
        SpawnAfterImages(s, (int)round(p.screenX), p.y, now);

    if (t >= 1.0)
    {
        p.worldX = p.targetX;
        p.groundY = p.targetGroundY;
        p.y = p.groundY - p.h;

        p.state = PlayerState::Recover;
        p.actionStart = now;
        p.actionDuration = 0.06;
        p.currentTarget = -1;
        return;
    }
}

void UpdateRecover(GameState& s, double now)
{
    auto& p = s.player;
    if (p.state != PlayerState::Recover) return;

    if (now - p.actionStart >= p.actionDuration)
    {
        p.state = PlayerState::Idle;
        p.y = p.groundY - p.h;
    }
}




// ============================================================
// 입력 / 카메라 / 업데이트
// ============================================================
void HandleInput(GameState& s, double now)
{
    bool spaceDown = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
    bool aDown = (GetAsyncKeyState('A') & 0x8000) != 0;
    bool escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;

    if (escDown)
        ExitProcess(0);

    bool pressedSpace = spaceDown && !s.prevSpaceDown;
    bool pressedA = aDown && !s.prevADown;

    s.prevSpaceDown = spaceDown;
    s.prevADown = aDown;

    int idx = FindNextNode(s);

    if (pressedA)
    {
        
        
            // 바로 공격 가능한 상태면 즉시 실행
            if ((s.player.state == PlayerState::Idle || s.player.state == PlayerState::Recover) &&
                    idx >= 0 && !s.nodes[idx].destroyed)
            {
                StartHitAction(s, idx, now);
            }
            else
            {
                // 전진 중/회복 중 너무 빨리 눌러도 버퍼에 저장
                s.bufferedAttack = true;
                s.bufferedAttackExpire = now + 0.18;

            }
        
    }

    if (pressedSpace)
    {
        if (s.player.state == PlayerState::Idle || s.player.state == PlayerState::Recover)
        {
            if (idx >= 0)
            {
                if (s.nodes[idx].destroyed)
                {
                    StartAdvanceDash(s, idx, now);
                }
                else
                {
                    s.combo = 0;
                    s.banner.text = L"HIT FIRST";
                    s.banner.endTime = now + 0.22;
                }
            }
            else if (AllDestroyed(s))
            {
                s.finished = true;
            }
        }
    }
}

void UpdateEffects(GameState& s, double now)
{
    for (auto& sh : s.shards)
    {
        if (!sh.active) continue;
        sh.x += sh.vx;
        sh.y += sh.vy;
        sh.vy += sh.gravity;
        if (now >= sh.endTime) sh.active = false;
    }

    for (auto& d : s.dusts)
    {
        if (!d.active) continue;
        d.x += d.vx;
        d.y += d.vy;
        d.vy += d.gravity;
        if (now >= d.endTime) d.active = false;
    }

    for (auto& a : s.afters)
    {
        if (!a.active) continue;
        if (now >= a.endTime) a.active = false;
    }

    for (auto& f : s.flashes)
    {
        if (!f.active) continue;
        if (now >= f.endTime) f.active = false;
    }
}

void UpdateCamera(GameState& s)
{
    // 플레이어를 화면 안 특정 위치에 붙잡기 위한 기준
    double playerFootWorldX = s.player.worldX;
    double playerFootWorldY = s.player.groundY;

    // "플레이어가 화면에서 CAMERA_ANCHOR 위치에 오도록" 카메라를 역산
    double targetCameraX = playerFootWorldX - CAMERA_ANCHOR_X;
    double targetCameraY = playerFootWorldY - CAMERA_ANCHOR_Y;

    // 시작 지점에서 너무 왼쪽으로는 안 가게
    if (targetCameraX < 0.0)
        targetCameraX = 0.0;

    // 세로도 과하게 튀지 않게 최소값 제한
    if (targetCameraY < 0.0)
        targetCameraY = 0.0;

    // 캐릭터가 급가속/상승해도 시야가 늦게 끌려오지 않도록
    double followX = 0.30;
    double followY = 0.30;

    if (s.player.state == PlayerState::AdvanceDash)
    {
        followX = 0.42;
        followY = 0.42;
    }
    else if (s.player.state == PlayerState::HitStrike)
    {
        followX = 0.22;
        followY = 0.22;
    }

    s.cameraX = Lerp(s.cameraX, targetCameraX, followX);
    s.cameraY = Lerp(s.cameraY, targetCameraY, followY);

    s.bgFarX = s.cameraX * 0.22;
    s.bgMidX = s.cameraX * 0.48;
    s.bgNearX = s.cameraX * 0.82;

    // 플레이어의 화면상 위치도 세로까지 계산
    s.player.screenX = s.player.worldX - s.cameraX;
}


void UpdateGame(GameState& s, double now)
{
    HandleInput(s, now);
    ConsumeBufferedAttack(s, now);
    UpdateHitAction(s, now);
    UpdateAdvanceDash(s, now);
    UpdateRecover(s, now);
    UpdateEffects(s, now);
    UpdateCamera(s);

    if (s.gameOver)
    {
        s.finished = true;
        s.banner.text = L"GAME OVER";
        s.banner.endTime = now + 1.0;
        return;
    }

    if (AllDestroyed(s))
    {
        int idx = FindNextNode(s);
        if (idx < 0 && s.player.state == PlayerState::Idle)
            s.finished = true;
    }


}



// ============================================================
// 그리기
// ============================================================

void DrawLetterG(HalfBlockConsoleBuffer& g, int x, int y, WORD c)
{
    g.Rect(x + 0, y + 0, 5, 1, c);
    g.Rect(x + 0, y + 1, 1, 5, c);
    g.Rect(x + 0, y + 5, 5, 1, c);

    g.Rect(x + 4, y + 3, 1, 2, c);
    g.Rect(x + 2, y + 3, 3, 1, c);
}

void DrawLetterO(HalfBlockConsoleBuffer& g, int x, int y, WORD c)
{
    g.Rect(x + 0, y + 0, 5, 1, c);
    g.Rect(x + 0, y + 5, 5, 1, c);
    g.Rect(x + 0, y + 1, 1, 4, c);
    g.Rect(x + 4, y + 1, 1, 4, c);
}

void DrawLetterA(HalfBlockConsoleBuffer& g, int x, int y, WORD c)
{
    g.Rect(x + 0, y + 1, 1, 5, c);
    g.Rect(x + 4, y + 1, 1, 5, c);
    g.Rect(x + 1, y + 0, 3, 1, c);
    g.Rect(x + 1, y + 3, 3, 1, c);
}

void DrawLetterL(HalfBlockConsoleBuffer& g, int x, int y, WORD c)
{
    g.Rect(x + 0, y + 0, 1, 6, c);
    g.Rect(x + 0, y + 5, 5, 1, c);
}

void DrawGoalPixelText(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD black = 0;
    WORD red = C(FOREGROUND_RED, true);
    WORD yellow = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

    // 글자 뒤 검은 배경판
    g.Rect(x - 1, y - 1, 30, 8, black);

    // GOAL 글자
    DrawLetterG(g, x + 0, y, red);
    DrawLetterO(g, x + 7, y, red);
    DrawLetterA(g, x + 14, y, red);
    DrawLetterL(g, x + 21, y, red);

    // 양옆 장식 별
    g.Pixel(x - 4, y + 2, yellow);
    g.Pixel(x - 3, y + 1, yellow);
    g.Pixel(x - 3, y + 2, yellow);
    g.Pixel(x - 3, y + 3, yellow);
    g.Pixel(x - 2, y + 2, yellow);

    g.Pixel(x + 30, y + 2, yellow);
    g.Pixel(x + 31, y + 1, yellow);
    g.Pixel(x + 31, y + 2, yellow);
    g.Pixel(x + 31, y + 3, yellow);
    g.Pixel(x + 32, y + 2, yellow);
}

void DrawBanner(HalfBlockConsoleBuffer& g, const Banner& b, double now)
{
    if (b.text.empty() || now > b.endTime) return;
    WORD c = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    int x = (SCREEN_W - (int)b.text.size() - 4) / 2;
    g.Text(x, 64, L"[ " + b.text + L" ]", c);
}

void DrawHud(HalfBlockConsoleBuffer& g, const GameState& s)
{
    WORD hud = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

    g.Text(2, 2, L"CHAIN CRASH / TERRAIN DASH", hud);
    g.Text(2, 6, L"A     : HIT TIMING", hud);
    g.Text(2, 8, L"SPACE : ADVANCE", hud);
    g.Text(2, 10, L"ESC   : QUIT", hud);

    g.Text(2, 14, L"HIT    : " + to_wstring(s.destroyedCount), hud);
    g.Text(2, 16, L"COMBO  : " + to_wstring(s.combo), hud);
    g.Text(2, 18, L"MAX    : " + to_wstring(s.maxCombo), hud);

    int remain = 0;
    for (const auto& n : s.nodes) if (!n.destroyed) remain++;
    g.Text(2, 22, L"REMAIN : " + to_wstring(remain), hud);
    g.Text(2, 24, L"TRY    : " + to_wstring(s.attempt), hud);
}

void DrawAfterImageRunner(HalfBlockConsoleBuffer& g, const AfterImage& a)
{
    // 잔상은 간략화된 실루엣으로 그림
    g.Rect(a.x + 4, a.y + 3, 8, 6, a.tint);
    g.Rect(a.x + 5, a.y + 10, 7, 6, a.tint);
    if (a.frame == 0)
    {
        g.Rect(a.x + 6, a.y + 17, 2, 4, a.tint);
        g.Rect(a.x + 10, a.y + 16, 2, 4, a.tint);
    }
    else
    {
        g.Rect(a.x + 7, a.y + 16, 2, 4, a.tint);
        g.Rect(a.x + 9, a.y + 17, 2, 4, a.tint);
    }
}

void DrawFlash(HalfBlockConsoleBuffer& g, const ImpactFlash& f)
{
    WORD c1 = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD c2 = C(FOREGROUND_BLUE, true);

    g.Line(f.x - 10, f.y, f.x + 10, f.y, c1);
    g.Line(f.x, f.y - 7, f.x, f.y + 7, c1);
    g.Line(f.x - 7, f.y - 6, f.x + 7, f.y + 6, c2);
    g.Line(f.x - 7, f.y + 6, f.x + 7, f.y - 6, c2);
}

void DrawWorld(GameState& s, double now)
{
    s.g.Clear();

    DrawBackground(s.g, s);

    // -----------------------------
    // 1) 지상 구간만 바닥을 그림
    // -----------------------------
    {
        double prevWorldX = 0.0;
        bool prevWasGround = true;

        for (int i = 0; i < (int)s.nodes.size(); ++i)
        {
            const auto& n = s.nodes[i];

            if (IsGroundNode(n))
            {
                int sx0 = (int)round(prevWorldX - s.cameraX);
                int sx1 = (int)round(n.worldX + 18.0 - s.cameraX);

                DrawGroundSegment(s.g, sx0, sx1, ToScreenY(s, BASE_GROUND_Y));

                prevWorldX = n.worldX + 18.0;
                prevWasGround = true;
            }
            else
            {
                // 공중 구간 시작 전까지만 바닥을 그림
                if (prevWasGround)
                {
                    int sx0 = (int)round(prevWorldX - s.cameraX);
                    int sx1 = (int)round(n.worldX - 8.0 - s.cameraX);

                    DrawGroundSegment(s.g, sx0, sx1, ToScreenY(s, BASE_GROUND_Y));
                }

                prevWorldX = n.worldX + 18.0;
                prevWasGround = false;
            }
        }

        // 마지막 노드가 지상이면 끝까지 바닥 연장
        if (!s.nodes.empty() && IsGroundNode(s.nodes.back()))
        {
            int sx0 = (int)round((s.nodes.back().worldX + 18.0) - s.cameraX);
            int sx1 = VIRTUAL_W - 1;
            DrawGroundSegment(s.g, sx0, sx1, ToScreenY(s, BASE_GROUND_Y));
        }
    }

    vector<int> preview = FindPreviewNodes(s, 3);

    for (int i = 0; i < (int)s.nodes.size(); ++i)
    {
        const auto& n = s.nodes[i];

        int sx = (int)round(n.worldX - s.cameraX);
        int sy = ToScreenY(s, n.groundY);

        if (sx < -24 || sx > VIRTUAL_W + 24) continue;

        if (!n.destroyed)
        {
            switch (n.kind)
            {
            case NodeKind::GroundLow:
                DrawNodeLow(s.g, sx, sy);
                break;

            case NodeKind::GroundHigh:
                DrawNodeHigh(s.g, sx, sy);
                break;

            case NodeKind::AirLow:
               
                DrawNodeLow(s.g, sx, sy);
                break;

            case NodeKind::AirHigh:
                
                DrawNodeHigh(s.g, sx, sy);
                break;
            
            }
        }

        int order = -1;
        for (int k = 0; k < (int)preview.size(); ++k)
        {
            if (preview[k] == i)
            {
                order = k;
                break;
            }
        }

        if (order != -1)
        {
            int ringX = sx + 5;
            int ringY = sy - (IsStrongNode(n) ? 18 : 11);

            WORD ringColor;
            if (order == 0) ringColor = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
            else if (order == 1) ringColor = C(FOREGROUND_GREEN | FOREGROUND_BLUE);
            else ringColor = C(FOREGROUND_BLUE);

            if (now < n.hitFlashEnd)
                ringColor = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

            DrawTimingRing(s.g, ringX, ringY, GetRingProgress(n, now), ringColor);

            if (order == 0 && s.player.state != PlayerState::AdvanceDash)
            {
                if (!n.destroyed)
                {
                    DrawNodeLockMarker(s.g, sx, sy);
                    s.g.Text(sx + 1, sy - 28, L"A", C(FOREGROUND_RED | FOREGROUND_GREEN, true));
                    s.g.Text(sx - 1, sy - 24, L"HP:" + to_wstring(n.hp),
                        C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
                }
                else
                {
                    s.g.Text(sx - 4, sy - 22, L"SPACE",
                        C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
                }
            }
        }
    }

    
        double goalWorldX = 1160.0;      // 마지막 장애물(1106)보다 뒤
        int goalX = (int)round(goalWorldX - s.cameraX);
        int goalY = ToScreenY(s, 20);   // 공중에 뜨는 높이

        DrawGoalPixelText(s.g, goalX, goalY);
    



    for (const auto& a : s.afters)
    {
        if (!a.active) continue;
        AfterImage temp = a;
        temp.y = ToScreenY(s, a.y);
        DrawAfterImageRunner(s.g, temp);
    }

    for (const auto& sh : s.shards)
    {
        if (!sh.active) continue;
        s.g.Pixel((int)round(sh.x), ToScreenY(s, (int)round(sh.y)), sh.color);
    }

    for (const auto& d : s.dusts)
    {
        if (!d.active) continue;
        s.g.Pixel((int)round(d.x), ToScreenY(s, (int)round(d.y)),
            C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE));
    }

    for (const auto& f : s.flashes)
    {
        if (!f.active) continue;
        ImpactFlash temp = f;
        temp.y = ToScreenY(s, f.y);
        DrawFlash(s.g, temp);
    }

    int px = (int)round(s.player.screenX);
    DrawCuteRunner(s.g, s, now, px);

    DrawHud(s.g, s);
    DrawBanner(s.g, s.banner, now);

    s.g.Present();
}

void DrawClear(GameState& s)
{
    while (true)
    {
        s.g.Clear();

        for (int y = 0; y < VIRTUAL_H; ++y)
            for (int x = 0; x < VIRTUAL_W; ++x)
                s.g.Pixel(x, y, C(FOREGROUND_BLUE));

        WORD text = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

        s.g.Text(47, 14, L"STAGE CLEAR", text);
        s.g.Text(39, 22, L"HIT COUNT : " + to_wstring(s.destroyedCount), text);
        s.g.Text(39, 26, L"MAX COMBO : " + to_wstring(s.maxCombo), text);
        s.g.Text(29, 36, L"PRESS ANY KEY TO EXIT", text);

        s.g.Present();

        if (_kbhit())
        {
            _getch();
            break;
        }

        this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

// ============================================================
// main
// ============================================================
StageSummary RunJumpStage()
{
    SetupConsole();

    GameState s;
    BuildLevel(s);
    ResetRun(s);

    PlaySound(TEXT("Syncopated_Leap.wav"), NULL, SND_FILENAME | SND_ASYNC);

    auto start = Clock::now();

    while (!s.finished)
    {
        double now = NowSec(start);
        UpdateGame(s, now);
        DrawWorld(s, now);
        this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    PlaySound(nullptr, 0, 0);

    StageSummary out;
    out.result = s.gameOver ? StageResultType::GameOver : StageResultType::Clear;
    out.stageName = L"Terrain Dash";
    out.score = s.destroyedCount * 100;
    out.maxCombo = s.maxCombo;
    out.perfect = s.perfectCount;
    out.good = s.goodCount;
    out.miss = s.missCount;
    out.extra1 = s.destroyedCount;
    return out;
}
}