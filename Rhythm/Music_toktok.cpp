// ============================================================
// Music TokTok  —  Lane Style Rhythm Game
// SFML 3.x  |  C++17
// ============================================================
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <filesystem>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <cstdint>
#include "AllGames.h"
#include "Commontypes.h"

using namespace std;
namespace fs = std::filesystem;

namespace TokTokStage{
// ============================================================
// 상수
// ============================================================
static const int   WIN_W = 1280;
static const int   WIN_H = 720;
static const int   MAX_ST = 3;

//노트가 먼저 와서 기다렸다 누름	값 ↑
//노트가 늦게 와서 먼저 눌러야 함	값 ↓

static const float NOTE_LIFE = 2.4f;
static const float WIN_PERFECT = 0.07f;
static const float WIN_GOOD = 0.16f;
static const float AUDIO_DELAY = 0.105f;   // 튜닝 노드

static const float LANE_Y = 380.f;
static const float TARGET_X = 200.f;
static const float SPAWN_X = 1150.f;
static const float CD_TOTAL = 4.0f;

// 키 가이드 — 5개 박스 화면 정중앙 정렬
static const float GUIDE_BW = 120.f;
static const float GUIDE_BH = 64.f;
static const float GUIDE_GAP = 40.f;   // 박스 사이 간격
static const float GUIDE_Y = 590.f;
static const float GUIDE_SX = (WIN_W - (GUIDE_BW * 5 + GUIDE_GAP * 4)) / 2.f;


// ============================================================
// 타입
// ============================================================
enum class Scene { Title, Select, Countdown, Play, Clear, Final, Over };

struct BeatNote { int ms; int type; bool spawned = false; };
struct LaneNote { int type = 0; float hitT = 0, spawnT = 0; bool alive = false; };
struct Judge { string txt; sf::Color col = sf::Color::White; float timer = 0; };

static sf::Color NOTE_COL[5] = {
    {180,130,255}, // UP    보라
    {255,100,170}, // DOWN  핑크
    {100,230,110}, // LEFT  초록
    {255,200, 50}, // RIGHT 노랑
    { 80,200,255}, // SPACE 하늘
};

// ============================================================
// 폰트
// ============================================================
static sf::Font g_font;

sf::Text makeText(const string& s, unsigned sz, sf::Color col = sf::Color::White)
{
    sf::Text t(g_font, s, sz);
    t.setFillColor(col);
    return t;
}

void drawCentered(sf::RenderWindow& w, sf::Text& t, float y)
{
    auto b = t.getLocalBounds();
    t.setPosition({ (WIN_W - b.size.x) / 2.f, y });
    w.draw(t);
}

// ============================================================
// 파일 탐색
// ============================================================
string findFile(const string& name)
{
    vector<fs::path> tries = {
        fs::current_path() / (name + ".wav"),
        fs::current_path() / name,
        fs::current_path() / "music" / (name + ".wav"),
        fs::current_path() / "sounds" / (name + ".wav"),
    };
    for (auto& p : tries)
        if (fs::exists(p)) return p.string();
    return (fs::current_path() / (name + ".wav")).string();
}

string musicBaseName(int d, int s)
{
    // 파일명 예: stage1_0.93x  → findFile 이 .wav 붙여서 탐색
    static const char* T[3][3] = {
        {"stage1_0.93x","stage1_1.03x","stage1_1.13x"},
        {"stage2_0.95x","stage2_1x",   "stage2_1.05x"},
        {"stage3_0.95x","stage3_1.05x","stage3_1.15x"},
    };
    return T[d - 1][s - 1];
}

// ============================================================
// 비트맵
// ============================================================
vector<BeatNote> getMap(int d, int s)
{
    // EASY   : 60 노트, 최소 간격 ~560~700ms  (여유롭고 예측 가능)
    // NORMAL : 70 노트, 최소 간격 ~380~450ms  (적당한 밀도)
    // HARD   : 70 노트, 최소 간격 ~260~300ms  (촘촘, 빠른 전환)
    // 모든 타이밍은 실제 오디오 onset 분석에서 추출
    switch ((d - 1) * 3 + (s - 1))
    {
        // ── EASY  stage1 (0.93×) ── 60 notes, avg_gap≈900ms ──
    case 0: return {
    {1010,2,false},{1811,0,false},{2612,3,false},{3622,1,false},{4354,2,false},
    {5248,3,false},{6444,0,false},{7268,4,false},{8057,0,false},{9067,1,false},
    {10089,3,false},{10890,2,false},{11691,0,false},{12504,4,false},{13317,2,false},
    {14327,3,false},{15128,1,false},{16138,0,false},{17136,4,false},{18019,3,false},
    {18750,2,false},{19551,1,false},{20364,0,false},{21328,3,false},{22384,2,false},
    {23185,0,false},{23986,3,false},{25194,1,false},{26006,2,false},{26819,3,false},
    {27829,0,false},{29037,4,false},{30035,0,false},{30941,1,false},{31649,3,false},
    {32450,2,false},{33274,0,false},{34226,4,false},{35248,2,false},{36490,3,false},
    {37291,1,false},{38104,0,false},{39114,4,false},{39927,3,false},{40937,2,false},
    {41947,1,false},{42748,0,false},{43746,3,false},{44559,2,false},{45279,0,false},
    {45987,3,false},{46974,1,false},{47729,2,false},{48692,3,false},{49505,0,false},
    {50306,4,false},{51223,0,false},{52222,1,false},{53220,3,false},{54242,2,false},
    {20800,1,false},{33600,2,false}
    };
          // ── EASY  stage2 (1.03×) ── 60 notes, avg_gap≈810ms ──
    case 1: return {
        {1126,2,false},{1846,0,false},{2926,3,false},{3680,1,false},{4389,2,false},
        {5294,3,false},{6211,0,false},{6943,4,false},{7674,0,false},{8580,1,false},
        {9497,3,false},{10217,2,false},{10948,0,false},{11668,4,false},{12574,2,false},
        {13444,3,false},{14571,1,false},{15383,0,false},{16045,4,false},{16951,3,false},
        {17670,2,false},{18413,1,false},{19180,0,false},{19865,3,false},{20793,2,false},
        {21687,0,false},{22767,3,false},{23499,1,false},{24265,2,false},{25101,3,false},
        {25972,0,false},{26610,4,false},{27690,0,false},{28607,1,false},{29315,3,false},
        {30058,2,false},{30685,0,false},{31509,4,false},{32194,2,false},{32972,3,false},
        {33692,1,false},{34424,0,false},{35341,4,false},{36061,3,false},{36978,2,false},
        {37895,1,false},{38626,0,false},{39520,3,false},{40252,2,false},{41157,0,false},
        {41900,3,false},{42806,1,false},{43456,2,false},{44269,3,false},{44989,0,false},
        {45720,4,false},{46602,0,false},{47531,1,false},{48263,3,false},{48982,2,false},
        {15000,2,false},{20300,1,false},{23100,4,false},{31200,1,false},{39000,4,false},
        {46200,3,false}
    };
          // ── EASY  stage3 (1.13×) ── 60 notes, avg_gap≈730ms ──
    case 2: return {
        {1010,2,false},{1683,0,false},{2670,3,false},{3344,1,false},{3994,2,false},
        {4830,3,false},{5654,0,false},{6339,4,false},{6989,0,false},{7825,1,false},
        {8649,3,false},{9300,2,false},{9973,0,false},{10623,4,false},{11471,2,false},
        {12121,3,false},{12783,1,false},{13630,0,false},{14385,4,false},{15116,3,false},
        {15778,2,false},{16440,1,false},{17276,0,false},{18135,3,false},{18715,2,false},
        {19435,0,false},{20085,3,false},{20759,1,false},{21386,2,false},{22082,3,false},
        {22872,0,false},{23905,4,false},{24729,0,false},{25530,1,false},{26134,3,false},
        {26715,2,false},{27388,0,false},{28235,4,false},{29037,2,false},{30047,3,false},
        {30650,1,false},{31370,0,false},{32206,4,false},{32879,3,false},{33704,2,false},
        {34528,1,false},{35201,0,false},{36026,3,false},{36688,2,false},{37523,0,false},
        {38174,3,false},{38742,1,false},{39346,2,false},{40089,3,false},{40763,0,false},
        {41506,4,false},{42167,0,false},{42829,1,false},{43665,3,false},{44315,2,false},
        {13200,2,false},{17600,1,false},{20580,4,false},{23450,2,false},{27600,3,false},
        {31800,1,false},{35600,2,false},{38950,0,false},{41850,3,false},{44000,4,false}
    };


          // ── NORMAL stage1 (0.95×) ── 70 notes, avg_gap≈626ms ──
    case 3: return {
        {1033,2,false},{1800,3,false},{2252,0,false},{2705,1,false},{3158,4,false},
        {4063,2,false},{4957,0,false},{5410,3,false},{5875,4,false},{6954,1,false},
        {7674,0,false},{8568,3,false},{9056,2,false},{9927,4,false},{10820,1,false},
        {11273,3,false},{11726,2,false},{12179,1,false},{12632,4,false},{13084,0,false},
        {13537,2,false},{14118,4,false},{14896,1,false},{15790,3,false},{16684,0,false},
        {17136,2,false},{17589,3,false},{18042,0,false},{18495,1,false},{18947,4,false},
        {19876,2,false},{20747,0,false},{21502,3,false},{22105,4,false},{22558,1,false},
        {23011,0,false},{23905,3,false},{24358,2,false},{24811,4,false},{25263,1,false},
        {26169,3,false},{27098,2,false},{27968,1,false},{28723,4,false},{29315,0,false},
        {29768,2,false},{30232,4,false},{31126,1,false},{31579,3,false},{32473,0,false},
        {32926,2,false},{33379,3,false},{33831,0,false},{34296,1,false},{35190,4,false},
        {35933,2,false},{36548,0,false},{37001,3,false},{37883,4,false},{38348,1,false},
        {38801,0,false},{39253,3,false},{40147,2,false},{40600,4,false},{41053,1,false},
        {41506,3,false},{42411,2,false},{43154,1,false},{43758,4,false},{44211,0,false}
    };
          // ── NORMAL stage2 (1×) ── 70 notes, avg_gap≈460ms ──
    case 4: return {
        {1300,2,false},{1753,3,false},{2577,0,false},{3007,1,false},{3437,4,false},
        {3866,2,false},{4296,0,false},{4725,3,false},{5155,4,false},{5584,1,false},
        {6014,0,false},{6618,3,false},{7291,2,false},{7721,4,false},{8150,1,false},
        {8580,3,false},{9009,2,false},{9439,1,false},{9868,4,false},{10298,0,false},
        {10728,2,false},{11157,4,false},{11587,1,false},{12016,3,false},{12434,0,false},
        {12864,2,false},{13584,3,false},{14153,0,false},{14582,1,false},{15012,4,false},
        {15441,2,false},{15871,0,false},{16300,3,false},{16730,4,false},{17160,1,false},
        {17578,0,false},{18007,3,false},{18437,2,false},{18866,4,false},{19296,1,false},
        {19725,3,false},{20422,2,false},{21014,1,false},{21444,4,false},{21873,0,false},
        {22291,2,false},{22721,4,false},{23150,1,false},{23580,3,false},{24009,0,false},
        {24439,2,false},{24869,3,false},{25298,0,false},{25728,1,false},{26157,4,false},
        {26587,2,false},{27295,0,false},{27864,3,false},{28294,4,false},{28723,1,false},
        {29153,0,false},{29582,3,false},{30012,2,false},{30441,4,false},{30871,1,false},
        {31300,3,false},{31730,2,false},{32148,1,false},{32578,4,false},{33007,0,false},
        {6880,1,false},{17370,2,false}
    };
          // ── NORMAL stage3 (1.05×) ── 70 notes, avg_gap≈465ms ──
    case 5: return {
        {1010,2,false},{1451,3,false},{2043,0,false},{2473,1,false},{2879,4,false},
        {3286,2,false},{3692,0,false},{4110,3,false},{4516,4,false},{4899,1,false},
        {5317,0,false},{5735,3,false},{6304,2,false},{6943,4,false},{7361,1,false},
        {7779,3,false},{8591,2,false},{9009,1,false},{9404,4,false},{9822,0,false},
        {10217,2,false},{10635,4,false},{11053,1,false},{11842,3,false},{12260,0,false},
        {12934,2,false},{13491,3,false},{13909,0,false},{14303,1,false},{14698,4,false},
        {15116,2,false},{15534,0,false},{15940,3,false},{16347,4,false},{16742,1,false},
        {17160,0,false},{17578,3,false},{18390,2,false},{18797,4,false},{19598,1,false},
        {20016,3,false},{20434,2,false},{20828,1,false},{21246,4,false},{21641,0,false},
        {22059,2,false},{22465,4,false},{22883,1,false},{23290,3,false},{23696,0,false},
        {24102,2,false},{24497,3,false},{24915,0,false},{25321,1,false},{25995,4,false},
        {26564,2,false},{26958,0,false},{27376,3,false},{27806,4,false},{28595,1,false},
        {29002,0,false},{29408,3,false},{29814,2,false},{30232,4,false},{30639,1,false},
        {31022,3,false},{31440,2,false},{31858,1,false},{32659,4,false},{33065,0,false},
        {8150,4,false},{15590,2,false},{21690,3,false},{28510,0,false}
    };



          // ── HARD  stage1 (0.95×) ── 70 notes, avg_gap≈392ms ──
    case 6: return {
        {1057,2,false},{1753,3,false},{2078,0,false},{2450,3,false},{2786,1,false},
        {3309,0,false},{3646,4,false},{3982,2,false},{4331,3,false},{4679,1,false},
        {5027,2,false},{5364,4,false},{5712,0,false},{6060,3,false},{6397,1,false},
        {6745,4,false},{7268,2,false},{7570,0,false},{7953,4,false},{8475,1,false},
        {8812,3,false},{9149,2,false},{9497,0,false},{9822,4,false},{10194,2,false},
        {10530,3,false},{10879,0,false},{11215,3,false},{11564,1,false},{11912,0,false},
        {12260,4,false},{12771,2,false},{13084,3,false},{13456,1,false},{13793,2,false},
        {14118,4,false},{14489,0,false},{14838,3,false},{15186,1,false},{15511,4,false},
        {15859,2,false},{16208,0,false},{16556,4,false},{16893,1,false},{17241,3,false},
        {17578,2,false},{17879,0,false},{18274,4,false},{18599,2,false},{18947,3,false},
        {19342,0,false},{19900,3,false},{20503,1,false},{21188,0,false},{21548,4,false},
        {21896,2,false},{22233,3,false},{22570,1,false},{22918,2,false},{23789,4,false},
        {24474,0,false},{24811,3,false},{25170,1,false},{25658,4,false},{26076,2,false},
        {26703,0,false},{27051,4,false},{27411,1,false},{27736,3,false},{28073,2,false}
    };
          // ── HARD  stage2 (1.05×) ── 70 notes, avg_gap≈363ms ──
    case 7: return {
        {1033,2,false},{1591,3,false},{2055,0,false},{2403,3,false},{2995,1,false},
        {3320,0,false},{3622,4,false},{3936,2,false},{4249,3,false},{4563,1,false},
        {4876,2,false},{5190,4,false},{5492,0,false},{5805,3,false},{6118,1,false},
        {6409,4,false},{6734,2,false},{7036,0,false},{7546,4,false},{8139,1,false},
        {8452,3,false},{9079,2,false},{9369,0,false},{9694,4,false},{10043,2,false},
        {10635,3,false},{10937,0,false},{11297,3,false},{12028,1,false},{12353,0,false},
        {12666,4,false},{12968,2,false},{13282,3,false},{13584,1,false},{13897,2,false},
        {14211,4,false},{14524,0,false},{14838,3,false},{15151,1,false},{15453,4,false},
        {15766,2,false},{16068,0,false},{16707,4,false},{17009,1,false},{17310,3,false},
        {17647,2,false},{17937,0,false},{18262,4,false},{18588,2,false},{19040,3,false},
        {19354,0,false},{19656,3,false},{19981,1,false},{20294,0,false},{20735,4,false},
        {21525,2,false},{21827,3,false},{22152,1,false},{22465,2,false},{22767,4,false},
        {23057,0,false},{23382,3,false},{23708,1,false},{24184,4,false},{24485,2,false},
        {24822,0,false},{25112,4,false},{25426,1,false},{25716,3,false},{26099,2,false}
    };
          // ── HARD  stage3 (1.15×) ── 70 notes, avg_gap≈322ms ──
    case 8: return {
        {1033,2,false},{1451,3,false},{1881,0,false},{2194,3,false},{2740,1,false},
        {3030,0,false},{3320,4,false},{3599,2,false},{3878,3,false},{4156,1,false},
        {4447,2,false},{4737,4,false},{5016,0,false},{5294,3,false},{5584,1,false},
        {6002,4,false},{6432,2,false},{6699,0,false},{6989,4,false},{7291,1,false},
        {7570,3,false},{7872,2,false},{8290,0,false},{8557,4,false},{8847,2,false},
        {9276,3,false},{9567,0,false},{9845,3,false},{10147,1,false},{10553,0,false},
        {10832,4,false},{11122,2,false},{11447,3,false},{11749,1,false},{12121,2,false},
        {12411,4,false},{12690,0,false},{12968,3,false},{13398,1,false},{13700,4,false},
        {14106,2,false},{14396,0,false},{14687,4,false},{14954,1,false},{15256,3,false},
        {15534,2,false},{15952,0,false},{16231,4,false},{16521,2,false},{16811,3,false},
        {17101,0,false},{17392,3,false},{17670,1,false},{17949,0,false},{18239,4,false},
        {18518,2,false},{18924,3,false},{19377,1,false},{19656,2,false},{19923,4,false},
        {20225,0,false},{20515,3,false},{20793,1,false},{21200,4,false},{21548,2,false},
        {22071,0,false},{22361,4,false},{22639,1,false},{22930,3,false},{23220,2,false}
    };
    default: return {};
    }
}

// ============================================================
// 헬퍼
// ============================================================
string modeName(int d) { return d == 1 ? "EASY" : d == 2 ? "NORMAL" : "HARD"; }
int initLife(int d)
{
    if (d == 1) return 3;   // EASY
    if (d == 2) return 3;   // NORMAL
    return 5;               // HARD
}
void   setTargets(int d, int ts[4])
{
    ts[0] = 0;
    if (d == 1) { ts[1] = 1700; ts[2] = 2200; ts[3] = 3000; }
    else if (d == 2) { ts[1] = 1800; ts[2] = 2300; ts[3] = 3000; }
    else { ts[1] = 2500; ts[2] = 3500; ts[3] = 4500; }
}
Judge makeJudge(const string& s)
{
    Judge j; j.txt = s; j.timer = 0.7f;
    if (s == "PERFECT") j.col = { 120,255,140 };
    else if (s == "GOOD") j.col = { 255,220,80 };
    else j.col = { 255,110,110 };
    return j;
}

float getSongTime(const sf::Music& music, const sf::Clock& songClock)
{
    float t = 0.f;

    if (music.getStatus() == sf::SoundSource::Status::Playing ||
        music.getStatus() == sf::SoundSource::Status::Paused)
    {
        t = music.getPlayingOffset().asSeconds();
    }
    else
    {
        t = songClock.getElapsedTime().asSeconds();
    }

    t -= AUDIO_DELAY;
    return (t < 0.f) ? 0.f : t;
}

// ============================================================
// 그리기 헬퍼
// ============================================================
//LIFE 하트 모양
void drawHeart(sf::RenderWindow& w, float cx, float cy, float sz, sf::Color c)
{
    float r = sz * 0.38f;

    // 위쪽 둥근 부분 2개
    sf::CircleShape left(r, 50);
    left.setOrigin({ r, r });
    left.setFillColor(c);
    left.setPosition({ cx - r * 0.9f, cy - r * 0.2f });
    w.draw(left);

    sf::CircleShape right(r, 50);
    right.setOrigin({ r, r });
    right.setFillColor(c);
    right.setPosition({ cx + r * 0.9f, cy - r * 0.2f });
    w.draw(right);

    // 아래쪽 몸통(45도 회전 사각형)
    sf::RectangleShape body({ r * 2.15f, r * 2.15f });
    body.setOrigin({ body.getSize().x / 2.f, body.getSize().y / 2.f });
    body.setRotation(sf::degrees(45.f));
    body.setFillColor(c);
    body.setPosition({ cx, cy + r * 0.72f });
    w.draw(body);
}

void drawArrow(sf::RenderWindow& w, int type, sf::Vector2f cen, float r)
{
    if (type == 4) {
        float bw = r * 0.85f, bh = r * 0.17f;
        for (int i : {-1, 1}) {
            sf::RectangleShape b({ bw,bh }); b.setOrigin({ bw / 2.f,bh / 2.f });
            b.setFillColor({ 255,255,255,220 });
            b.setPosition({ cen.x, cen.y + i * bh * 0.9f }); w.draw(b);
        }
        return;
    }
    sf::ConvexShape a; a.setPointCount(7);
    a.setPoint(0, { 0,-14 }); a.setPoint(1, { 10,-3 }); a.setPoint(2, { 5,-3 });
    a.setPoint(3, { 5,12 });  a.setPoint(4, { -5,12 }); a.setPoint(5, { -5,-3 });
    a.setPoint(6, { -10,-3 });
    a.setFillColor({ 255,255,255,230 });
    float degs[] = { 0,180,-90,90 };
    a.setRotation(sf::degrees(degs[type]));
    a.setScale({ r / 28.f,r / 28.f });
    a.setPosition(cen); w.draw(a);
}

void drawNote(sf::RenderWindow& w, int type, float x, float y)
{
    float r = 28.f;
    sf::Color base = NOTE_COL[type];
    sf::CircleShape glow(r * 1.6f, 40); glow.setOrigin({ r * 1.6f,r * 1.6f });
    glow.setFillColor({ base.r,base.g,base.b,40 }); glow.setPosition({ x,y }); w.draw(glow);
    sf::CircleShape body(r, 40); body.setOrigin({ r,r });
    body.setFillColor(base); body.setOutlineThickness(3.f);
    body.setOutlineColor({ 255,255,255,210 }); body.setPosition({ x,y }); w.draw(body);
    sf::CircleShape hl(r * 0.5f, 25); hl.setOrigin({ r * 0.5f,r * 0.5f });
    hl.setFillColor({ 255,255,255,65 });
    hl.setPosition({ x - r * 0.18f, y - r * 0.32f }); w.draw(hl);
    drawArrow(w, type, { x,y }, r);
}

void drawHitZone(sf::RenderWindow& w, float tx, float ly, float anim, bool flash)
{
    float pulse = 0.85f + sin(anim * 6.f) * 0.15f;
    sf::Color zc = flash ? sf::Color(255, 255, 180, (uint8_t)(210 * pulse))
        : sf::Color(100, 230, 255, (uint8_t)(160 * pulse));
    for (int g = 3; g >= 1; g--) {
        sf::CircleShape gl(18.f * g, 30); gl.setOrigin({ 18.f * g,18.f * g });
        gl.setFillColor({ zc.r,zc.g,zc.b,(uint8_t)(20 / g) });
        gl.setPosition({ tx,ly }); w.draw(gl);
    }
    sf::RectangleShape vl({ 3.f,90.f }); vl.setOrigin({ 1.5f,45.f });
    vl.setPosition({ tx,ly }); vl.setFillColor(zc); w.draw(vl);
    sf::CircleShape dot(10.f, 20); dot.setOrigin({ 10.f,10.f });
    dot.setFillColor({ 255,255,255,(uint8_t)(190 * pulse) });
    dot.setPosition({ tx,ly }); w.draw(dot);
}

// 키 가이드 — 5개 박스 정중앙, 아이콘 박스 중앙, 텍스트 박스 하단
void drawKeyGuide(sf::RenderWindow& w, float kf[5], float /*anim*/)
{
    const char* lbl[5] = { "UP","DOWN","LEFT","RIGHT","SPACE" };

    const float posX[5] = { 140.f, 390.f, 640.f, 890.f, 1140.f };
    const float cy = GUIDE_Y + GUIDE_BH * 0.5f;

    for (int i = 0; i < 5; i++) {
        float cx = posX[i];
        sf::Color c = NOTE_COL[i];
        bool fl = kf[i] > 0.f;

        // 박스
        sf::RectangleShape box({ GUIDE_BW, GUIDE_BH });
        box.setOrigin({ GUIDE_BW / 2.f, GUIDE_BH / 2.f });
        box.setPosition({ cx, cy });
        box.setFillColor(fl ? sf::Color(c.r, c.g, c.b, 190) : sf::Color(15, 18, 48, 220));
        box.setOutlineThickness(fl ? 3.f : 2.f);
        box.setOutlineColor(fl ? sf::Color(255, 255, 255, 230) : sf::Color(c.r, c.g, c.b, 190));
        w.draw(box);

        // 화살표
        drawArrow(w, i, { cx, cy }, 25.f);

        // 레이블
        auto t = makeText(lbl[i], 17, fl ? sf::Color::White : sf::Color(c.r, c.g, c.b, 200));
        auto b = t.getLocalBounds();
        t.setPosition({
            cx - b.size.x * 0.5f,
            GUIDE_Y + GUIDE_BH + 10.f   // ← 박스 아래로 글씨 내림
            });
        w.draw(t);
    }
}
void drawHUD(sf::RenderWindow& w, const string& mode, int stage,
    int total, int ss, int target, int combo, int maxc, int life, float anim)
{
    sf::RectangleShape bar({ (float)WIN_W,110.f });
    bar.setFillColor({ 8,10,28,215 });
    w.draw(bar);

    float pulse = 0.7f + sin(anim * 2.f) * 0.3f;

    sf::RectangleShape sep({ (float)WIN_W,2.f });
    sep.setPosition({ 0,110 });
    sep.setFillColor({ 120,150,255,(uint8_t)(100 + pulse * 80) });
    w.draw(sep);

    auto lbl = [&](const string& s, float x, float y, sf::Color c = { 180,180,220,160 }, unsigned sz = 13u) { auto t = makeText(s, sz, c); t.setPosition({ x,y }); w.draw(t); };
    auto val = [&](const string& s, float x, float y, sf::Color c = { 220,235,255 }, unsigned sz = 22u) { auto t = makeText(s, sz, c); t.setPosition({ x,y }); w.draw(t); };

    lbl("MODE", 18, 8);  val(mode, 18, 24, { 255,220,110 });
    lbl("STAGE", 18, 56); val(to_string(stage), 18, 68);
    lbl("TOTAL", 185, 8); val(to_string(total), 185, 24, { 200,240,255 });
    lbl("STAGE", 185, 56); val(to_string(ss), 185, 68, { 200,240,255 });
    lbl("TARGET", 390, 8);
    val(to_string(ss) + "/" + to_string(target), 390, 24, { 255,200,90 });

    sf::RectangleShape pbBg({ 260,12 }); pbBg.setPosition({ 390,62 });
    pbBg.setFillColor({ 35,35,65 }); pbBg.setOutlineThickness(1); pbBg.setOutlineColor({ 70,70,110 }); w.draw(pbBg);
    float pct = std::clamp((float)ss / target, 0.f, 1.f);
    if (pct > 0) { sf::RectangleShape pbFg({ 260 * pct,12 }); pbFg.setPosition({ 390,62 }); pbFg.setFillColor({ (uint8_t)(255 * (1 - pct)),(uint8_t)(55 + 200 * pct),70 }); w.draw(pbFg); }

    if (combo > 0) {
        float ps = 1.f + sin(anim * 8.f) * 0.06f;
        auto ct = makeText(to_string(combo) + " COMBO", max(10u, (unsigned)(26 * ps)), { 255,230,60 });
        ct.setStyle(sf::Text::Bold); auto cb = ct.getLocalBounds(); ct.setPosition({ 700 - cb.size.x * 0.5f,30 }); w.draw(ct);
    }
    else { lbl("COMBO", 680, 8); val("0", 680, 24, { 180,180,220 }); }

    lbl("BEST", 850, 8); val(to_string(maxc), 850, 24, { 180,200,255 });
    lbl("LIFE", 1020, 12, { 255,180,200,200 }, 16);
    for (int i = 0; i < life; i++) {
        float ps = (i == life - 1) ? (0.88f + sin(anim * 4.f) * 0.12f) : 1.f;
        drawHeart(w, 1065 + i * 34.f, 56, 19 * ps, { 255,75,115 });
    }
}

// ============================================================
// 타이틀 캐릭터
// ============================================================
void drawBlush(sf::RenderWindow& w, float cx, float cy, float r = 12.f) {
    sf::CircleShape b(r); b.setOrigin({ r,r }); b.setFillColor({ 255,130,120,155 }); b.setPosition({ cx,cy }); w.draw(b);
}

void drawMainChar(sf::RenderWindow& w, float cx, float cy, float rad, float a) {
    float bou = sin(a * 2.5f) * 5, sy = 1 + sin(a * 2.5f) * 0.04f, sx = 1 - sin(a * 2.5f) * 0.02f;
    sf::CircleShape sh(rad * 0.85f * sx, 40); sh.setOrigin({ rad * 0.85f * sx,rad * 0.85f * sx }); sh.setScale({ 1,.3f }); sh.setFillColor({ 0,0,0,50 }); sh.setPosition({ cx + 8,cy + rad * sy + 10 }); w.draw(sh);
    for (int s : {-1, 1}) { sf::CircleShape e(rad * 0.18f, 20); e.setOrigin({ rad * 0.18f,rad * 0.18f }); e.setFillColor({ 240,180,50 }); e.setPosition({ cx + s * rad * 0.6f,cy - rad * 0.7f + bou }); w.draw(e); sf::CircleShape ei(rad * 0.10f, 20); ei.setOrigin({ rad * 0.10f,rad * 0.10f }); ei.setFillColor({ 255,140,100 }); ei.setPosition({ cx + s * rad * 0.6f,cy - rad * 0.7f + bou }); w.draw(ei); }
    sf::CircleShape body(rad, 50); body.setOrigin({ rad,rad }); body.setScale({ sx,sy }); body.setFillColor({ 255,210,60 }); body.setPosition({ cx,cy + bou }); w.draw(body);
    sf::CircleShape hl(rad * 0.35f, 30); hl.setOrigin({ rad * 0.35f,rad * 0.35f }); hl.setFillColor({ 255,245,180,120 }); hl.setPosition({ cx - rad * 0.25f,cy - rad * 0.3f + bou }); w.draw(hl);
    for (int s : {-1, 1}) { sf::CircleShape eye(rad * 0.12f, 20); eye.setOrigin({ rad * 0.12f,rad * 0.12f }); eye.setFillColor({ 30,20,10 }); eye.setPosition({ cx + s * rad * 0.28f,cy - rad * 0.08f + bou }); w.draw(eye); sf::CircleShape ehl(rad * 0.045f, 10); ehl.setOrigin({ rad * 0.045f,rad * 0.045f }); ehl.setFillColor(sf::Color::White); ehl.setPosition({ cx + s * (rad * 0.28f - rad * 0.04f),cy - rad * 0.12f + bou }); w.draw(ehl); }
    drawBlush(w, cx - rad * 0.45f, cy + rad * 0.12f + bou); drawBlush(w, cx + rad * 0.45f, cy + rad * 0.12f + bou);
    float mR = rad * (0.14f + fabs(sin(a * 2.5f)) * 0.04f);
    sf::CircleShape mo(mR, 20); mo.setOrigin({ mR,mR }); mo.setFillColor({ 220,80,80 }); mo.setPosition({ cx,cy + rad * 0.32f + bou }); w.draw(mo);
    sf::CircleShape mi(mR * 0.65f, 20); mi.setOrigin({ mR * 0.65f,mR * 0.65f }); mi.setFillColor({ 140,30,30 }); mi.setPosition({ cx,cy + rad * 0.32f + bou }); w.draw(mi);
}
void drawPinkChar(sf::RenderWindow& w, float cx, float cy, float rad, float a, float ph) {
    float bou = sin(a * 2.5f + ph) * 4;
    for (int s : {-1, 1}) { sf::CircleShape e(rad * 0.2f, 15); e.setOrigin({ rad * 0.2f,rad * 0.2f }); e.setFillColor({ 235,160,155 }); e.setPosition({ cx + s * rad * 0.55f,cy - rad * 0.65f + bou }); w.draw(e); }
    sf::CircleShape body(rad, 40); body.setOrigin({ rad,rad }); body.setFillColor({ 255,175,165 }); body.setPosition({ cx,cy + bou }); w.draw(body);
    for (int s : {-1, 1}) { sf::RectangleShape eye({ rad * 0.22f,rad * 0.07f }); eye.setOrigin({ rad * 0.11f,rad * 0.035f }); eye.setFillColor({ 40,25,15 }); eye.setRotation(sf::degrees(s * 15.f)); eye.setPosition({ cx + s * rad * 0.28f,cy - rad * 0.05f + bou }); w.draw(eye); sf::CircleShape bl(rad * 0.15f); bl.setOrigin({ rad * 0.15f,rad * 0.15f }); bl.setFillColor({ 255,100,100,150 }); bl.setPosition({ cx + s * rad * 0.42f,cy + rad * 0.15f + bou }); w.draw(bl); }
    sf::CircleShape mo(rad * 0.12f, 20); mo.setOrigin({ rad * 0.12f,rad * 0.12f }); mo.setFillColor({ 200,70,70 }); mo.setPosition({ cx,cy + rad * 0.3f + bou }); w.draw(mo);
}
void drawOrangeChar(sf::RenderWindow& w, float cx, float cy, float rad, float a, float ph) {
    float bou = sin(a * 2.5f + ph) * 3;
    sf::CircleShape body(rad, 35); body.setOrigin({ rad,rad }); body.setFillColor({ 255,150,50 }); body.setPosition({ cx,cy + bou }); w.draw(body);
    for (int s : {-1, 1}) { sf::CircleShape eye(rad * 0.13f, 10); eye.setOrigin({ rad * 0.13f,rad * 0.13f }); eye.setFillColor({ 30,15,5 }); eye.setPosition({ cx + s * rad * 0.28f,cy - rad * 0.1f + bou }); w.draw(eye); sf::CircleShape bl(rad * 0.14f); bl.setOrigin({ rad * 0.14f,rad * 0.14f }); bl.setFillColor({ 255,90,60,140 }); bl.setPosition({ cx + s * rad * 0.4f,cy + rad * 0.18f + bou }); w.draw(bl); }
}
void drawStar(sf::RenderWindow& w, float cx, float cy, float R, float r, sf::Color c, float a, float ph) {
    sf::ConvexShape s; s.setPointCount(10); float rot = a * 0.8f + ph;
    for (int i = 0; i < 10; i++) { float ang = i * 36.f * 3.14159f / 180 + rot; float rr = (i % 2 == 0) ? R : r; s.setPoint(i, { cx + rr * sin(ang),cy - rr * cos(ang) }); }
    s.setFillColor(c); w.draw(s);
}
void drawMoon(sf::RenderWindow& w, float cx, float cy, float rad) {
    sf::CircleShape m(rad, 50); m.setOrigin({ rad,rad }); m.setFillColor({ 210,220,240 }); m.setPosition({ cx,cy }); w.draw(m);
    sf::CircleShape hl(rad * 0.3f, 30); hl.setOrigin({ rad * 0.3f,rad * 0.3f }); hl.setFillColor({ 240,245,255,180 }); hl.setPosition({ cx - rad * 0.3f,cy - rad * 0.3f }); w.draw(hl);
    sf::CircleShape sh(rad * 0.85f, 50); sh.setOrigin({ rad * 0.85f,rad * 0.85f }); sh.setFillColor({ 12,18,45 }); sh.setPosition({ cx + rad * 0.2f,cy - rad * 0.05f }); w.draw(sh);
}
void drawOrbits(sf::RenderWindow& w, float a) {
    for (int c = 0; c < 4; c++) {
        float ph = c * 0.4f, alpha = 50 + sin(a * 1.5f + ph) * 30;
        sf::Color cc;
        if (c == 0)cc = { 100,220,180,(uint8_t)alpha }; else if (c == 1)cc = { 150,180,255,(uint8_t)(alpha * 0.8f) };
        else if (c == 2)cc = { 200,255,200,(uint8_t)(alpha * 0.6f) }; else cc = { 255,200,100,(uint8_t)(alpha * 0.5f) };
        float offY = -80 + c * 55, amp = 80 - c * 15;
        for (int i = 0; i < 60; i++) {
            float t0 = (float)i / 60, t1 = (float)(i + 1) / 60;
            float x0 = -100 + t0 * (WIN_W + 200), x1 = -100 + t1 * (WIN_W + 200);
            float y0 = 420 + offY + sin(t0 * 3.14159f + ph) * amp, y1 = 420 + offY + sin(t1 * 3.14159f + ph) * amp;
            sf::Vertex ln[] = { {sf::Vector2f{x0,y0},cc},{sf::Vector2f{x1,y1},cc} };
            w.draw(ln, 2, sf::PrimitiveType::Lines);
        }
    }
}

// ============================================================
// MAIN
// ============================================================
StageSummary RunTokTokStage()
{
    bool cleared = false; //노말 하드 클리어 성공 여부
    bool done = false; //함수 자체를 끈낼 준비가 됐는지에 대한 여부 
    // 폰트
    {
        const char* paths[] = {
            "C:/Windows/Fonts/malgun.ttf","C:/Windows/Fonts/malgunbd.ttf",
            "C:/Windows/Fonts/arial.ttf","C:/Windows/Fonts/arialbd.ttf",
            "C:/Windows/Fonts/segoeui.ttf","C:/Windows/Fonts/tahoma.ttf",
            "C:/Windows/Fonts/verdana.ttf","arial.ttf","malgun.ttf","font.ttf",nullptr
        };
        bool ok = false;
        for (int i = 0; paths[i]; i++) if (g_font.openFromFile(paths[i])) { ok = true; break; }
        if (!ok) { std::cerr << "[FONT] 실패 — x64/Debug 폴더에 arial.ttf 복사하세요\n"; 
        
        StageSummary out;
        out.stageName = L"Music TokTok";
        out.result = StageResultType::GameOver;
        out.score = 0;
        out.maxCombo = 0;
        out.miss = 0;

        return out;
        }
        std::cout << "[FONT] OK\n";
    }

    sf::RenderWindow window(sf::VideoMode({ WIN_W,WIN_H }), "Music TokTok");
    window.setFramerateLimit(144);

    // 효과음
    sf::SoundBuffer bitBuf;
    sf::Sound bitSound(bitBuf);
    bool hasBit = false;

    sf::SoundBuffer countBuf;
    sf::Sound countSound(countBuf);
    bool hasCount = false;

    sf::SoundBuffer finalBuf;
    sf::Sound finalSound(finalBuf);
    bool hasFinalSound = false;

    sf::SoundBuffer buttonBuf;
    sf::Sound buttonSound(buttonBuf);
    bool hasButton = false;

    if (bitBuf.loadFromFile(findFile("bit"))) { hasBit = true; bitSound.setBuffer(bitBuf); std::cout << "[SFX] bit OK\n"; }

    if (countBuf.loadFromFile(findFile("countdown")))
    {
        hasCount = true;
        countSound.setBuffer(countBuf);
        std::cout << "[SFX] countdown OK\n";
    }
    else
    {
        std::cerr << "[SFX] countdown FAIL\n";
    }

    if (finalBuf.loadFromFile(findFile("level-complete"))) {
        hasFinalSound = true;
        finalSound.setBuffer(finalBuf);
        std::cout << "[SFX] final clear OK\n";
    }
    else {
        std::cerr << "[SFX] final clear FAIL\n";
    }

    if (buttonBuf.loadFromFile(findFile("button"))) {
        hasButton = true;
        buttonSound.setBuffer(buttonBuf);
        std::cout << "[SFX] button OK\n";
    }
    else {
        std::cerr << "[SFX] button FAIL\n";
    }

    // 상태
    sf::Music music;
    bool musicFail = false, musicLoaded = false;

    Scene scene = Scene::Title;
    int diff = 1, stg = 1, targets[4] = {};
    int totalScore = 0, stgScore = 0, combo = 0, maxCombo = 0, life = 3;

    int perfectCount = 0;
    int goodCount = 0;
    int missCount = 0;

    int lastCountBeep = -1;

    vector<BeatNote> beatMap;
    vector<LaneNote> notes;
    Judge judge;
    float keyFlash[5] = {};

    float titleAnim = 0, cdTimer = 0;
    bool countdownStarted = false;
    bool countdownFinished = false;
    float goDelayTimer = 0.10f;

    bool selectPending = false;
    int pendingDiff = 1;
    float selectDelayTimer = 0.f;

    bool retryPending = false;
    float retryDelayTimer = 0.f;

    sf::Clock frameClock, songClock;

    auto beginStage = [&]() {
        beatMap = getMap(diff, stg);

        std::sort(beatMap.begin(), beatMap.end(),
            [](const BeatNote& a, const BeatNote& b)
            {
                return a.ms < b.ms;
            });

        notes.clear();
        stgScore = 0;
        combo = 0;
        judge = {};
        lastCountBeep = -1;
        countdownStarted = false;
        countdownFinished = false;
        goDelayTimer = 0.f;

        perfectCount = 0;
        goodCount = 0;
        missCount = 0;

        musicFail = false;
        music.stop();
        musicLoaded = false;
        string fp = findFile(musicBaseName(diff, stg));
        if (music.openFromFile(fp)) { musicLoaded = true; std::cout << "[MUSIC] OK\n"; }
        else { musicFail = true; std::cerr << "[MUSIC] FAIL: " << fp << "\n"; }
        cdTimer = CD_TOTAL;
        scene = Scene::Countdown;
        };
    auto resetGame = [&]() {
        setTargets(diff, targets); totalScore = stgScore = combo = maxCombo = 0;
        life = initLife(diff); stg = 1; beginStage();
        };

    while (window.isOpen())
    {
        float dt = frameClock.restart().asSeconds();
        titleAnim += dt;

        while (auto ev = window.pollEvent())
        {
            if (ev->is<sf::Event::Closed>()) window.close();
            if (scene == Scene::Title) {
                if (ev->is<sf::Event::KeyPressed>()) {
                    if (hasButton) {
                        buttonSound.play();
                    }
                    scene = Scene::Select;
                }
            }

            else if (scene == Scene::Select) {
                if (auto* k = ev->getIf<sf::Event::KeyPressed>()) {
                    if (k->code == sf::Keyboard::Key::Num1 || k->code == sf::Keyboard::Key::Numpad1) {
                        if (hasButton) { buttonSound.play(); }
                        pendingDiff = 1;
                        selectPending = true;
                        selectDelayTimer = 0.50f;   // 버튼음 먼저 버튼 누르고 다음 화면 대기
                    }
                    else if (k->code == sf::Keyboard::Key::Num2 || k->code == sf::Keyboard::Key::Numpad2) {
                        if (hasButton) { buttonSound.play(); }
                        pendingDiff = 2;
                        selectPending = true;
                        selectDelayTimer = 0.50f;
                    }
                    else if (k->code == sf::Keyboard::Key::Num3 || k->code == sf::Keyboard::Key::Numpad3) {
                        if (hasButton) { buttonSound.play(); }
                        pendingDiff = 3;
                        selectPending = true;
                        selectDelayTimer = 0.50f;
                    }
                }
            }

            else if (scene == Scene::Play) {
                if (auto* k = ev->getIf<sf::Event::KeyPressed>()) {
                    int it = -1;
                    if (k->code == sf::Keyboard::Key::Up)    it = 0;
                    if (k->code == sf::Keyboard::Key::Down)  it = 1;
                    if (k->code == sf::Keyboard::Key::Left)  it = 2;
                    if (k->code == sf::Keyboard::Key::Right) it = 3;
                    if (k->code == sf::Keyboard::Key::Space) it = 4;
                    if (it != -1) {
                        keyFlash[it] = 0.15f;
                        if (hasBit) { bitSound.stop(); bitSound.play(); }
                        float ct = getSongTime(music, songClock);
                        int bi = -1; float bd = 999;
                        for (int i = 0; i < (int)notes.size(); i++) {
                            if (!notes[i].alive || notes[i].type != it) continue;
                            float d = fabs(notes[i].hitT - ct); if (d < bd) { bd = d; bi = i; }
                        }
                        bool hit = false;
                        if (bi != -1) {
                            if (bd <= WIN_PERFECT) { notes[bi].alive = false; perfectCount++; int add = 150 + combo * 5; totalScore += add; stgScore += add; combo++; maxCombo = max(maxCombo, combo); judge = makeJudge("PERFECT"); hit = true; }
                            else if (bd <= WIN_GOOD) { notes[bi].alive = false; goodCount++;  int add = 100 + combo * 3; totalScore += add; stgScore += add; combo++; maxCombo = max(maxCombo, combo); judge = makeJudge("GOOD"); hit = true; }
                        }
                        if (!hit) { combo = 0; missCount++; life--; judge = makeJudge("MISS"); if (life <= 0) { music.stop(); scene = Scene::Over; } }
                    }
                }
            }
            else if (scene == Scene::Clear) {
                if (ev->is<sf::Event::KeyPressed>()) {
                    if (hasButton) {
                        buttonSound.play();
                    }
                    stg++;
                    beginStage();
                }
            }
            else if (scene == Scene::Final) {
                if (ev->is<sf::Event::KeyPressed>()) {
                    if (hasButton) {
                        buttonSound.play();
                    }

                    // Hard(3)를 클리어한 경우에만
                    // TokTok 스테이지 자체를 성공으로 끝낸다.
                    if (diff == 3)
                    {
                        cleared = true;
                        done = true;
                        window.close();
                    }
                    else
                    {
                        // Easy(1)는 통과로 인정하지 않음.
                        // 다시 난이도 선택 화면으로 보낸다.
                        scene = Scene::Select;
                    }
                }
            }

            else if (scene == Scene::Over) {
                if (!retryPending) {
                    if (auto* k = ev->getIf<sf::Event::KeyPressed>()) {

                        if (k->code == sf::Keyboard::Key::R) {
                            if (hasButton) {
                                buttonSound.play();
                            }
                            retryPending = true;
                            retryDelayTimer = 0.35f;
                        }

                        else if (k->code == sf::Keyboard::Key::Q) {
                            if (hasButton) {
                                buttonSound.play();
                            }
                            cleared = false;
                            done = true;
                            window.close();
                        }
                    }
                }
            }
        }

        for (int i = 0; i < 5; i++) keyFlash[i] = max(0.f, keyFlash[i] - dt);
        if (judge.timer > 0) judge.timer -= dt;

        if (scene == Scene::Over && retryPending) {
            retryDelayTimer -= dt;

            if (retryDelayTimer <= 0.f) {
                retryPending = false;
                resetGame();
            }
        }

        if (scene == Scene::Select && selectPending) {
            selectDelayTimer -= dt;

            if (selectDelayTimer <= 0.f) {
                selectPending = false;
                diff = pendingDiff;
                resetGame();
            }
        }

        if (scene == Scene::Countdown) {
            // countdown.wav는 딱 한 번만 재생
            if (!countdownStarted && cdTimer <= 3.f) {
                countdownStarted = true;

                if (hasCount) {
                    countSound.stop();
                    countSound.play();
                }
            }

            // 화면 숫자만 내려감
            if (!countdownFinished) {
                cdTimer -= dt;

                if (cdTimer <= 0.f) {
                    cdTimer = 0.f;
                    countdownFinished = true;
                    goDelayTimer = 0.90f;   // GO 보이고 0.9초 뒤 시작
                }
            }
            else {
                goDelayTimer -= dt;

                if (goDelayTimer <= 0.f) {
                    if (hasCount) {
                        countSound.stop();   // 남아 있는 countdown 사운드 끊기
                    }

                    if (musicLoaded) {
                        music.setLooping(true);
                        music.play();
                    }

                    songClock.restart();
                    scene = Scene::Play;
                }
            }
        }

        if (scene == Scene::Play) {
            float ct = getSongTime(music, songClock);
            for (auto& b : beatMap) { float ht = b.ms / 1000.f, sp = ht - NOTE_LIFE; if (!b.spawned && ct >= sp) { LaneNote n; n.type = b.type; n.hitT = ht; n.spawnT = sp; n.alive = true; notes.push_back(n); b.spawned = true; } }
            for (auto& n : notes) { if (!n.alive) continue; if (ct - n.hitT > WIN_GOOD) { n.alive = false; combo = 0; life--; judge = makeJudge("MISS"); if (life <= 0) { music.stop(); scene = Scene::Over; } } }
            notes.erase(remove_if(notes.begin(), notes.end(), [](auto& n) {return !n.alive; }), notes.end());
            if (stgScore >= targets[stg]) {
                music.stop();

                if (stg < MAX_ST) {
                    scene = Scene::Clear;
                }
                else {
                    if (hasFinalSound) {
                        finalSound.stop();
                        finalSound.play();
                    }
                    scene = Scene::Final;
                }
            }
        }

        // ============================================================
        // 렌더링
        // ============================================================
        window.clear({ 6,8,25 });
        for (int i = 0; i < 35; i++) {
            sf::CircleShape st(1.2f + (i % 3) * 0.6f);
            float al = std::clamp(100.f + sin(titleAnim * 1.8f + i * 0.7f) * 80.f, 40.f, 220.f);
            st.setFillColor({ 220,230,255,(uint8_t)al });
            st.setPosition({ 40.f + (float)((i * 83) % WIN_W),30.f + (float)((i * 61) % WIN_H) });
            window.draw(st);
        }

        if (scene == Scene::Title) {
            drawMoon(window, 1140, 80, 110); drawOrbits(window, titleAnim);
            struct SD { float x, y, r1, r2, ph; sf::Color c; };
            SD stars[] = { {610,370,18,8,0,{255,240,80,200}},{680,310,14,6,1,{100,255,140,200}},{550,320,12,5,2,{120,180,255,200}},{490,390,10,4,3,{255,160,80,180}} };
            for (auto& s : stars) { float p = 0.85f + sin(titleAnim * 2.8f + s.ph) * 0.15f; drawStar(window, s.x, s.y, s.r1 * p, s.r2 * p, s.c, titleAnim, s.ph); }
            drawOrangeChar(window, 155, 490, 38, titleAnim, 1.8f); drawPinkChar(window, 265, 475, 65, titleAnim, 0.9f); drawMainChar(window, 430, 450, 105, titleAnim);
            float bou = sin(titleAnim * 2) * 8;
            { auto ts = makeText("MUSIC TOKTOK", 82, { 60,30,90,180 }); ts.setStyle(sf::Text::Bold); auto b = ts.getLocalBounds(); ts.setPosition({ (WIN_W - b.size.x) / 2 + 5,90 + bou + 5 }); window.draw(ts); }
            { auto tt = makeText("MUSIC TOKTOK", 82, { 255,170,255 }); tt.setStyle(sf::Text::Bold); auto b = tt.getLocalBounds(); tt.setPosition({ (WIN_W - b.size.x) / 2,90 + bou }); window.draw(tt); }
            { auto s = makeText("Music TokTok Rhythm Game", 28, { 180,220,255 }); drawCentered(window, s, 210); }
            float bl = (sin(titleAnim * 3.2f) + 1) * 0.5f;
            { auto p = makeText("PRESS ANY KEY", 30, { 255,255,255,(uint8_t)(90 + bl * 165) }); drawCentered(window, p, 615); }
        }
        else if (scene == Scene::Select) {
            { auto t = makeText("SELECT DIFFICULTY", 54); drawCentered(window, t, 110); }
            struct Opt { float y; const char* s; sf::Color c; };
            Opt opts[] = { {250,"1. EASY",{120,255,140}},{350,"2. NORMAL",{255,220,80}},{450,"3. HARD",{255,110,110}} };
            for (auto& o : opts) {
                sf::RectangleShape box({ 420,72 }); box.setPosition({ (WIN_W - 420.f) / 2,o.y }); box.setFillColor({ 20,22,45 }); box.setOutlineThickness(3); box.setOutlineColor(o.c); window.draw(box);
                auto t = makeText(o.s, 28, o.c); auto b = t.getLocalBounds(); t.setPosition({ (WIN_W - b.size.x) / 2,o.y + 18 }); window.draw(t);
            }
        }
        else {
            bool anyFlash = false; for (int i = 0; i < 5; i++) if (keyFlash[i] > 0) anyFlash = true;
            drawHUD(window, modeName(diff), stg, totalScore, stgScore, targets[stg], combo, maxCombo, life, titleAnim);

            if (scene == Scene::Countdown) {
                // 배경 레인 (흐릿)
                for (int i = 0; i < 6; i++) { sf::RectangleShape s({ (float)WIN_W,1.f }); s.setPosition({ 0,LANE_Y - 42 + i * 17 }); s.setFillColor({ 70,90,170,(uint8_t)(6 + i * 4) }); window.draw(s); }
                sf::RectangleShape ln({ 960,3 }); ln.setPosition({ 145,LANE_Y }); ln.setFillColor({ 55,75,140,120 }); window.draw(ln);
                drawHitZone(window, TARGET_X, LANE_Y, titleAnim, false);
                float df[5] = {}; drawKeyGuide(window, df, titleAnim);
                sf::RectangleShape ov({ (float)WIN_W,(float)WIN_H }); ov.setFillColor({ 0,0,0,120 }); window.draw(ov);

                float t = cdTimer; string cs; sf::Color cc; float pf = 0;
                if (t > 3) { cs = "READY"; pf = 1 - (t - 3); cc = { 180,220,255 }; }
                else if (t > 2) { cs = "3"; pf = 1 - (t - 2); cc = { 255,180,80 }; }
                else if (t > 1) { cs = "2"; pf = 1 - (t - 1); cc = { 255,120,120 }; }
                else { cs = (t > 0) ? "1" : "GO!"; pf = (t > 0) ? (1 - t) : 1; cc = (t > 0) ? sf::Color(120, 255, 140) : sf::Color(255, 230, 60); }

                float scIn = 1 + (1 - pf) * 0.5f, alV = (pf < 0.8f) ? 1 : (1 - pf) / 0.2f;
                if (cs == "GO!" || t <= 0) { scIn = 1; alV = 1; }
                unsigned fsize = (cs == "READY" || cs == "GO!") ? 100 : 140;
                unsigned fsz = max(10u, (unsigned)(fsize * scIn));
                { auto sh = makeText(cs, fsz, { 0,0,0,(uint8_t)(alV * 120) }); sh.setStyle(sf::Text::Bold); auto b = sh.getLocalBounds(); sh.setPosition({ (WIN_W - b.size.x) / 2 + 6,260 + 6 }); window.draw(sh); }
                { auto ct = makeText(cs, fsz, { cc.r,cc.g,cc.b,(uint8_t)(alV * 255) }); ct.setStyle(sf::Text::Bold); drawCentered(window, ct, 260); }
                { auto mi = makeText(modeName(diff) + "  STAGE " + to_string(stg), 28, { 180,200,255,180 }); drawCentered(window, mi, 430); }
                int dotsL = (t > 3) ? 3 : (t > 2) ? 2 : (t > 1) ? 1 : 0;
                for (int d = 0; d < 3; d++) { sf::CircleShape dot(10, 20); dot.setOrigin({ 10,10 }); dot.setFillColor(d < dotsL ? sf::Color(255, 200, 80, 220) : sf::Color(80, 80, 100, 120)); dot.setPosition({ WIN_W / 2.f - 30 + d * 30.f,490 }); window.draw(dot); }
            }
            else if (scene == Scene::Play) {
                for (int i = 0; i < 6; i++) { sf::RectangleShape s({ (float)WIN_W,1.f }); s.setPosition({ 0,LANE_Y - 42 + i * 17 }); s.setFillColor({ 70,90,170,(uint8_t)(6 + i * 4) }); window.draw(s); }
                sf::RectangleShape ln({ 960,3 }); ln.setPosition({ 145,LANE_Y }); ln.setFillColor({ 55,75,140,170 }); window.draw(ln);
                drawHitZone(window, TARGET_X, LANE_Y, titleAnim, anyFlash);

                float ct = getSongTime(music, songClock);
                for (auto& n : notes) {
                    if (!n.alive) continue;
                    float ratio = std::clamp((ct - n.spawnT) / NOTE_LIFE, 0.f, 1.15f);
                    float x = SPAWN_X + (TARGET_X - SPAWN_X) * ratio;
                    drawNote(window, n.type, x, LANE_Y);
                }
                if (judge.timer > 0) {
                    float fr = judge.timer / 0.7f;
                    auto jt = makeText(judge.txt, max(10u, (unsigned)(48 * (1 + (1 - fr) * 0.12f))), { judge.col.r,judge.col.g,judge.col.b,(uint8_t)(fr * 255) });
                    jt.setStyle(sf::Text::Bold); drawCentered(window, jt, 130);
                }
                drawKeyGuide(window, keyFlash, titleAnim);
                if (musicFail) { auto f = makeText("MUSIC LOAD FAIL  -  wav 파일을 exe 폴더에", 15, { 255,120,120 }); auto b = f.getLocalBounds(); f.setPosition({ (WIN_W - b.size.x) / 2,700 }); window.draw(f); }
            }
            else if (scene == Scene::Clear) {
                for (int i = 0; i < 6; i++) { float p = 0.8f + sin(titleAnim * 3 + i) * 0.2f; drawStar(window, 200 + i * 160.f, 360, 22 * p, 10 * p, { 255,220,80,200 }, titleAnim, (float)i); }
                { auto t = makeText("STAGE " + to_string(stg) + " CLEAR!", 62, { 120,255,140 }); t.setStyle(sf::Text::Bold); drawCentered(window, t, 240); }
                { auto t = makeText("Press Any Key For Next Stage", 28); drawCentered(window, t, 350); }
            }
            else if (scene == Scene::Final) {
                for (int i = 0; i < 8; i++) { float p = 0.8f + sin(titleAnim * 3.5f + i) * 0.2f; drawStar(window, 100 + i * 145.f, 340, 26 * p, 11 * p, { 255,220,80,220 }, titleAnim, i * 0.7f); }
                { auto t = makeText("FINAL CLEAR!", 68, { 255,220,80 }); t.setStyle(sf::Text::Bold); drawCentered(window, t, 200); }
                { auto t = makeText("TOTAL SCORE : " + to_string(totalScore), 28); drawCentered(window, t, 320); }
                { auto t = makeText("MAX COMBO : " + to_string(maxCombo), 28); drawCentered(window, t, 365); }
                { auto t = makeText("Press Any Key To Return Title", 28); drawCentered(window, t, 455); }
            }
            else if (scene == Scene::Over) {
                { auto t = makeText("GAME OVER", 68, { 255,90,90 }); t.setStyle(sf::Text::Bold); drawCentered(window, t, 190); }
                { auto t = makeText("FAILED STAGE  :  " + to_string(stg), 26, { 220,220,220 }); drawCentered(window, t, 305); }
                { auto t = makeText("TOTAL SCORE  :  " + to_string(totalScore), 26, { 220,220,220 }); drawCentered(window, t, 348); }
                { auto t = makeText("MAX COMBO  :  " + to_string(maxCombo), 26, { 220,220,220 }); drawCentered(window, t, 391); }
                float bl = (sin(titleAnim * 3) + 1) * 0.5f;
                float mid = WIN_W / 2.f, btnY = 475;
                { auto t = makeText("[ R ]  RESTART", 26, { 120,255,140,(uint8_t)(170 + bl * 85) }); t.setStyle(sf::Text::Bold); auto b = t.getLocalBounds(); t.setPosition({ mid - 220 - b.size.x / 2.f,btnY }); window.draw(t); }
                { auto t = makeText("[ Q ]  EXIT", 26, { 255,140,140,(uint8_t)(170 + bl * 85) }); t.setStyle(sf::Text::Bold); auto b = t.getLocalBounds(); t.setPosition({ mid + 220 - b.size.x / 2.f,btnY }); window.draw(t); }
            }
        }

        window.display();
        if (done)
            break;
    }

    // ----------------------
// 결과 판단
// ----------------------
    if (scene == Scene::Final)
    {
        cleared = true;
    }
    else if (scene == Scene::Over)
    {
        cleared = false;
    }

    StageSummary out;
    out.stageName = L"Music TokTok";
    out.result = cleared ? StageResultType::Clear : StageResultType::GameOver;
    out.score = totalScore;
    out.maxCombo = maxCombo;
    out.perfect = perfectCount;
    out.good = goodCount;
    out.miss = missCount;
    return out;
}
}