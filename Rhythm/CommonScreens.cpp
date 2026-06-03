#include "CommonScreens.h"
#include <windows.h>
#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <stdexcept>

using namespace std;
using Clock = chrono::high_resolution_clock;

constexpr int SCREEN_W = 120;
constexpr int SCREEN_H = 36;
constexpr int VIRTUAL_W = 120;
constexpr int VIRTUAL_H = 72;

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
                0, nullptr, CONSOLE_TEXTMODE_BUFFER, nullptr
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
            if (buffers[i] != INVALID_HANDLE_VALUE)
                CloseHandle(buffers[i]);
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

static double NowSec(const Clock::time_point& start)
{
    return chrono::duration<double>(Clock::now() - start).count();
}

static WORD C(WORD fg, bool intense = false)
{
    WORD c = fg;
    if (intense) c |= FOREGROUND_INTENSITY;
    return c;
}

static void SetupConsole()
{
    SetConsoleOutputCP(CP_UTF8);

    HANDLE hStdOut = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD size = { (SHORT)SCREEN_W, (SHORT)SCREEN_H };
    SMALL_RECT rect = { 0, 0, (SHORT)(SCREEN_W - 1), (SHORT)(SCREEN_H - 1) };

    SetConsoleScreenBufferSize(hStdOut, size);
    SetConsoleWindowInfo(hStdOut, TRUE, &rect);
}

bool ShowStartScreen()
{
    SetupConsole();
    HalfBlockConsoleBuffer g;

    bool prevEnter = false;
    bool prevEsc = false;
    bool prevUp = false;
    bool prevDown = false;

    int selected = 0;

    const wchar_t* items[5] =
    {
        L"1. Treasure Hunt",
        L"2. Bit-Banger",
        L"3. Music Toktok",
        L"4. Beat and Avoid",
        L"5. Best Trigger"
    };

    const wchar_t* descTitle[5] =
    {
        L"[Treasure Hunt]",
        L"[Bit-Banger]",
        L"[Music Toktok]",
        L"[Beat and Avoid]",
        L"[Best Trigger]"
    };

    const wchar_t* desc1[5] =  
    {
        L"격 자  맵 에 서  단 서 를  따 라  보 물 을  찾 는  탐 색 형  스 테 이 지",
        L"과 일  베 기 , 공  던 지 기 , 점 프  액 션 이  섞 인  패 키 지  스 테 이 지",
        L"음 악 에  맞 춰  방 향 키 를  조 작 하 여  노 트 를  처 리 하 는  스 테 이 지",
        L"레 인 에  내 려 오 는  노 트 를  처 리 하 는  정 통  리 듬  스 테 이 지",
        L"패 턴 을  피 하 면 서  끝 까 지  생 존 하 는  회 피 형  스 테 이 지"
    };

    const wchar_t* desc2[5] =
    {
        L"방 향  입 력 과  힌 트  활 용 이  핵 심 입 니 다.",
        L"타 이 밍  판 정 과  액 션  감 각 이  중 요 합 니 다.",
        L"콤 보  유 지 와  정 확 한  타 점 이  중 요 합 니 다.",
        L"퍼 펙 트 와  굿  누 적 으 로  점 수 가  올 라 갑 니 다.",
        L"실 수  없 이  패 턴 을  읽 는  것 이  핵 심 입 니 다."
    };

    while (true)
    {
        bool enterDown = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
        bool escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
        bool upDown = (GetAsyncKeyState(VK_UP) & 0x8000) != 0;
        bool downDown = (GetAsyncKeyState(VK_DOWN) & 0x8000) != 0;

        bool pressedEnter = enterDown && !prevEnter;
        bool pressedEsc = escDown && !prevEsc;
        bool pressedUp = upDown && !prevUp;
        bool pressedDown = downDown && !prevDown;

        prevEnter = enterDown;
        prevEsc = escDown;
        prevUp = upDown;
        prevDown = downDown;

        if (pressedUp) selected = (selected + 4) % 5;
        if (pressedDown) selected = (selected + 1) % 5;

        g.Clear();

        WORD title = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
        WORD sub = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);
        WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

        g.Text(28, 8, L"스 테 이 지 형  리 듬  게 임", title);

        WORD yellow = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

        for (int i = 0; i < 5; ++i)
        {
            int y = 18 + i * 4;
            std::wstring line = (i == selected ? L"> " : L"  ");
            line += items[i];
            g.Text(16, y, line, i == selected ? yellow : sub);
        }

        g.Text(66, 18, descTitle[selected], yellow);
        g.Text(66, 26, desc1[selected], white);
        g.Text(66, 34, desc2[selected], white);

        g.Text(12, 52, L"UP / DOWN : 설 명  선 택", white);
        g.Text(12, 58, L"ENTER : 전 체  시 작      ESC : 종 료", white);

      //  g.Text(16, 44, L"ENTER : 시 작        ESC : 종 료", white);

        g.Present();

        if (pressedEnter) return true;
        if (pressedEsc) return false;

        this_thread::sleep_for(chrono::milliseconds(16));
    }
}

void ShowStageClearScreen(const StageSummary& s, int stageIndex, double seconds)
{
    SetupConsole();
    HalfBlockConsoleBuffer g;
    auto start = Clock::now();

    while (true)
    {
        double t = NowSec(start);

        g.Clear();

        WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
        WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);

        g.Text(44, 8, L"STAGE CLEAR", white);
        g.Text(34, 14, L"STAGE      : " + to_wstring(stageIndex), cyan);
        g.Text(34, 18, L"NAME       : " + s.stageName, cyan);
        g.Text(34, 22, L"SCORE      : " + to_wstring(s.score), cyan);
        g.Text(34, 26, L"MAX COMBO  : " + to_wstring(s.maxCombo), cyan);
        g.Text(34, 30, L"PERFECT    : " + to_wstring(s.perfect), cyan);
        g.Text(34, 34, L"GOOD       : " + to_wstring(s.good), cyan);
        g.Text(34, 38, L"MISS       : " + to_wstring(s.miss), cyan);

        if (s.extra1 != 0)
            g.Text(34, 42, L"" + to_wstring(s.extra1), cyan);

        g.Text(18, 56, L"NEXT STAGE STARTS AUTOMATICALLY...", white);

        g.Present();

        if (t >= seconds) break;
        this_thread::sleep_for(chrono::milliseconds(16));
    }
}

void ShowGameOverScreen()
{
    SetupConsole();
    HalfBlockConsoleBuffer g;
    auto start = Clock::now();

    while (true)
    {
        double t = NowSec(start);

        g.Clear();
        WORD red = C(FOREGROUND_RED, true);
        WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);

        g.Text(48, 22, L"GAME OVER", red);
        g.Text(24, 34, L"RETURNING TO START SCREEN...", white);
        g.Present();

        if (t >= 2.5) break;
        this_thread::sleep_for(chrono::milliseconds(16));
    }
}

void ShowFinalClearScreen(const StageSummary* summaries, int count)
{
    int totalScore = 0;
    int totalPerfect = 0;
    int totalGood = 0;
    int totalMiss = 0;
    int bestMaxCombo = 0;

    for (int i = 0; i < count; ++i)
    {
        totalScore += summaries[i].score;
        totalPerfect += summaries[i].perfect;
        totalGood += summaries[i].good;
        totalMiss += summaries[i].miss;

        if (summaries[i].maxCombo > bestMaxCombo)
            bestMaxCombo = summaries[i].maxCombo;
    }

    SetupConsole();
    HalfBlockConsoleBuffer g;

    bool prevEnter = false;

    while (true)
    {
        bool enterDown = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
        bool pressedEnter = enterDown && !prevEnter;
        prevEnter = enterDown;

        g.Clear();

        WORD white = C(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE, true);
        WORD cyan = C(FOREGROUND_GREEN | FOREGROUND_BLUE, true);

        WORD yellow = C(FOREGROUND_RED | FOREGROUND_GREEN, true);

        g.Text(34, 8, L"축 하 합 니 다 !", white);
        g.Text(22, 16, L"당 신 은  리 듬 게 임  고 수 !", yellow);

        g.Text(24, 26, L"TOTAL SCORE   : " + to_wstring(totalScore), cyan);
        g.Text(24, 30, L"TOTAL PERFECT : " + to_wstring(totalPerfect), cyan);
        g.Text(24, 34, L"TOTAL GOOD    : " + to_wstring(totalGood), cyan);
        g.Text(24, 38, L"TOTAL MISS    : " + to_wstring(totalMiss), cyan);
        g.Text(24, 42, L"BEST MAXCOMBO : " + to_wstring(bestMaxCombo), cyan);

        int y = 50;
       

        g.Text(18, 68, L"ENTER 를  누 르 면  시 작 화 면 으 로  돌 아 갑 니 다.", white);
        g.Present();

        if (pressedEnter) break;
        this_thread::sleep_for(chrono::milliseconds(16));
    }

    // Enter 키가 완전히 올라올 때까지 대기
    while (GetAsyncKeyState(VK_RETURN) & 0x8000)
    {
        this_thread::sleep_for(chrono::milliseconds(16));
    }
}

bool ShowRhythmGuideScreen(int stageType)
{
    HalfBlockConsoleBuffer g;
    bool prevEnter = false;
    bool prevEsc = false;

    while (true)
    {
        bool enterDown = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
        bool escDown = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;

        bool pressedEnter = enterDown && !prevEnter;
        bool pressedEsc = escDown && !prevEsc;

        prevEnter = enterDown;
        prevEsc = escDown;

        g.Clear();

        // 제목
        g.Text(38, 8, L"박 자  클 릭  게 임  안 내", 15);

        // 설명
        if (stageType == 0)
        {
            g.Text(42, 20, L"[1. 과 일  베 기]", 14);
            g.Text(16, 30, L"- SPACE를  누 른  상 태 로  과 일 을  베 어 낼  준 비 를  합 니 다.", 15);
            g.Text(16, 36, L"- 그 리 고  과 일 을  베 고 자  하 는  위 치 (1, 2, 3)을  입 력 하 세 요.", 15);
            g.Text(16, 42, L"- 과 일 을  벨  때 는  반 드 시  SPACE가  눌 러 져  있 어 야  합 니 다.", 11);
        }

        else if(stageType == 1)
        {
        g.Text(42, 20, L"[2. 공  던 지 기]", 14);
        g.Text(16, 30, L"- SPACE : 날 아 오 는  공 을  받 아 칩 니 다.", 15);
        g.Text(16, 36, L"- 공 이  판 정  위 치 에  왔 을  때  누 르 세 요.", 15);
        g.Text(16, 42, L"- 타 이 밍 이  맞 으 면  PERFECT / GOOD 판 정 이  납 니 다.", 11);
        }
        else if (stageType == 2 )
        {
            g.Text(42, 20, L"[3. 점 프  액 션]", 14);
            g.Text(16, 30, L"- A : 장 애 물 을  부 숩 니 다.", 15);
            g.Text(16, 36, L"- SPACE : 장 애 물 을  부 순  뒤  다 음  입 력 으 로  전 진 합 니 다.", 15);
        }

        g.Text(26, 60, L"ENTER : 시 작", 10);
        g.Text(56, 80, L"ESC : 이 전 으 로  돌 아 가 기", 12);

        g.Present();

        if (pressedEnter)
            break;

        if (pressedEsc)
            return false;

        this_thread::sleep_for(chrono::milliseconds(16));
    }

    // Enter 잔류 입력 제거
    while (GetAsyncKeyState(VK_RETURN) & 0x8000)
    {
        this_thread::sleep_for(chrono::milliseconds(16));
    }

    return true;
}