#define NOMINMAX
#include <windows.h>
#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <ctime>
#include <cstdio>
#include "chapter_2.h"
#include "CommonTypes.h"
#pragma comment(lib, "winmm.lib")


using namespace std;
using Clock = chrono::high_resolution_clock;

namespace VolleyStage{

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
        vector<CHAR_INFO> out(SCREEN_W * SCREEN_H);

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

WORD C(WORD fg, bool intense = false)
{
    WORD c = fg;
    if (intense) c |= FOREGROUND_INTENSITY;
    return c;
}

void SetupConsole()
{
    SetConsoleOutputCP(CP_UTF8);

    HANDLE hStdOut = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD size = { (SHORT)SCREEN_W, (SHORT)SCREEN_H };
    SMALL_RECT rect = { 0, 0, (SHORT)(SCREEN_W - 1), (SHORT)(SCREEN_H - 1) };

    SetConsoleScreenBufferSize(hStdOut, size);
    SetConsoleWindowInfo(hStdOut, TRUE, &rect);
}

int HashInt(int x)
{
    x = ((x >> 16) ^ x) * 73244475;
    x = ((x >> 16) ^ x) * 73244475;
    x = (x >> 16) ^ x;
    return x & 0x7fffffff;
}

// ============================================================
// 게임 타입
// ============================================================
enum class BallType
{
    Straight,

    CurveLowLeft,
    CurveLowRight,

    CurveMidLeft,
    CurveMidRight,

    CurveHighLeft,
    CurveHighRight
};

struct Vec2
{
    double x = 0.0;
    double y = 0.0;
};

enum class JudgeType
{
    None,
    Perfect,
    Good,
    Miss
};

enum class PlayerState
{
    Idle,
    Receive,
    Recover,
    Fail
};

struct BallEvent
{
    double spawnTime = 0.0;
    double targetTime = 0.0;
    BallType type = BallType::Straight;
    JudgeType result = JudgeType::None;

    bool resolved = false;
    bool hit = false;
};

struct BezierPath
{
    Vec2 p0, p1, p2, p3;
};

struct BallPos
{
    bool visible = false;
    int x = 0;
    int y = 0;
};

struct Effect
{
    bool active = false;
    double endTime = 0.0;
    int kind = 0; // 1: hit, 2: miss
    int x = 0;
    int y = 0;
    bool strong = false;
};

struct ReturnBall
{
    bool active = false;
    double startTime = 0.0;
    double duration = 0.0;
    int sx = 0, sy = 0;
    int ex = 0, ey = 0;
};

struct Player
{
    int combo = 0;
    int maxCombo = 0;
    int score = 0;

    PlayerState state = PlayerState::Idle;
    double stateEndTime = 0.0;

    void SetState(PlayerState s, double now, double duration = 0.0)
    {
        state = s;
        stateEndTime = now + duration;
    }
};

double GetFlightTime(BallType type)
{
    switch (type)
    {
    case BallType::Straight:
        return 0.62;

    case BallType::CurveLowLeft:
    case BallType::CurveLowRight:
        return 0.80;

    case BallType::CurveMidLeft:
    case BallType::CurveMidRight:
        return 1.00;

    case BallType::CurveHighLeft:
    case BallType::CurveHighRight:
        return 1.22;
    }

    return 0.9;
}

Vec2 CubicBezier(const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3, double t)
{
    double u = 1.0 - t;
    double tt = t * t;
    double uu = u * u;
    double uuu = uu * u;
    double ttt = tt * t;

    Vec2 out;
    out.x = uuu * p0.x
        + 3.0 * uu * t * p1.x
        + 3.0 * u * tt * p2.x
        + ttt * p3.x;

    out.y = uuu * p0.y
        + 3.0 * uu * t * p1.y
        + 3.0 * u * tt * p2.y
        + ttt * p3.y;

    return out;
}

BezierPath MakeBallPath(BallType type, const Vec2& start, const Vec2& end)
{
    BezierPath path;
    path.p0 = start;
    path.p3 = end;

    switch (type)
    {
    case BallType::Straight:
        path.p1 = { start.x - 8.0,  start.y + 2.0 };
        path.p2 = { end.x + 8.0,    end.y - 4.0 };
        break;

    case BallType::CurveLowLeft:
        path.p1 = { start.x - 8.0,  start.y + 1.0 };
        path.p2 = { end.x - 6.0,    end.y - 8.0 };
        break;

    case BallType::CurveMidLeft:
        path.p1 = { start.x - 24.0, start.y - 8.0 };
        path.p2 = { end.x - 14.0,   end.y - 12.0 };
        break;

    case BallType::CurveHighLeft:
        path.p1 = { start.x - 42.0, start.y - 22.0 };
        path.p2 = { end.x - 22.0,   end.y - 18.0 };
        break;

    case BallType::CurveLowRight:
        path.p1 = { start.x + 2.0,  start.y + 3.0 };
        path.p2 = { end.x + 10.0,   end.y - 5.0 };
        break;

    case BallType::CurveMidRight:
        path.p1 = { start.x + 8.0,  start.y + 12.0 };
        path.p2 = { end.x + 22.0,   end.y + 0.0 };
        break;

    case BallType::CurveHighRight:
        path.p1 = { start.x + 10.0, start.y + 28.0 };
        path.p2 = { end.x + 36.0,   end.y + 8.0 };
        break;
    }

    return path;
}

wstring JudgeToText(JudgeType j)
{
    switch (j)
    {
    case JudgeType::Perfect: return L"PERFECT";
    case JudgeType::Good:    return L"GOOD";
    case JudgeType::Miss:    return L"MISS";
    default:                 return L"";
    }
}

int JudgeScore(JudgeType j)
{
    switch (j)
    {
    case JudgeType::Perfect: return 300;
    case JudgeType::Good:    return 150;
    default:                 return 0;
    }
}

void AddBall(vector<BallEvent>& chart, double targetTime, BallType type)
{
    BallEvent e;
    e.type = type;
    e.targetTime = targetTime;
    e.spawnTime = targetTime - GetFlightTime(type);
    chart.push_back(e);
}

// ============================================================
// 공 위치 계산
// ============================================================
BallPos GetBallPosition(const BallEvent& e, double now, const Vec2& start, const Vec2& end)
{
    BallPos out;

    if (now < e.spawnTime || now > e.targetTime + 0.20)
        return out;

    double life = e.targetTime - e.spawnTime;
    if (life <= 0.0001)
        return out;

    double t = (now - e.spawnTime) / life;
    t = Clamp(t, 0.0, 1.0);

    BezierPath path = MakeBallPath(e.type, start, end);
    Vec2 p = CubicBezier(path.p0, path.p1, path.p2, path.p3, t);

    out.x = (int)round(p.x);
    out.y = (int)round(p.y);
    out.visible = true;
    return out;
}

// ============================================================
// 도시 배경
// ============================================================
void DrawBackgroundCity(HalfBlockConsoleBuffer& g, double now)
{
    (void)now;

    const int skylineY = 18;
    const int courtTopY = 19;
    const int courtBottomY = 71;

    WORD skyTop = C(FOREGROUND_BLUE | FOREGROUND_INTENSITY, true);
    WORD skyMid = C(FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    WORD skyBottom = C(FOREGROUND_BLUE | FOREGROUND_INTENSITY, true);

    for (int y = 0; y < skylineY; ++y)
    {
        WORD c = skyTop;
        if (y >= 8 && y < 18) c = skyMid;
        if (y >= 18)          c = skyBottom;

        for (int x = 0; x < VIRTUAL_W; ++x)
            g.Pixel(x, y, c);
    }

    WORD sunCore = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD sunSoft = C(FOREGROUND_RED, true);

    int sunX = 112;
    int sunY = 5;

    g.Rect(sunX - 4, sunY - 2, 8, 4, sunCore);
    g.Rect(sunX - 2, sunY - 4, 4, 8, sunCore);

    g.Rect(sunX - 5, sunY - 1, 1, 2, sunSoft);
    g.Rect(sunX + 4, sunY - 1, 1, 2, sunSoft);
    g.Rect(sunX - 1, sunY - 5, 2, 1, sunSoft);
    g.Rect(sunX - 1, sunY + 4, 2, 1, sunSoft);

    WORD building = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD windowCol = C(FOREGROUND_BLUE, true);

    auto Building = [&](int x, int w, int h)
        {
            int top = skylineY - h;
            int bottom = skylineY;

            g.Rect(x, top, w, bottom - top, building);

            for (int yy = top + 2; yy < bottom - 2; yy += 4)
            {
                for (int xx = x + 1; xx < x + w - 1; xx += 3)
                {
                    if (((xx + yy) % 2) == 0)
                        g.Pixel(xx, yy, windowCol);
                }
            }
        };

    Building(4, 8, 10);
    Building(15, 7, 15);
    Building(24, 10, 12);
    Building(38, 9, 18);
    Building(50, 12, 13);
    Building(66, 8, 17);
    Building(78, 11, 11);
    Building(93, 9, 16);

    WORD skylineLine = C(FOREGROUND_RED | FOREGROUND_BLUE, true);
    g.Line(0, skylineY, VIRTUAL_W - 1, skylineY, skylineLine);

    WORD court = C(FOREGROUND_GREEN);
    WORD courtDot = C(FOREGROUND_BLUE | FOREGROUND_GREEN);

    for (int y = courtTopY; y <= courtBottomY; ++y)
        for (int x = 0; x < VIRTUAL_W; ++x)
            g.Pixel(x, y, court);

    for (int i = 0; i < 120; ++i)
    {
        int x = HashInt(i * 29 + 3) % VIRTUAL_W;
        int y = courtTopY + 2 + (HashInt(i * 17 + 9) % (courtBottomY - courtTopY - 3));
        g.Pixel(x, y, courtDot);
    }

    WORD line = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

    g.Line(18, 67, 108, 67, line);
    g.Line(26, 61, 100, 61, line);
    g.Line(34, 55, 92, 55, line);

    g.Line(18, 67, 34, 55, line);
    g.Line(108, 67, 92, 55, line);

    g.Line(63, 55, 63, 67, C(FOREGROUND_GREEN, true));

    WORD pole = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    g.Rect(8, 20, 1, skylineY, pole);
    g.Rect(110, 18, 1, skylineY + 2, pole);

    g.Rect(6, 20, 5, 2, line);
    g.Rect(108, 18, 5, 2, line);

    g.Text(3, 2, L"VOLLEYBALL RECEIVE STAGE", C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
    g.Text(46, 2, L"CITY VOLLEY RHYTHM", C(FOREGROUND_BLUE | FOREGROUND_GREEN, true));
}

// ============================================================
// 캐릭터
// ============================================================
void DrawVolleyballPlayerIdle(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD body = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    g.Rect(x + 7, y + 0, 5, 4, skin);
    g.Rect(x + 8, y - 1, 3, 1, dark);
    g.Rect(x + 8, y + 4, 3, 1, skin);

    g.Rect(x + 4, y + 5, 11, 5, body);
    g.Rect(x + 5, y + 10, 9, 5, body);

    g.Rect(x + 2, y + 6, 2, 7, body);
    g.Rect(x + 15, y + 6, 2, 7, body);

    g.Rect(x + 7, y + 15, 5, 3, dark);
    g.Rect(x + 7, y + 18, 3, 10, dark);
    g.Rect(x + 11, y + 18, 3, 10, dark);
}

void DrawVolleyballPlayerReceiveA(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD body = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    g.Rect(x + 7, y + 1, 5, 4, skin);
    g.Rect(x + 4, y + 6, 11, 5, body);
    g.Rect(x + 5, y + 11, 9, 4, body);

    g.Line(x + 4, y + 11, x + 10, y + 17, body);
    g.Line(x + 15, y + 11, x + 10, y + 17, body);
    g.Rect(x + 9, y + 17, 4, 2, skin);

    g.Rect(x + 7, y + 18, 3, 8, dark);
    g.Rect(x + 11, y + 18, 3, 8, dark);
}

void DrawVolleyballPlayerReceiveB(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD body = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    g.Rect(x + 7, y + 2, 5, 4, skin);
    g.Rect(x + 4, y + 7, 11, 5, body);
    g.Rect(x + 5, y + 12, 9, 3, body);

    g.Line(x + 4, y + 12, x + 10, y + 18, body);
    g.Line(x + 15, y + 12, x + 10, y + 18, body);
    g.Rect(x + 9, y + 18, 4, 2, skin);

    g.Rect(x + 7, y + 18, 3, 9, dark);
    g.Rect(x + 11, y + 18, 3, 9, dark);
}

// ============================================================
// 공 / 이펙트
// ============================================================
void DrawVolleyBall(HalfBlockConsoleBuffer& g, int x, int y, WORD col)
{
    g.Rect(x + 1, y + 0, 2, 1, col);
    g.Rect(x + 0, y + 1, 4, 2, col);
    g.Rect(x + 1, y + 3, 2, 1, col);
}

void DrawBallTrail(HalfBlockConsoleBuffer& g, int x, int y, WORD col)
{
    g.Pixel(x + 4, y - 2, col);
    g.Pixel(x + 6, y - 3, col);
    g.Pixel(x + 8, y - 4, col);
}

void DrawReceiveZone(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD z = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    g.Line(x - 3, y, x + 3, y, z);
    g.Rect(x - 1, y - 1, 2, 3, z);
}

void DrawReceiveFx(HalfBlockConsoleBuffer& g, int x, int y, bool strong)
{
    WORD c1 = strong
        ? C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true)
        : C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    g.Line(x - 5, y, x + 5, y, c1);
    g.Line(x, y - 4, x, y + 4, c1);
    g.Line(x - 4, y - 3, x + 4, y + 3, c1);
    g.Line(x - 4, y + 3, x + 4, y - 3, c1);
}

void DrawMissFx(HalfBlockConsoleBuffer& g, int x, int y)
{
    g.Text(x, y, L"MISS", C(FOREGROUND_RED, true));
}

void DrawPunchArcLeftBig(HalfBlockConsoleBuffer& g, int x, int y, WORD col)
{
    g.Line(x - 2, y + 8, x - 8, y + 2, col);
    g.Line(x - 8, y + 2, x - 14, y - 2, col);
    g.Line(x - 14, y - 2, x - 20, y - 4, col);

    g.Line(x - 1, y + 10, x - 7, y + 4, col);
    g.Line(x - 7, y + 4, x - 13, y + 0, col);
    g.Line(x - 13, y + 0, x - 19, y - 2, col);

    g.Line(x + 0, y + 12, x - 6, y + 6, col);
    g.Line(x - 6, y + 6, x - 12, y + 2, col);
    g.Line(x - 12, y + 2, x - 18, y + 0, col);
}

void DrawPunchArcRightBig(HalfBlockConsoleBuffer& g, int x, int y, WORD col)
{
    g.Line(x + 2, y + 8, x + 8, y + 2, col);
    g.Line(x + 8, y + 2, x + 14, y - 2, col);
    g.Line(x + 14, y - 2, x + 20, y - 4, col);

    g.Line(x + 1, y + 10, x + 7, y + 4, col);
    g.Line(x + 7, y + 4, x + 13, y + 0, col);
    g.Line(x + 13, y + 0, x + 19, y - 2, col);

    g.Line(x + 0, y + 12, x + 6, y + 6, col);
    g.Line(x + 6, y + 6, x + 12, y + 2, col);
    g.Line(x + 12, y + 2, x + 18, y + 0, col);
}

void DrawThrowArcRightBig(HalfBlockConsoleBuffer& g, int x, int y, WORD col)
{
    g.Line(x + 2, y + 10, x + 8, y + 4, col);
    g.Line(x + 8, y + 4, x + 13, y - 2, col);
    g.Line(x + 13, y - 2, x + 16, y - 10, col);

    g.Line(x + 4, y + 12, x + 10, y + 6, col);
    g.Line(x + 10, y + 6, x + 15, y + 0, col);
    g.Line(x + 15, y + 0, x + 18, y - 8, col);

    g.Line(x + 6, y + 14, x + 12, y + 8, col);
    g.Line(x + 12, y + 8, x + 17, y + 2, col);
    g.Line(x + 17, y + 2, x + 20, y - 6, col);
}

void DrawThrowArcLeftBig(HalfBlockConsoleBuffer& g, int x, int y, WORD col)
{
    g.Line(x - 2, y + 10, x - 8, y + 4, col);
    g.Line(x - 8, y + 4, x - 13, y - 2, col);
    g.Line(x - 13, y - 2, x - 16, y - 10, col);

    g.Line(x - 4, y + 12, x - 10, y + 6, col);
    g.Line(x - 10, y + 6, x - 15, y + 0, col);
    g.Line(x - 15, y + 0, x - 18, y - 8, col);

    g.Line(x - 6, y + 14, x - 12, y + 8, col);
    g.Line(x - 12, y + 8, x - 17, y + 2, col);
    g.Line(x - 17, y + 2, x - 20, y - 6, col);
}

// ============================================================
// HUD
// ============================================================
wstring BallTypeToLabel(BallType type)
{
    switch (type)
    {
    case BallType::Straight:       return L"STRAIGHT";
    case BallType::CurveLowLeft:   return L"LOW-L";
    case BallType::CurveLowRight:  return L"LOW-R";
    case BallType::CurveMidLeft:   return L"MID-L";
    case BallType::CurveMidRight:  return L"MID-R";
    case BallType::CurveHighLeft:  return L"HIGH-L";
    case BallType::CurveHighRight: return L"HIGH-R";
    default:                       return L"STRAIGHT";
    }
}

bool IsLeftCurve(BallType t)
{
    return t == BallType::CurveLowLeft ||
        t == BallType::CurveMidLeft ||
        t == BallType::CurveHighLeft;
}

bool IsRightCurve(BallType t)
{
    return t == BallType::CurveLowRight ||
        t == BallType::CurveMidRight ||
        t == BallType::CurveHighRight;
}

WORD BallTypeToColor(BallType type)
{
    switch (type)
    {
    case BallType::Straight:
        return C(FOREGROUND_RED | FOREGROUND_GREEN, true);

    case BallType::CurveLowLeft:
    case BallType::CurveLowRight:
        return C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    case BallType::CurveMidLeft:
    case BallType::CurveMidRight:
        return C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    case BallType::CurveHighLeft:
    case BallType::CurveHighRight:
        return C(FOREGROUND_RED, true);
    }
    return C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

void DrawHud(HalfBlockConsoleBuffer& g, const Player& p, BallType nextType, double remain)
{
    WORD text = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD cyan = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    g.Text(3, 60, L"SCORE : " + to_wstring(p.score), text);
    g.Text(3, 64, L"COMBO : " + to_wstring(p.combo), text);
    g.Text(3, 68, L"MAX   : " + to_wstring(p.maxCombo), text);

    wstring next = BallTypeToLabel(nextType);

    g.Text(3, 16, L"NEXT", C(FOREGROUND_RED | FOREGROUND_GREEN, true));
    g.Text(10, 16, next, cyan);

    wchar_t buf[64];
    swprintf_s(buf, L"IN %.2f", remain);
    g.Text(3, 20, buf, text);

    g.Text(3, 8, L"SPACE : RECEIVE", text);
    g.Text(3, 12, L"ESC : QUIT", text);
}

// ============================================================
// 스테이지
// ============================================================
class VolleyballReceiveStage
{
public:
    void Run()
    {
        SetupConsole();
        BuildChart();

        PlaySound(TEXT("High_Noon_at_the_Atoll.wav"), NULL, SND_FILENAME | SND_ASYNC);

        auto start = Clock::now();
        bool running = true;

        while (running)
        {
            double now = NowSec(start);

            HandleInput(now);
            Update(now);
            Draw(now);

            if (gameOver)
                running = false;

            // 31초가 되면 강제 종료
            if (now >= 31.0)
                running = false;

            if (AllFinished() && now > lastEventTime + 2.0 && !returnBall.active)
                running = false;

            this_thread::sleep_for(chrono::milliseconds(16));
        }

        PlaySound(nullptr, 0, 0);
    }
    bool IsGameOver() const { return gameOver; }
    int GetScore() const { return player.score; }
    int GetMaxCombo() const { return player.maxCombo; }
    int GetMissCount() const { return missCount; }

    int GetPerfectCount() const
    {
        int perfect = 0;
        for (const auto& e : chart)
            if (e.result == JudgeType::Perfect) perfect++;
        return perfect;
    }

    int GetGoodCount() const
    {
        int good = 0;
        for (const auto& e : chart)
            if (e.result == JudgeType::Good) good++;
        return good;
    }

private:
    HalfBlockConsoleBuffer g;
    Player player;
    vector<BallEvent> chart;
    vector<Effect> effects;
    ReturnBall returnBall;

    wstring judgeBanner;
    double judgeBannerEndTime = 0.0;
    double lastEventTime = 0.0;
    double enemyServeStart = -1000.0;
    double enemyServeEnd = -1000.0;

    BallType currentPlayerAttackType = BallType::Straight;
    BallType currentEnemyServeType = BallType::Straight;

    bool prevSpaceDown = false;

    int missCount = 0;
    const int maxMiss = 6;
    bool gameOver = false;

    const int enemyX = 96;
    const int enemyY = 12;

    const int playerX = 38;
    const int playerY = 40;

    const int receiveX = 56;
    const int receiveY = 46;

    const Vec2 enemyHand = { 94.0, 16.0 };
    const Vec2 receivePoint = { 54.0, 44.0 };

private:
    void BuildChart()
    {
        chart.clear();

        // High Noon at the Atoll
        // 박자감 우선 + 쉼/몰아치기 대비 강화
        // 총 길이 약 30.7초에 맞춤

        double t = 2.10;
        double beat = 0.56;   // 체감상 이 정도가 가장 자연스러움

        // =========================
        // 1) Intro - 단발, 여유
        // =========================
        AddBall(chart, t, BallType::Straight);      t += beat * 2.0;
        AddBall(chart, t, BallType::Straight);      t += beat * 2.0;

        // =========================
        // 2) 기본 리듬
        // =========================
        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveLowLeft);
        t += beat * 2.0;

        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveLowRight);
        t += beat * 2.0;

        // =========================
        // 3) 쉬고 단발
        // =========================
        AddBall(chart, t, BallType::Straight);
        t += beat * 3.0;

        // =========================
        // 4) 첫 강조 3연타
        // =========================
        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveLowLeft);
        AddBall(chart, t + beat * 1.0, BallType::CurveLowRight);
        t += beat * 2.5;

        // =========================
        // 5) 중반 안정
        // =========================
        AddBall(chart, t, BallType::Straight);      t += beat * 1.5;
        AddBall(chart, t, BallType::CurveMidLeft);  t += beat * 2.0;

        AddBall(chart, t, BallType::Straight);      t += beat * 1.5;
        AddBall(chart, t, BallType::CurveMidRight); t += beat * 2.0;

        AddBall(chart, t, BallType::Straight);      t += beat * 2.0;

        // =========================
        // 6) 중반 2연타 패턴
        // =========================
        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveLowLeft);
        t += beat * 2.0;

        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveLowRight);
        t += beat * 2.0;

        // =========================
        // 7) 잠깐 쉼
        // =========================
        AddBall(chart, t, BallType::Straight);
        t += beat * 3.0;

        // =========================
        // 8) 후반 몰아치기
        // =========================
        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveLowLeft);
        AddBall(chart, t + beat * 1.0, BallType::CurveLowRight);
        AddBall(chart, t + beat * 1.5, BallType::CurveMidLeft);
        AddBall(chart, t + beat * 2.0, BallType::CurveMidRight);
        AddBall(chart, t + beat * 2.5, BallType::CurveHighLeft);
        t += beat * 4.0;

        // =========================
        // 9) 정리 구간
        // =========================
        AddBall(chart, t, BallType::Straight);      t += beat * 2.0;
        AddBall(chart, t, BallType::CurveLowLeft);  t += beat * 1.5;
        AddBall(chart, t, BallType::Straight);      t += beat * 2.0;
        AddBall(chart, t, BallType::CurveLowRight); t += beat * 1.5;

        // =========================
        // 10) 마지막 강조
        // =========================
        AddBall(chart, t, BallType::Straight);
        AddBall(chart, t + beat * 0.5, BallType::CurveMidLeft);
        AddBall(chart, t + beat * 1.0, BallType::CurveMidRight);
        t += beat * 2.5;

        // =========================
        // 11) 엔딩
        // =========================
        AddBall(chart, t, BallType::Straight);      t += beat * 2.0;
        AddBall(chart, t, BallType::CurveHighRight);

        if (!chart.empty())
            lastEventTime = chart.back().targetTime;
    }

    bool AllFinished() const
    {
        for (const auto& e : chart)
            if (!e.resolved) return false;
        return true;
    }

    int FindNearestBall(double now) const
    {
        int best = -1;
        double bestDiff = 1e18;

        for (int i = 0; i < (int)chart.size(); ++i)
        {
            const auto& e = chart[i];
            if (e.resolved) continue;

            double diff = fabs(now - e.targetTime);
            if (diff < bestDiff)
            {
                bestDiff = diff;
                best = i;
            }
        }

        return best;
    }

    BallType GetNextBallType(double now) const
    {
        for (const auto& e : chart)
            if (!e.resolved && e.targetTime >= now - 0.25)
                return e.type;
        return BallType::Straight;
    }

    double GetNextBallRemain(double now) const
    {
        for (const auto& e : chart)
            if (!e.resolved && e.targetTime >= now - 0.25)
                return max(0.0, e.targetTime - now);
        return 0.0;
    }

    void HandleInput(double now)
    {
        bool spaceDown = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
        bool escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;

        if (escDown)
            ExitProcess(0);

        bool pressed = spaceDown && !prevSpaceDown;
        if (pressed)
        {
            player.SetState(PlayerState::Receive, now, 0.16);

            int idx = FindNearestBall(now);
            if (idx >= 0)
            {
                auto& e = chart[idx];
                if (!e.resolved)
                {
                    currentPlayerAttackType = e.type;

                    BallPos bp = GetBallPosition(e, now, enemyHand, receivePoint);
                    double diff = fabs(now - e.targetTime);

                    if (diff <= 0.06)
                        ResolveHit(e, JudgeType::Perfect, now);
                    else if (diff <= 0.13)
                        ResolveHit(e, JudgeType::Good, now);
                    else
                        ResolveMiss(e, bp, now);
                }
            }
        }

        prevSpaceDown = spaceDown;
    }

    void ResolveHit(BallEvent& e, JudgeType judge, double now)
    {
        e.resolved = true;
        e.hit = true;
        e.result = judge;

        player.combo++;
        player.maxCombo = max(player.maxCombo, player.combo);
        player.score += JudgeScore(judge);

        effects.push_back({ true, now + 0.16, 1, receiveX, receiveY, judge == JudgeType::Perfect });
        judgeBanner = JudgeToText(judge);
        judgeBannerEndTime = now + 0.40;

        returnBall.active = true;
        returnBall.startTime = now;
        returnBall.duration = 0.40;
        returnBall.sx = receiveX + 2;
        returnBall.sy = receiveY - 1;
        returnBall.ex = 78;
        returnBall.ey = 18;

        prevSpaceDown = false;
    }

    void ResolveMiss(BallEvent& e, const BallPos& bp, double now)
    {
        e.resolved = true;
        e.hit = false;
        e.result = JudgeType::Miss;

        player.combo = 0;
        player.SetState(PlayerState::Fail, now, 0.18);

        effects.push_back({ true, now + 0.18, 2, bp.x, bp.y, false });
        judgeBanner = L"MISS";
        judgeBannerEndTime = now + 0.40;

        missCount++;
        if (missCount >= maxMiss)
            gameOver = true;

        prevSpaceDown = false;
    }

    void UpdateEnemyAnim(double now)
    {
        bool found = false;
        for (const auto& e : chart)
        {
            if (e.resolved) continue;

            if (now >= e.spawnTime - 0.10 && now <= e.spawnTime + 0.06)
            {
                enemyServeStart = e.spawnTime - 0.10;
                enemyServeEnd = e.spawnTime + 0.10;
                currentEnemyServeType = e.type;
                found = true;
                break;
            }
        }

        if (!found && now > enemyServeEnd)
        {
            enemyServeStart = -1000.0;
            enemyServeEnd = -1000.0;
            currentEnemyServeType = BallType::Straight;
        }
    }

    void UpdateMissedBalls(double now)
    {
        for (auto& e : chart)
        {
            if (e.resolved) continue;

            BallPos bp = GetBallPosition(e, now, enemyHand, receivePoint);
            if (!bp.visible) continue;

            if (now > e.targetTime + 0.18)
            {
                e.resolved = true;
                e.hit = false;
                e.result = JudgeType::Miss;
                player.combo = 0;

                effects.push_back({ true, now + 0.20, 2, bp.x, bp.y, false });
                judgeBanner = L"MISS";
                judgeBannerEndTime = now + 0.40;

                missCount++;
                if (missCount >= maxMiss)
                    gameOver = true;
            }
        }
    }

    void UpdateEffects(double now)
    {
        for (auto& fx : effects)
        {
            if (fx.active && now >= fx.endTime)
                fx.active = false;
        }
    }

    void UpdateReturnBall(double now)
    {
        if (!returnBall.active) return;
        if (now >= returnBall.startTime + returnBall.duration)
            returnBall.active = false;
    }

    void UpdatePlayerState(double now)
    {
        if ((player.state == PlayerState::Receive ||
            player.state == PlayerState::Recover ||
            player.state == PlayerState::Fail) &&
            now >= player.stateEndTime)
        {
            player.SetState(PlayerState::Idle, now);
        }
    }

    void Update(double now)
    {
        UpdateEnemyAnim(now);
        UpdateMissedBalls(now);
        UpdateEffects(now);
        UpdateReturnBall(now);
        UpdatePlayerState(now);
    }

    void DrawEnemy(double now)
    {
        int bob = (int)round(sin(now * 7.0 + 1.2) * 1.0);

        int x = enemyX;
        int y = enemyY + bob;

        WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
        WORD upper = C(FOREGROUND_RED | FOREGROUND_GREEN); // 주황 상의
        WORD lower = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); // 회색 하의
        WORD rightHand = C(FOREGROUND_RED | FOREGROUND_GREEN); // 주황
        WORD leftHand = C(FOREGROUND_BLUE, true);              // 파랑

        auto DrawBaseBody = [&](int torsoShift, int hipShift)
            {
                g.Rect(x + 2 + torsoShift, y + 0, 4, 3, skin);
                g.Rect(x + 1 + torsoShift, y + 3, 7, 4, upper);
                g.Rect(x + 2 + hipShift, y + 7, 2, 7, lower);
                g.Rect(x + 5 + hipShift, y + 7, 2, 7, lower);
            };

        if (now >= enemyServeStart && now <= enemyServeEnd)
        {
            if (currentEnemyServeType == BallType::Straight)
            {
                DrawBaseBody(0, 0);

                g.Line(x + 1, y + 4, x - 2, y + 6, leftHand);
                g.Line(x + 2, y + 4, x - 1, y + 6, leftHand);

                g.Line(x + 7, y + 4, x + 13, y + 4, rightHand);
                g.Line(x + 7, y + 5, x + 13, y + 5, rightHand);
                g.Line(x + 7, y + 6, x + 13, y + 6, rightHand);
            }
            else if (IsRightCurve(currentEnemyServeType))
            {
                DrawBaseBody(2, 1);

                g.Line(x + 1, y + 4, x - 2, y + 3, leftHand);
                g.Line(x + 2, y + 4, x - 1, y + 3, leftHand);

                g.Line(x + 6, y + 2, x + 10, y - 2, rightHand);
                g.Line(x + 7, y + 2, x + 11, y - 2, rightHand);

                g.Line(x + 10, y - 2, x + 15, y + 3, rightHand);
                g.Line(x + 11, y - 2, x + 16, y + 3, rightHand);

                g.Line(x + 15, y + 3, x + 18, y + 6, rightHand);
                g.Line(x + 16, y + 3, x + 19, y + 6, rightHand);

                g.Line(x + 2, y + 7, x + 8, y + 5, upper);

                DrawThrowArcRightBig(g, x + 8, y - 1, C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE));
            }
            else if (IsLeftCurve(currentEnemyServeType))
            {
                DrawBaseBody(-2, -1);

                g.Line(x + 7, y + 4, x + 10, y + 3, rightHand);
                g.Line(x + 8, y + 4, x + 11, y + 3, rightHand);

                g.Line(x + 2, y + 2, x - 2, y - 2, leftHand);
                g.Line(x + 3, y + 2, x - 1, y - 2, leftHand);

                g.Line(x - 2, y - 2, x - 7, y + 3, leftHand);
                g.Line(x - 1, y - 2, x - 6, y + 3, leftHand);

                g.Line(x - 7, y + 3, x - 10, y + 6, leftHand);
                g.Line(x - 6, y + 3, x - 9, y + 6, leftHand);

                g.Line(x + 6, y + 7, x + 0, y + 5, upper);

                DrawThrowArcLeftBig(g, x + 0, y - 1, C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE));
            }
            else
            {
                DrawBaseBody(0, 0);
            }
        }
        else
        {
            DrawBaseBody(0, 0);

            int sway = (int)round(sin(now * 7.0 + 1.0) * 1.0);

            g.Line(x + 1, y + 4, x - 1 - sway, y + 6, leftHand);
            g.Line(x + 2, y + 4, x + 0 - sway, y + 6, leftHand);

            g.Line(x + 7, y + 4, x + 9 + sway, y + 6, rightHand);
            g.Line(x + 8, y + 4, x + 10 + sway, y + 6, rightHand);
        }

        g.Text(enemyX - 1, 30, L"ENEMY", C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
    }

    void DrawPlayer(double now)
    {
        int bob = (int)round(sin(now * 7.0) * 1.0);

        int x = playerX;
        int y = playerY + bob;

        WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
        WORD shirt = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
        WORD pants = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        WORD rightHand = C(FOREGROUND_RED | FOREGROUND_GREEN); // 주황
        WORD leftHand = C(FOREGROUND_BLUE, true);              // 파랑

        auto DrawBaseBody = [&](int torsoShift, int hipShift)
            {
                g.Rect(x + 7 + torsoShift, y + 0, 5, 4, skin);
                g.Rect(x + 4 + torsoShift, y + 5, 11, 5, shirt);
                g.Rect(x + 5 + torsoShift, y + 10, 9, 4, shirt);
                g.Rect(x + 7 + hipShift, y + 14, 5, 3, pants);
                g.Rect(x + 7 + hipShift, y + 17, 3, 11, pants);
                g.Rect(x + 11 + hipShift, y + 17, 3, 11, pants);
            };

        if (player.state == PlayerState::Receive)
        {
            if (currentPlayerAttackType == BallType::Straight)
            {
                DrawBaseBody(2, 1);

                g.Line(x + 4, y + 8, x + 1, y + 12, leftHand);
                g.Line(x + 5, y + 8, x + 2, y + 12, leftHand);

                g.Line(x + 15, y + 8, x + 22, y + 8, rightHand);
                g.Line(x + 15, y + 9, x + 22, y + 9, rightHand);
                g.Line(x + 15, y + 10, x + 22, y + 10, rightHand);

                g.Line(x + 6, y + 13, x + 15, y + 11, shirt);
            }
            else if (IsRightCurve(currentPlayerAttackType))
            {
                // 오른쪽에서 오는 공 -> 왼손이 몸통 반대편(오른쪽)까지 가로질러 들어가서 타격
                DrawBaseBody(-1, 0);

                // 오른손(주황)은 뒤로 접어서 밸런스
                g.Line(x + 14, y + 8, x + 18, y + 12, rightHand);
                g.Line(x + 15, y + 8, x + 19, y + 12, rightHand);

                // 왼손(파랑)이 몸 앞을 가로질러 오른쪽까지 크게 휘두름
                g.Line(x + 5, y + 8, x + 11, y + 7, leftHand);
                g.Line(x + 5, y + 9, x + 11, y + 8, leftHand);

                g.Line(x + 11, y + 7, x + 18, y + 5, leftHand);
                g.Line(x + 11, y + 8, x + 18, y + 6, leftHand);

                g.Line(x + 18, y + 5, x + 24, y + 3, leftHand);
                g.Line(x + 18, y + 6, x + 24, y + 4, leftHand);

                // 몸통 비틀림/허리 회전
                g.Line(x + 6, y + 13, x + 14, y + 10, shirt);
                g.Line(x + 7, y + 13, x + 15, y + 10, shirt);

                // 잔상도 몸 오른쪽에 생기게
                DrawPunchArcRightBig(g, x + 10, y + 1, C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE));
            }

            else if (IsLeftCurve(currentPlayerAttackType))
            {
                // 왼쪽에서 오는 공 -> 오른손이 몸통 반대편(왼쪽)까지 가로질러 들어가서 타격
                DrawBaseBody(1, 0);

                // 왼손(파랑)은 뒤로 접어서 밸런스
                g.Line(x + 5, y + 8, x + 1, y + 12, leftHand);
                g.Line(x + 6, y + 8, x + 2, y + 12, leftHand);

                // 오른손(주황)이 몸 앞을 가로질러 왼쪽까지 크게 휘두름
                g.Line(x + 15, y + 8, x + 9, y + 7, rightHand);
                g.Line(x + 15, y + 9, x + 9, y + 8, rightHand);

                g.Line(x + 9, y + 7, x + 2, y + 5, rightHand);
                g.Line(x + 9, y + 8, x + 2, y + 6, rightHand);

                g.Line(x + 2, y + 5, x - 4, y + 3, rightHand);
                g.Line(x + 2, y + 6, x - 4, y + 4, rightHand);

                // 몸통 비틀림/허리 회전
                g.Line(x + 14, y + 13, x + 6, y + 10, shirt);
                g.Line(x + 15, y + 13, x + 7, y + 10, shirt);

                // 잔상도 몸 왼쪽에 생기게
                DrawPunchArcLeftBig(g, x + 10, y + 1, C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE));
            }
            else
            {
                DrawBaseBody(0, 0);
                g.Line(x + 4, y + 8, x + 1, y + 11, leftHand);
                g.Line(x + 5, y + 8, x + 2, y + 11, leftHand);

                g.Line(x + 15, y + 8, x + 18, y + 11, rightHand);
                g.Line(x + 16, y + 8, x + 19, y + 11, rightHand);
            }
        }
        else if (player.state == PlayerState::Fail)
        {
            DrawBaseBody(0, 0);

            g.Line(x + 4, y + 8, x + 1, y + 13, leftHand);
            g.Line(x + 5, y + 8, x + 2, y + 13, leftHand);

            g.Line(x + 15, y + 8, x + 18, y + 13, rightHand);
            g.Line(x + 16, y + 8, x + 19, y + 13, rightHand);
        }
        else
        {
            DrawBaseBody(0, 0);

            int sway = (int)round(sin(now * 7.0) * 1.0);

            g.Line(x + 4, y + 8, x + 1 - sway, y + 11, leftHand);
            g.Line(x + 5, y + 8, x + 2 - sway, y + 11, leftHand);

            g.Line(x + 15, y + 8, x + 18 + sway, y + 11, rightHand);
            g.Line(x + 16, y + 8, x + 19 + sway, y + 11, rightHand);
        }

        g.Text(playerX + 5, 69, L"PLAYER", C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));

        WORD sh = C(FOREGROUND_BLUE);
        g.Line(playerX + 4, playerY + 28, playerX + 16, playerY + 28, sh);
    }

    void DrawBalls(double now)
    {
        for (const auto& e : chart)
        {
            BallPos bp = GetBallPosition(e, now, enemyHand, receivePoint);
            if (!bp.visible) continue;

            WORD col = BallTypeToColor(e.type);
            DrawBallTrail(g, bp.x, bp.y, col);
            DrawVolleyBall(g, bp.x, bp.y, col);
        }

        if (returnBall.active)
        {
            double t = (now - returnBall.startTime) / returnBall.duration;
            t = Clamp(t, 0.0, 1.0);

            double x = Lerp((double)returnBall.sx, (double)returnBall.ex, t);
            double y = Lerp((double)returnBall.sy, (double)returnBall.ey, t) - sin(t * 3.1415926535) * 6.0;

            DrawBallTrail(g, (int)x, (int)y, C(FOREGROUND_GREEN, true));
            DrawVolleyBall(g, (int)x, (int)y, C(FOREGROUND_GREEN, true));
        }
    }

    void DrawEffects()
    {
        for (const auto& fx : effects)
        {
            if (!fx.active) continue;

            if (fx.kind == 1)
                DrawReceiveFx(g, fx.x, fx.y, fx.strong);
            else if (fx.kind == 2)
                DrawMissFx(g, fx.x / 2, fx.y);
        }
    }

    void DrawJudgeBanner(double now)
    {
        if (now <= judgeBannerEndTime && !judgeBanner.empty())
            g.Text(50, 4, L"[ " + judgeBanner + L" ]", C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
    }

    void Draw(double now)
    {
        g.Clear();

        DrawBackgroundCity(g, now);
        DrawEnemy(now);
        DrawPlayer(now);
        DrawReceiveZone(g, receiveX, receiveY);
        DrawBalls(now);
        DrawEffects();
        DrawJudgeBanner(now);
        DrawHud(g, player, GetNextBallType(now), GetNextBallRemain(now));

        g.Present();
    }

    void DrawResult()
    {
        int perfect = 0, good = 0, miss = 0;
        for (const auto& e : chart)
        {
            if (e.result == JudgeType::Perfect) perfect++;
            else if (e.result == JudgeType::Good) good++;
            else if (e.result == JudgeType::Miss) miss++;
        }

        while (true)
        {
            g.Clear();

            for (int y = 0; y < VIRTUAL_H; ++y)
                for (int x = 0; x < VIRTUAL_W; ++x)
                    g.Pixel(x, y, C(FOREGROUND_BLUE));

            WORD text = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

            g.Text(44, 8, L"STAGE CLEAR", text);
            g.Text(38, 13, L"FINAL SCORE : " + to_wstring(player.score), text);
            g.Text(38, 15, L"MAX COMBO   : " + to_wstring(player.maxCombo), text);
            g.Text(38, 18, L"PERFECT     : " + to_wstring(perfect), text);
            g.Text(38, 19, L"GOOD        : " + to_wstring(good), text);
            g.Text(38, 20, L"MISS        : " + to_wstring(miss), text);
            g.Text(26, 26, L"PRESS ESC TO EXIT", text);

            g.Present();

            if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
                break;

            this_thread::sleep_for(chrono::milliseconds(16));
        }
    }
};

StageSummary RunVolleyStage()
{
    VolleyballReceiveStage stage;
    stage.Run();

    StageSummary out;
    out.stageName = L"Volley";
    out.result = stage.IsGameOver() ? StageResultType::GameOver : StageResultType::Clear;
    out.score = stage.GetScore();
    out.maxCombo = stage.GetMaxCombo();
    out.perfect = stage.GetPerfectCount();
    out.good = stage.GetGoodCount();
    out.miss = stage.GetMissCount();
    return out;
}
}