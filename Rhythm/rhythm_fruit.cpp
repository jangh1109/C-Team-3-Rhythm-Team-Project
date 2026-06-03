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

namespace FruitStage{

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
// 음악 + 시간 
// ============================================================
LARGE_INTEGER freq, start;

void InitTimer()
{
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
}

double GetTime()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - start.QuadPart) / freq.QuadPart;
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

int ArcY(int startY, int peakY, int endY, double t)
{
    double u = 1.0 - t;
    double y = u * u * startY + 2.0 * u * t * peakY + t * t * endY;
    return (int)round(y);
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

// ============================================================
// 게임 타입
// ============================================================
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
    AutoMove,
    Ready,
    SwingHigh,
    SwingMid,
    Recover,
    Fail
};

enum class SlashType
{
    High,
    Mid
};

struct FruitThrowEvent
{
    double spawnTime = 0.0;
    double targetTime = 0.0;

    int fruitType = 0;
    int spotIndex = 0;

    int startX = 0;
    int startY = 0;
    int peakY = 0;
    int endX = 0;
    int endY = 0;

    bool resolved = false;
    bool hitGround = false;
    JudgeType result = JudgeType::None;
};

struct FruitPos
{
    bool visible = false;
    int x = 0;
    int y = 0;
};

struct FruitHalf
{
    bool active = false;
    int fruitType = 0;
    bool isLeft = true;

    double x = 0.0;
    double y = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double gravity = 0.0;
};

struct Effect
{
    bool active = false;
    double endTime = 0.0;
    int kind = 0;
    int x = 0;
    int y = 0;
    SlashType slashType = SlashType::Mid;
};

struct Player
{
    int x = 18;
    int y = 38;
    int targetX = 18;
    int homeX = 18;
    int moveSpeed = 7; /* int moveSpeed = 3;  // 약간 빠르게
                          int moveSpeed = 4;  // 꽤 빠르게
                          int moveSpeed = 5;  // 많이 빠르게*/

    bool holdReady = false;

    PlayerState state = PlayerState::Idle;
    double stateEndTime = 0.0;
    double lastInputTime = -1000.0;

    int combo = 0;
    int maxCombo = 0;
    int score = 0;

    void MoveStep()
    {
        if (x < targetX) x = min(x + moveSpeed, targetX);
        else if (x > targetX) x = max(x - moveSpeed, targetX);
    }

    bool ReachedTarget() const
    {
        return x == targetX;
    }

    void SetState(PlayerState s, double now, double duration = 0.0)
    {
        state = s;
        stateEndTime = now + duration;
    }
};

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

// ============================================================
// 위치 / 참격 판정
// ============================================================
FruitPos GetFruitPosition(const FruitThrowEvent& e, double now)
{
    FruitPos p;
    if (e.resolved) return p;
    if (now < e.spawnTime) return p;

    double t = (now - e.spawnTime) / (e.targetTime - e.spawnTime);
    p.visible = true;

    if (t <= 1.0)
    {
        t = Clamp(t, 0.0, 1.0);
        p.x = (int)round(Lerp((double)e.startX, (double)e.endX, t));
        p.y = ArcY(e.startY, e.peakY, e.endY, t);
    }
    else
    {
        double fallT = t - 1.0;
        p.x = e.endX;
        p.y = e.endY + (int)round(fallT * 18.0 + fallT * fallT * 20.0);
    }

    return p;
}



bool IsFruitHitBySlash(const Player& p, SlashType st, const FruitPos& fp)
{
    // 과일 중심/크기
    int fruitLeft = fp.x;
    int fruitRight = fp.x + 6;
    int fruitTop = fp.y;
    int fruitBottom = fp.y + 9;

    // 칼/참격의 가로 기준점
    int slashCenterX = p.x + 18;

    

    // 가로 범위는 참격 타입별로 조금 다르게
    int rangeX = (st == SlashType::High) ? 26 : 28;

    int slashLeft = slashCenterX - rangeX;
    int slashRight = slashCenterX + rangeX;

    // 세로 범위를 캐릭터 키 전체로 사용
    // 필요하면 수치 조금 조절 가능
    int charTop = p.y;
    int charBottom = p.y + 20;

    // AABB 겹침 판정
    bool overlapX = !(fruitRight < slashLeft || fruitLeft > slashRight);
    bool overlapY = !(fruitBottom < charTop || fruitTop > charBottom);

    return overlapX && overlapY;
}

// ============================================================
// 배경 / 과일
// ============================================================
// ============================================================
// 배경 확장판 : 밤하늘 + 구름섬 + 먼 건물 + 달 뒤 구름
// ============================================================

void DrawSkyGradient(HalfBlockConsoleBuffer& g)
{
    for (int y = 0; y < 56; ++y)
    {
        float t = (float)y / 55.0f;
        WORD color = 0;

        if (t < 0.18f)
        {
            // 가장 위: 진한 밤하늘
            color = C(FOREGROUND_BLUE);
        }
        else if (t < 0.45f)
        {
            // 중간 위: 조금 밝은 파랑
            color = C(FOREGROUND_BLUE, true);
        }
        else if (t < 0.72f)
        {
            // 중간 아래: 청록 기운
            color = C(FOREGROUND_BLUE | FOREGROUND_GREEN);
        }
        else
        {
            // 지평선 근처: 조금 더 밝은 하늘
            color = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);
        }

        for (int x = 0; x < VIRTUAL_W; ++x)
            g.Pixel(x, y, color);
    }
}

void DrawStars(HalfBlockConsoleBuffer& g, double now)
{
    WORD starA = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD starB = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    for (int i = 0; i < 70; ++i)
    {
        int x = (i * 17 + 13) % VIRTUAL_W;
        int y = (i * 11 + 3) % 22;

        if (((int)(now * 3.5) + i) % 2 == 0)
            g.Pixel(x, y, starA);
        else if (i % 3 == 0)
            g.Pixel(x, y, starB);
    }
}

void DrawMoon(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD moon = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD moonSoft = C(FOREGROUND_RED | FOREGROUND_GREEN);

    // 중심부
    g.Rect(x + 2, y + 0, 6, 8, moon);
    g.Rect(x + 0, y + 2, 10, 4, moon);

    // 가장자리 살짝 부드럽게
    g.Rect(x + 3, y - 1, 4, 1, moonSoft);
    g.Rect(x + 3, y + 8, 4, 1, moonSoft);
    g.Rect(x - 1, y + 3, 1, 2, moonSoft);
    g.Rect(x + 10, y + 3, 1, 2, moonSoft);
}

void DrawCloudBlob(HalfBlockConsoleBuffer& g, int x, int y, WORD color)
{
    g.Rect(x + 2, y + 0, 8, 2, color);
    g.Rect(x + 0, y + 2, 12, 3, color);
    g.Rect(x + 3, y - 2, 5, 2, color);
    g.Rect(x + 4, y + 5, 4, 1, color);
}

void DrawCloud(HalfBlockConsoleBuffer& g, int x, int y, int w, WORD color)
{
    // 덩어리 여러 개를 겹쳐서 길쭉한 구름 느낌
    for (int i = 0; i < w; i += 8)
    {
        int yy = y + ((i / 8) % 2 == 0 ? 0 : -1);
        DrawCloudBlob(g, x + i, yy, color);
    }
}

void DrawMoonCloudLayer(HalfBlockConsoleBuffer& g, double now)
{
    WORD cloudFront = C(FOREGROUND_BLUE | FOREGROUND_GREEN);
    WORD cloudSoft = C(FOREGROUND_BLUE, true);

    // 달 뒤를 천천히 지나가는 얇은 구름
    int move1 = (int)(now * 3.0) % 80;
    int move2 = (int)(now * 2.0) % 90;

    DrawCloud(g, 86 - move1, 8, 20, cloudSoft);
    DrawCloud(g, 104 - move2, 11, 16, cloudFront);

    // 화면 밖으로 완전히 나가도 반복되게 하나 더
    DrawCloud(g, 166 - move1, 8, 20, cloudSoft);
    DrawCloud(g, 194 - move2, 11, 16, cloudFront);
}

void DrawFloatingIsland(HalfBlockConsoleBuffer& g, int cx, int cy, int w, int h)
{
    WORD cloudTop = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);
    WORD cloudMid = C(FOREGROUND_BLUE | FOREGROUND_GREEN);
    WORD cloudDark = C(FOREGROUND_BLUE);

    // 섬의 윗부분 (구름층)
    g.Rect(cx - w / 2 + 2, cy - 2, w - 4, 3, cloudTop);
    g.Rect(cx - w / 2, cy + 1, w, 3, cloudMid);
    g.Rect(cx - w / 2 + 4, cy - 4, w - 8, 2, cloudTop);

    // 아래쪽 덩어리
    g.Rect(cx - w / 2 + 3, cy + 4, w - 6, 2, cloudMid);
    g.Rect(cx - w / 2 + 6, cy + 6, w - 12, 2, cloudDark);

    // 섬 아래 꼬리처럼 살짝
    g.Rect(cx - 2, cy + 8, 4, h, cloudDark);
}

void DrawBuildingSilhouette(HalfBlockConsoleBuffer& g, int baseX, int baseY, int height, int width)
{
    WORD b1 = C(FOREGROUND_BLUE);
    WORD b2 = C(FOREGROUND_BLUE | FOREGROUND_GREEN);

    g.Rect(baseX, baseY - height, width, height, b1);

    // 창문 대신 아주 약한 포인트만
    for (int y = baseY - height + 2; y < baseY - 2; y += 3)
    {
        for (int x = baseX + 1; x < baseX + width - 1; x += 3)
        {
            if (((x + y) % 2) == 0)
                g.Pixel(x, y, b2);
        }
    }
}

void DrawIslandCity(HalfBlockConsoleBuffer& g, int cx, int cy)
{
    DrawFloatingIsland(g, cx, cy, 26, 3);

    // 건물 실루엣
    DrawBuildingSilhouette(g, cx - 8, cy - 2, 8, 3);
    DrawBuildingSilhouette(g, cx - 3, cy - 2, 12, 4);
    DrawBuildingSilhouette(g, cx + 3, cy - 2, 6, 3);

    // 중앙 탑
    WORD top = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);
    g.Rect(cx - 1, cy - 16, 2, 2, top);
    g.Rect(cx + 0, cy - 18, 1, 2, top);
}

void DrawFarMist(HalfBlockConsoleBuffer& g, double now)
{
    WORD mist = C(FOREGROUND_BLUE | FOREGROUND_GREEN);

    int drift1 = (int)(now * 1.5) % 50;
    int drift2 = (int)(now * 1.0) % 60;

    DrawCloud(g, 10 - drift1, 34, 18, mist);
    DrawCloud(g, 55 - drift2, 31, 22, mist);
    DrawCloud(g, 105 - drift1, 35, 18, mist);

    // 반복용
    DrawCloud(g, 130 - drift2, 31, 22, mist);
}

void DrawGround(HalfBlockConsoleBuffer& g)
{
    WORD line1 = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD line2 = C(FOREGROUND_RED | FOREGROUND_GREEN);
    WORD dark = 0;

    for (int y = 56; y < VIRTUAL_H; ++y)
    {
        for (int x = 0; x < VIRTUAL_W; ++x)
        {
            g.Pixel(x, y, dark);

            if (y == 56) g.Pixel(x, y, line1);
            if (y == 57 && x % 2 == 0) g.Pixel(x, y, line2);
            if (y == 63 && x % 3 == 0) g.Pixel(x, y, line2);
            if (y == 68 && x % 4 == 0) g.Pixel(x, y, line2);
        }
    }
}

void DrawBackground(HalfBlockConsoleBuffer& g, double now)
{
    DrawSkyGradient(g);
    DrawStars(g, now);

    // 먼 구름섬 + 도시 실루엣
    DrawIslandCity(g, 30, 24);
    DrawIslandCity(g, 67, 18);
    DrawIslandCity(g, 98, 26);

    // 달
    DrawMoon(g, 93, 4);

    // 달 뒤로 지나가는 구름
    DrawMoonCloudLayer(g, now);

    // 화면 중하단 안개/구름층
    DrawFarMist(g, now);

    // 바닥
    DrawGround(g);

    // 텍스트
    g.Text(42, 2, L"MOONLIT DOJO", C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
    g.Text(86, 7, L"THROWN FRUIT", C(FOREGROUND_BLUE | FOREGROUND_GREEN, true));
}

void DrawSpawnMarkers(HalfBlockConsoleBuffer& g)
{
    WORD mark = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);
    g.Text(56, 25, L"1", mark);
    g.Text(70, 18, L"2", mark);
    g.Text(84, 13, L"3", mark);
}

void DrawFruit(HalfBlockConsoleBuffer& g, int x, int y, int type)
{
    if (type == 0)
    {
        WORD red = C(FOREGROUND_RED, true);
        WORD green = C(FOREGROUND_GREEN, true);
        g.Rect(x + 1, y + 1, 4, 3, red);
        g.Rect(x + 0, y + 3, 6, 4, red);
        g.Rect(x + 1, y + 7, 4, 2, red);
        g.Rect(x + 2, y + 0, 1, 1, green);
    }
    else if (type == 1)
    {
        WORD yellow = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
        WORD green = C(FOREGROUND_GREEN, true);
        g.Rect(x + 0, y + 3, 6, 2, yellow);
        g.Rect(x + 1, y + 5, 5, 2, yellow);
        g.Rect(x + 3, y + 7, 2, 1, yellow);
        g.Rect(x + 0, y + 1, 1, 1, green);
    }
    else
    {
        WORD green = C(FOREGROUND_GREEN, true);
        WORD dark = C(FOREGROUND_GREEN);
        g.Rect(x + 1, y + 1, 4, 2, green);
        g.Rect(x + 0, y + 3, 6, 4, green);
        g.Rect(x + 1, y + 7, 4, 2, green);
        g.Rect(x + 2, y + 4, 2, 2, dark);
    }
}

void DrawFruitHalf(HalfBlockConsoleBuffer& g, int x, int y, int type, bool isLeft)
{
    if (type == 0)
    {
        WORD red = C(FOREGROUND_RED, true);
        WORD green = C(FOREGROUND_GREEN, true);

        if (isLeft)
        {
            g.Rect(x + 0, y + 2, 3, 4, red);
            g.Rect(x + 1, y + 1, 2, 1, red);
            g.Rect(x + 1, y + 0, 1, 1, green);
        }
        else
        {
            g.Rect(x + 0, y + 2, 3, 4, red);
            g.Rect(x + 0, y + 1, 2, 1, red);
            g.Rect(x + 1, y + 0, 1, 1, green);
        }
    }
    else if (type == 1)
    {
        WORD yellow = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

        if (isLeft)
        {
            g.Rect(x + 0, y + 2, 3, 2, yellow);
            g.Rect(x + 1, y + 4, 2, 1, yellow);
        }
        else
        {
            g.Rect(x + 0, y + 2, 3, 2, yellow);
            g.Rect(x + 0, y + 4, 2, 1, yellow);
        }
    }
    else
    {
        WORD green = C(FOREGROUND_GREEN, true);
        WORD dark = C(FOREGROUND_GREEN);
        g.Rect(x + 0, y + 1, 3, 4, green);
        g.Rect(x + 1, y + 2, 1, 1, dark);
    }
}

// ============================================================
// 사무라이 캐릭터 + 이펙트
// ============================================================
void DrawSpeedTrail(HalfBlockConsoleBuffer& g, const Player& p)
{
    if (p.state != PlayerState::AutoMove) return;

    WORD col = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    for (int i = 1; i <= 6; ++i)
    {
        g.Text(p.x - i * 2, p.y / 2 + 1, L".", col);
        g.Text(p.x - i * 2, p.y / 2 + 2, L".", col);
    }
}

void DrawRunDust(HalfBlockConsoleBuffer& g, const Player& p)
{
    if (p.state != PlayerState::AutoMove) return;

    WORD col = C(FOREGROUND_RED | FOREGROUND_GREEN);

    g.Text(p.x + 2, p.y / 2 + 10, L".", col);
    g.Text(p.x + 4, p.y / 2 + 10, L".", col);
}

void DrawKatanaSlash(HalfBlockConsoleBuffer& g, const Player& p, SlashType st)
{
    WORD blade = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD guard = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

    int baseX = p.x + 12;
    int baseY = p.y + 10;

    g.Rect(baseX - 2, baseY, 3, 1, guard);

    if (st == SlashType::High)
    {
        g.Line(baseX, baseY, baseX + 8, baseY - 8, blade);
        g.Line(baseX, baseY + 1, baseX + 8, baseY - 7, blade);
    }
    else 
    {
        g.Rect(baseX, baseY, 12, 2, blade);
    }
   
}

void DrawKatanaForwardFromRear(HalfBlockConsoleBuffer& g, int x, int y, SlashType st)
{
    WORD blade = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD guard = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD handle = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    // 손잡이 / 코등이 : 몸 옆-뒤쪽에서 시작
    g.Rect(x + 8, y + 10, 3, 1, guard);
    g.Rect(x + 6, y + 10, 2, 1, handle);

    if (st == SlashType::High)
    {
        // 뒤쪽 시작점이 보이도록 짧은 후방선
        g.Line(x + 6, y + 10, x + 2, y + 14, blade);

        // 실제 전방 참격
        g.Line(x + 10, y + 10, x + 20, y + 3, blade);
        g.Line(x + 11, y + 10, x + 21, y + 3, blade);
    }
    else 
    {
        g.Line(x + 6, y + 10, x + 1, y + 10, blade);

        g.Line(x + 10, y + 10, x + 24, y + 10, blade);
        g.Line(x + 10, y + 11, x + 24, y + 11, blade);
    }
    
}

void DrawCurvedSlashBand(HalfBlockConsoleBuffer& g, int cx, int cy, int radius, int yScale, WORD fx)
{
    // 몸 뒤쪽에서 시작해서 전방으로 크게 휘어 나가는 참격 궤도
    for (int deg = 135; deg >= -25; deg -= 4)
    {
        double rad = deg * 3.14159265358979323846 / 180.0;
        int x = cx + (int)round(cos(rad) * radius);
        int y = cy + (int)round(sin(rad) * yScale);
        g.Pixel(x, y, fx);
    }
}

void DrawBigCurvedSlashArc(HalfBlockConsoleBuffer& g, int cx, int cy, SlashType st)
{
    WORD fx1 = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD fx2 = C(FOREGROUND_BLUE | FOREGROUND_GREEN, true);

    if (st == SlashType::High)
    {
        DrawCurvedSlashBand(g, cx + 1, cy + 16, 14, 18, fx1);
        DrawCurvedSlashBand(g, cx + 3, cy + 16, 18, 22, fx2);
        DrawCurvedSlashBand(g, cx + 5, cy + 16, 22, 26, fx1);
    }
    else 
    {
        DrawCurvedSlashBand(g, cx + 3, cy + 13, 14, 16, fx1);
        DrawCurvedSlashBand(g, cx + 5, cy + 13, 18, 20, fx2);
        DrawCurvedSlashBand(g, cx + 7, cy + 13, 22, 24, fx1);
    }
    
}





void DrawSamuraiTopknot(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD hair = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    g.Rect(x + 4, y + 0, 5, 1, hair);
    g.Rect(x + 7, y - 1, 2, 1, hair);
    g.Rect(x + 8, y - 2, 2, 1, hair);
}

void DrawPlayerIdlePose(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD robe = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD blade = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD guard = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD sheath = C(FOREGROUND_BLUE);

    DrawSamuraiTopknot(g, x, y);
    g.Rect(x + 5, y + 1, 4, 3, skin);
    g.Rect(x + 4, y + 5, 6, 6, robe);
    g.Rect(x + 2, y + 6, 2, 4, robe);
    g.Rect(x + 10, y + 6, 2, 4, robe);
    g.Rect(x + 5, y + 11, 4, 1, dark);
    g.Rect(x + 4, y + 12, 3, 8, dark);
    g.Rect(x + 7, y + 12, 3, 8, dark);

    g.Rect(x + 11, y + 8, 1, 8, sheath);
    g.Rect(x + 11, y + 5, 1, 3, blade);
    g.Rect(x + 10, y + 8, 3, 1, guard);
}

void DrawPlayerRunPoseA(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD robe = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD blade = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD guard = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD sheath = C(FOREGROUND_BLUE);

    DrawSamuraiTopknot(g, x + 1, y);
    g.Rect(x + 6, y + 1, 4, 3, skin);
    g.Rect(x + 5, y + 5, 6, 6, robe);
    g.Rect(x + 3, y + 6, 2, 3, robe);
    g.Rect(x + 10, y + 7, 2, 3, robe);
    g.Rect(x + 5, y + 12, 2, 8, dark);
    g.Rect(x + 8, y + 11, 2, 8, dark);

    g.Rect(x + 11, y + 8, 1, 8, sheath);
    g.Rect(x + 11, y + 5, 1, 3, blade);
    g.Rect(x + 10, y + 8, 3, 1, guard);
}

void DrawPlayerRunPoseB(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD robe = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD blade = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD guard = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD sheath = C(FOREGROUND_BLUE);

    DrawSamuraiTopknot(g, x + 1, y);
    g.Rect(x + 6, y + 1, 4, 3, skin);
    g.Rect(x + 5, y + 5, 6, 6, robe);
    g.Rect(x + 3, y + 7, 2, 3, robe);
    g.Rect(x + 10, y + 6, 2, 3, robe);
    g.Rect(x + 6, y + 11, 2, 8, dark);
    g.Rect(x + 9, y + 12, 2, 8, dark);

    g.Rect(x + 11, y + 8, 1, 8, sheath);
    g.Rect(x + 11, y + 5, 1, 3, blade);
    g.Rect(x + 10, y + 8, 3, 1, guard);
}

void DrawPlayerReadyPose(HalfBlockConsoleBuffer& g, int x, int y)
{
    WORD robe = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    WORD blade = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD guard = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

    DrawSamuraiTopknot(g, x + 1, y);
    g.Rect(x + 6, y + 1, 4, 3, skin);
    g.Rect(x + 5, y + 5, 6, 6, robe);
    g.Rect(x + 3, y + 6, 2, 3, robe);
    g.Rect(x + 10, y + 5, 2, 3, robe);
    g.Rect(x + 6, y + 12, 2, 8, dark);
    g.Rect(x + 9, y + 12, 2, 8, dark);

    g.Rect(x + 11, y + 4, 1, 6, blade);
    g.Rect(x + 10, y + 10, 3, 1, guard);
}

void DrawPlayerSwingPose(HalfBlockConsoleBuffer& g, const Player& p, SlashType st)
{
    WORD robe = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD skin = C(FOREGROUND_RED | FOREGROUND_GREEN, true);
    WORD dark = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    int x = p.x;
    int y = p.y;

    // 상투
    DrawSamuraiTopknot(g, x + 1, y);

    // 머리
    g.Rect(x + 6, y + 2, 4, 3, skin);

    // 상체를 약간 앞으로 숙인 느낌
    g.Rect(x + 7, y + 6, 5, 6, robe);

    // 뒤쪽 어깨/팔
    g.Rect(x + 5, y + 8, 2, 3, robe);

    // 앞쪽 팔 : 참격 높이에 따라 위치 차이
    if (st == SlashType::High)
        g.Rect(x + 11, y + 5, 2, 3, robe);
    else 
        g.Rect(x + 11, y + 8, 2, 3, robe);
    

    // 몸통 아래
    g.Rect(x + 8, y + 12, 3, 2, robe);

    // 앞발을 내딛는 자세
    g.Rect(x + 8, y + 14, 2, 7, dark);    // 뒷다리
    g.Rect(x + 12, y + 13, 2, 8, dark);   // 앞다리

    // 칼을 몸 뒤/옆에서 시작해 전방으로 베는 형태
    DrawKatanaForwardFromRear(g, x + 1, y + 1, st);
}

void DrawSlashArc(HalfBlockConsoleBuffer& g, int cx, int cy, SlashType st)
{
    DrawBigCurvedSlashArc(g, cx, cy, st);
}

void DrawPlayer(HalfBlockConsoleBuffer& g, const Player& p, double now)
{
    if (p.state == PlayerState::AutoMove)
    {
        if (((int)(now * 10) % 2) == 0)
            DrawPlayerRunPoseA(g, p.x, p.y);
        else
            DrawPlayerRunPoseB(g, p.x, p.y);
    }
    else if (p.state == PlayerState::SwingHigh)
    {
        DrawPlayerSwingPose(g, p, SlashType::High);
        DrawSlashArc(g, p.x + 8, p.y - 2, SlashType::High);
    }
    else if (p.state == PlayerState::SwingMid)
    {
        DrawPlayerSwingPose(g, p, SlashType::Mid);
        DrawSlashArc(g, p.x + 8, p.y - 2, SlashType::Mid);
    }

    else if (p.state == PlayerState::Ready)
    {
        DrawPlayerReadyPose(g, p.x, p.y);
    }
    else
    {
        DrawPlayerIdlePose(g, p.x, p.y);
    }

    g.Text(4, 32, L"Dash", C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true));
    for (int i = 10; i < p.x; i += 2)
    {
        g.Pixel(i, 64, C(FOREGROUND_GREEN | FOREGROUND_BLUE, true));
        g.Pixel(i, 65, C(FOREGROUND_GREEN | FOREGROUND_BLUE, true));
    }
}

void DrawSlashFx(HalfBlockConsoleBuffer& g, const Player& p, SlashType st, bool strong)
{
    WORD fx = strong
        ? C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true)
        : C(FOREGROUND_RED | FOREGROUND_GREEN, true);

    int cx = p.x + 18;
    int y = (st == SlashType::High) ? (p.y + 4) : (p.y + 8);

    

    for (int dx = -10; dx <= 10; ++dx)
        g.Pixel(cx + dx, y, fx);

    for (int dx = -8; dx <= 8; ++dx)
        g.Pixel(cx + dx, y - 1, fx);

    for (int dx = -8; dx <= 8; ++dx)
        g.Pixel(cx + dx, y + 1, fx);

    if (strong)
    {
        for (int dx = -6; dx <= 6; ++dx)
            g.Pixel(cx + dx, y - 2, fx);
        for (int dx = -6; dx <= 6; ++dx)
            g.Pixel(cx + dx, y + 2, fx);
    }
}

void DrawMissFx(HalfBlockConsoleBuffer& g, int x, int y)
{
    g.Text(x, y, L"MISS", C(FOREGROUND_RED, true));
}

void DrawHud(HalfBlockConsoleBuffer& g, const Player& p, double now)
{
    WORD text = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    WORD pulse = ((int)(now * 4) % 2 == 0)
        ? C(FOREGROUND_GREEN, true)
        : C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);

    g.Text(3, 1, L"FRUIT SLASH / GROUND MISS FIX", text);
    g.Text(3, 3, L"HOLD SPACE: READY", text);
    g.Text(3, 4, L"PRESS 1/2/3 : SLASH TARGET", text);
    g.Text(3, 5, L"ESC  : QUIT", text);
    g.Text(3, 6, L"SCORE : " + to_wstring(p.score), text);
    g.Text(3, 7, L"COMBO : " + to_wstring(p.combo), text);
    g.Text(3, 8, L"MAX   : " + to_wstring(p.maxCombo), text);
    g.Text(3, 10, L"RHYTHM", pulse);
}

void DrawJudgeBanner(HalfBlockConsoleBuffer& g, const wstring& s)
{
    if (s.empty()) return;
    WORD attr = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
    int x = (SCREEN_W - (int)s.size() - 4) / 2;
    g.Text(x, 33, L"[ " + s + L" ]", attr);
}

// ============================================================
// 스테이지
// ============================================================
class FruitSlashStage
{
public:
    int FindActiveFruitBySpot(int spot, double now) const
    {
        int best = -1;
        double bestDiff = 1e18;

        for (int i = 0; i < (int)chart.size(); ++i)
        {
            const auto& e = chart[i];
            if (e.resolved) continue;
            if (e.spotIndex != spot) continue;



            double diff = fabs(e.targetTime - now);
            if (diff < bestDiff)
            {
                bestDiff = diff;
                best = i;
            }
        }

        return best;
    }
    void Run()
    {
        SetupConsole();
        BuildChart();

        // 첫 화면을 먼저 보여줘서 콘솔 초기 렌더 지연을 미리 소모
        Draw(0.0);

        const int readyDelayMs = 720;
        this_thread::sleep_for(std::chrono::milliseconds(readyDelayMs));

        // 콘솔/차트 준비가 끝난 뒤 음악 시작
        PlaySound(TEXT("Strawberry_Arcade.wav"), NULL, SND_FILENAME | SND_ASYNC);

        auto start = Clock::now();

        // 필요하면 0.00 ~ 0.12 사이로 미세 보정
        const double musicOffset = 0.0;

        bool running = true;

        while (running)
        {
            double now = NowSec(start) - musicOffset;

            HandleInput(now);
            Update(now);
            Draw(now);

            if (gameOver)
                running = false;

            if (AllFinished() && now > lastEventTime + 3.0 && !AnyActiveHalves())
                running = false;

            this_thread::sleep_for(std::chrono::milliseconds(16));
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
    vector<FruitThrowEvent> chart;
    vector<FruitHalf> fruitHalves;
    vector<Effect> effects;

    int currentTargetFruit = -1;

    int queuedSpot = -1;
    int queuedFruitIndex = -1;
    SlashType queuedSlash = SlashType::Mid;

    SlashType pendingSlash = SlashType::Mid;

    wstring judgeBanner;
    double judgeBannerEndTime = 0.0;
    double lastEventTime = 0.0;

    int missCount = 0;
    const int maxMiss = 6;
    bool gameOver = false;

    bool prevSpaceDown = false;
    bool prevKey1Down = false;
    bool prevKey2Down = false;
    bool prevKey3Down = false;

    //아래의 파라미터로 과일과 캐릭터 위치 조정
    const int landingX[3] = { 56, 80, 104 };
    const int landingY[3] = { 40, 31, 24 };
    const int standX[3] = { 38, 62, 86 };
    const int groundY = 56;

private:

    bool IsBusyState() const
    {
        return player.state == PlayerState::AutoMove ||
            player.state == PlayerState::SwingHigh ||
            player.state == PlayerState::SwingMid ||
            player.state == PlayerState::Recover;
    }

    void CommitSpotInput(int spot, double now)
    {
        int idx = FindActiveFruitBySpot(spot, now);

        // 해당 위치 과일이 없으면 무시
        if (idx < 0)
            return;

        currentTargetFruit = idx;
        player.targetX = standX[spot];
        pendingSlash = (spot == 2) ? SlashType::High : SlashType::Mid;
        player.lastInputTime = now;

        player.SetState(PlayerState::AutoMove, now);
    }

    void QueueSpotInput(int spot, double now)
    {
        int idx = FindActiveFruitBySpot(spot, now);

        // 해당 위치 과일이 없으면 큐잉 안 함
        if (idx < 0)
            return;

        queuedSpot = spot;
        queuedFruitIndex = idx;
        queuedSlash = (spot == 2) ? SlashType::High : SlashType::Mid;
    }

    void BuildChart()
    {
        chart.clear();

        // Strawberry Arcade에서 "강한 편인 비트"만 뽑은 시각
        // 1개짜리 비트, 연속 2개, 연속 3개를 그대로 나눈다.
        vector<vector<double>> beatGroups = {
            {0.84},
            {1.59},

            {3.09},
            {3.84},

            {4.59},
            {5.34},

            {6.10},
            {6.84},

            {7.58},
            {8.35},

            // 연속 강비트 3개
            {9.83, 10.21, 10.58},

            // 단발
            {11.15},
            {12.27},

            // 연속 강비트 2개
            {13.40, 13.77},

            // 단발
            {14.14},

            // 연속 강비트 2개
            {16.76, 17.15},

            // 연속 강비트 3개
            {17.52, 17.89, 18.27},

            // 마무리 단발
            {19.02},
            {19.77},
            {20.14}
        };

        // 각 묶음에서 위치만 정함
        // 강비트 1개면 1번
        // 강비트 2개면 1->2
        // 강비트 3개면 1->2->3
        vector<vector<int>> volleys = {
            {0},
            {0},

            {0},
            {0},

            {0},
            {0},

            {0},
            {0},

            {0},
            {0},

            {0,1,2},

            {0},
            {0},
             
            {0,1},

            {0},

            {0,1},

            {0,1,2},

            {0},
            {0},
            {0}
        };

        const double flightTime = 0.86;
        const double globalDelay = 0.72;
        int fruitCounter = 0;

        for (int v = 0; v < (int)beatGroups.size(); ++v)
        {
            const auto& times = beatGroups[v];
            const auto& volley = volleys[v];

            int n = min((int)times.size(), (int)volley.size());

            for (int i = 0; i < n; ++i)
            {
                int spot = volley[i];
                double target = times[i] + globalDelay;

                FruitThrowEvent e;
                e.targetTime = target;
                e.spawnTime = target - flightTime;
                e.fruitType = fruitCounter % 3;
                e.spotIndex = spot;

                e.startX = 110 + (i % 2) * 3;
                e.startY = 42 - spot * 4;
                e.peakY = 10 + spot * 5;
                e.endX = landingX[spot];
                e.endY = landingY[spot];

                chart.push_back(e);
                fruitCounter++;
            }
        }

        if (!chart.empty())
            lastEventTime = chart.back().targetTime;
    }

    bool AllFinished() const
    {
        for (const auto& e : chart)
            if (!e.resolved) return false;
        return true;
    }

    bool AnyActiveHalves() const
    {
        for (const auto& h : fruitHalves)
            if (h.active) return true;
        return false;
    }

    vector<int> GetActiveFruitIndices(double now) const
    {
        vector<int> idx;
        for (int i = 0; i < (int)chart.size(); ++i)
        {
            if (chart[i].resolved) continue;
            FruitPos fp = GetFruitPosition(chart[i], now);
            if (fp.visible) idx.push_back(i);
        }
        return idx;
    }


    void HandleInput(double now)
    {
        bool spaceDown = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
        bool key1Down = (GetAsyncKeyState('1') & 0x8000) != 0;
        bool key2Down = (GetAsyncKeyState('2') & 0x8000) != 0;
        bool key3Down = (GetAsyncKeyState('3') & 0x8000) != 0;
        bool escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;

        if (escDown)
            ExitProcess(0);

        player.holdReady = spaceDown;

        if (spaceDown)
        {
            if (!IsBusyState())
            {
                player.SetState(PlayerState::Ready, now);
            }
        }
        else
        {
            if (player.state == PlayerState::Ready)
                player.SetState(PlayerState::Idle, now);

            // 스페이스를 떼면 예약 입력도 비움
            queuedSpot = -1;
            queuedFruitIndex = -1;
        }

        bool key1Pressed = key1Down && !prevKey1Down;
        bool key2Pressed = key2Down && !prevKey2Down;
        bool key3Pressed = key3Down && !prevKey3Down;

        int spot = -1;
        if (key1Pressed) spot = 0;
        else if (key2Pressed) spot = 1;
        else if (key3Pressed) spot = 2;

        // 스페이스를 누르고 있는 동안만 숫자 입력 허용
        if (player.holdReady && spot != -1)
        {
            if (IsBusyState())
            {
                // 지금 행동 중이면 다음 입력을 큐에 저장
                QueueSpotInput(spot, now);
            }
            else
            {
                // 지금 바로 실행 가능하면 즉시 출발
                CommitSpotInput(spot, now);
            }
        }

        prevSpaceDown = spaceDown;
        prevKey1Down = key1Down;
        prevKey2Down = key2Down;
        prevKey3Down = key3Down;
    }

    

    void TryAutoSlashHit(double now, SlashType st)
    {
        if (currentTargetFruit < 0 || currentTargetFruit >= (int)chart.size())
            return;

        FruitThrowEvent& e = chart[currentTargetFruit];
        if (e.resolved) return;

        FruitPos fp = GetFruitPosition(e, now);
        if (!fp.visible) return;

        // 참격 범위 안이 아니면 아직 못 벤 것
        if (!IsFruitHitBySlash(player, st, fp))
            return;

        double diff = fabs(now - e.targetTime);

        if (diff <= 0.15)
        {
            ResolveHit(e, fp, st, JudgeType::Perfect, now);
        }
        else if (diff <= 0.28)
        {
            ResolveHit(e, fp, st, JudgeType::Good, now);
        }
        else
        {
            // 여기서 Miss 처리하지 말 것
            // 그냥 헛벤 것으로 두고 과일은 계속 떨어지게 둔다
            return;
        }
    }

    void SpawnFruitHalves(const FruitThrowEvent& e, const FruitPos& fp, bool strong)
    {
        FruitHalf left;
        left.active = true;
        left.fruitType = e.fruitType;
        left.isLeft = true;
        left.x = fp.x + 1;
        left.y = fp.y + 1;
        left.vx = strong ? -2.4 : -1.8;
        left.vy = strong ? -3.2 : -2.4;
        left.gravity = 0.42;
        fruitHalves.push_back(left);

        FruitHalf right;
        right.active = true;
        right.fruitType = e.fruitType;
        right.isLeft = false;
        right.x = fp.x + 4;
        right.y = fp.y + 2;
        right.vx = strong ? 2.4 : 1.8;
        right.vy = strong ? -3.0 : -2.2;
        right.gravity = 0.42;
        fruitHalves.push_back(right);
    }

    void ResolveHit(FruitThrowEvent& e, const FruitPos& fp, SlashType st, JudgeType judge, double now)
    {
        e.resolved = true;
        e.result = judge;

        if (judge == JudgeType::Perfect || judge == JudgeType::Good)
        {
            bool strong = (judge == JudgeType::Perfect);

            player.combo++;
            player.maxCombo = max(player.maxCombo, player.combo);
            player.score += JudgeScore(judge);

            SpawnFruitHalves(e, fp, strong);
            effects.push_back({ true, now + 0.13, strong ? 1 : 2, fp.x, fp.y, st });
        }
        else
        {
            player.combo = 0;
            player.SetState(PlayerState::Fail, now, 0.18);
            effects.push_back({ true, now + 0.18, 5, fp.x + 2, fp.y + 1, st });
        }

        judgeBanner = JudgeToText(judge);
        judgeBannerEndTime = now + 0.40;
    }

    void UpdateAutoMove(double now)
    {
        if (player.state != PlayerState::AutoMove)
            return;

        // 타깃 과일이 없는 경우 = 원위치 복귀 이동
        if (currentTargetFruit < 0 || currentTargetFruit >= (int)chart.size())
        {
            player.MoveStep();

            if (player.ReachedTarget())
            {
                if (player.holdReady && queuedSpot != -1)
                {
                    currentTargetFruit = queuedFruitIndex;
                    player.targetX = standX[queuedSpot];
                    pendingSlash = queuedSlash;
                    player.lastInputTime = now;

                    queuedSpot = -1;
                    queuedFruitIndex = -1;
                }
                else
                {
                    player.SetState(PlayerState::Idle, now);
                }
            }

            return;
        }

        auto& e = chart[currentTargetFruit];
        if (e.resolved)
        {
            if (player.holdReady && queuedSpot != -1)
            {
                currentTargetFruit = queuedFruitIndex;
                player.targetX = standX[queuedSpot];
                pendingSlash = queuedSlash;
                player.lastInputTime = now;

                queuedSpot = -1;
                queuedFruitIndex = -1;
                return;
            }

            player.SetState(PlayerState::Idle, now);
            currentTargetFruit = -1;
            return;
        }

        int spot = e.spotIndex;
        player.targetX = standX[spot];

        player.MoveStep();

        FruitPos fp = GetFruitPosition(e, now);
        if (!fp.visible) return;

        int distToStand = abs(player.x - player.targetX);

        if (distToStand <= 2)
        {
            SlashType st = pendingSlash;

            if (st == SlashType::High)
                player.SetState(PlayerState::SwingHigh, now, 0.09);
            else
                player.SetState(PlayerState::SwingMid, now, 0.09);

            TryAutoSlashHit(now, st);
        }
    }

    void UpdateReturnHome(double now)
    {
        // 숫자 입력으로 출발한 액션 중이면 복귀 판단 안 함
        bool inAction =
            player.state == PlayerState::AutoMove ||
            player.state == PlayerState::SwingHigh ||
            player.state == PlayerState::SwingMid ||
            player.state == PlayerState::Recover;

        if (inAction) return;

        // 스페이스를 떼었으면 원위치로 복귀
        if (!player.holdReady)
        {
            player.targetX = player.homeX;

            if (!player.ReachedTarget())
            {
                player.SetState(PlayerState::AutoMove, now);
                currentTargetFruit = -1;
            }
        }
    }

    void UpdatePostAction(double now)
    {
        if ((player.state == PlayerState::SwingHigh ||
            player.state == PlayerState::SwingMid))
        {
            SlashType st = pendingSlash;
            TryAutoSlashHit(now, st);

            if (now >= player.stateEndTime)
            {
                player.SetState(PlayerState::Recover, now, 0.04);
            }
            return;
        }

        if ((player.state == PlayerState::Recover ||
            player.state == PlayerState::Fail ||
            player.state == PlayerState::Ready) &&
            now >= player.stateEndTime)
        {
            // 스페이스를 계속 누르고 있고, 예약 입력이 있으면 바로 다음 액션 연결
            if (player.holdReady && queuedSpot != -1)
            {
                currentTargetFruit = queuedFruitIndex;
                player.targetX = standX[queuedSpot];
                pendingSlash = queuedSlash;
                player.lastInputTime = now;

                queuedSpot = -1;
                queuedFruitIndex = -1;

                player.SetState(PlayerState::AutoMove, now);
            }
            else
            {
                player.SetState(PlayerState::Idle, now);
            }
        }
    }

    void UpdateFruitHalves()
    {
        for (auto& h : fruitHalves)
        {
            if (!h.active) continue;

            h.x += h.vx;
            h.y += h.vy;
            h.vy += h.gravity;

            if (h.x < -10 || h.x > VIRTUAL_W + 10 || h.y > VIRTUAL_H + 10)
                h.active = false;
        }
    }

    void UpdateMissedFruits(double now)
    {
        for (int i = 0; i < (int)chart.size(); ++i)
        {
            auto& e = chart[i];
            if (e.resolved) continue;

            FruitPos fp = GetFruitPosition(e, now);
            if (!fp.visible) continue;

            const int fruitHeight = 9; // DrawFruit 기준 대략 높이
            if (fp.y + fruitHeight >= groundY)
            {
                e.resolved = true;
                e.hitGround = true;
                e.result = JudgeType::Miss;

                player.combo = 0;
                player.SetState(PlayerState::Fail, now, 0.18);
                effects.push_back({ true, now + 0.18, 5, fp.x + 2, groundY - 2, SlashType::Mid });

                judgeBanner = L"MISS";
                judgeBannerEndTime = now + 0.40;

                missCount++;
                if (missCount >= maxMiss)
                    gameOver = true;

                if (currentTargetFruit == i)
                    currentTargetFruit = -1;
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

    void Update(double now)
    {
        UpdateAutoMove(now);
        UpdateFruitHalves();
        UpdateMissedFruits(now);
        UpdateEffects(now);
        UpdatePostAction(now);
        UpdateReturnHome(now);
    }



    void Draw(double now)
    {
        g.Clear();

        DrawBackground(g, now);
        DrawSpawnMarkers(g);
        DrawSpeedTrail(g, player);
        DrawRunDust(g, player);
        DrawPlayer(g, player, now);

        for (const auto& e : chart)
        {
            FruitPos fp = GetFruitPosition(e, now);
            if (!fp.visible) continue;

            if (fp.y < VIRTUAL_H - 8)
                DrawFruit(g, fp.x, fp.y, e.fruitType);
        }

        for (const auto& h : fruitHalves)
        {
            if (!h.active) continue;
            DrawFruitHalf(g, (int)round(h.x), (int)round(h.y), h.fruitType, h.isLeft);
        }

        for (const auto& fx : effects)
        {
            if (!fx.active) continue;
            if (fx.kind == 1) DrawSlashFx(g, player, fx.slashType, true);
            else if (fx.kind == 2) DrawSlashFx(g, player, fx.slashType, false);
            else if (fx.kind == 5) DrawMissFx(g, fx.x, fx.y);
        }

        DrawHud(g, player, now);

        if (now <= judgeBannerEndTime)
            DrawJudgeBanner(g, judgeBanner);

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
            g.Text(40, 13, L"FINAL SCORE : " + to_wstring(player.score), text);
            g.Text(40, 15, L"MAX COMBO   : " + to_wstring(player.maxCombo), text);
            g.Text(40, 18, L"PERFECT     : " + to_wstring(perfect), text);
            g.Text(40, 19, L"GOOD        : " + to_wstring(good), text);
            g.Text(40, 20, L"MISS        : " + to_wstring(miss), text);
            g.Text(28, 26, L"PRESS ANY KEY TO EXIT", text);

            g.Present();

            if (_kbhit())
            {
                _getch();
                break;
            }

            this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }
};

StageSummary RunFruitStage()
{
    FruitSlashStage stage;
    stage.Run();

    StageSummary out;
    out.stageName = L"Fruit Cutting";
    out.result = stage.IsGameOver() ? StageResultType::GameOver : StageResultType::Clear;
    out.score = stage.GetScore();
    out.maxCombo = stage.GetMaxCombo();
    out.perfect = stage.GetPerfectCount();
    out.good = stage.GetGoodCount();
    out.miss = stage.GetMissCount();
    return out;
}
}