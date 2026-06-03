/*
 * ================================================================
 *  rhythm_game.cpp
 *  Visual Studio: 새 빈 C++ 프로젝트 -> 이 파일 추가 -> 빌드 -> 실행
 *  외부 라이브러리 없음 (Windows API 전용)
 *
 *  [조작키]  A S D J K L   /   ESC = 종료
 *  [판정]    PERFECT ±60ms  +500점
 *            GOOD    ±120ms +100점
 *            MISS    판정 범위 초과 or 막누르기 → 목숨 -1
 *
 *  [버그 수정 내역]
 *   Bug1: PERFECT 거의 안 터짐
 *         → 정수 y 비교 제거, ms 기반 judge_ms 도입
 *   Bug2: 맞게 쳤는데 MISS 동시 발생
 *         → hit_this_frame[] 플래그로 같은 프레임 중복 방지
 *   Bug3: 빠른 연타 시 입력 씹힘
 *         → GetAsyncKeyState 0x0001(토글) 로 just_pressed[] 분리
 *
 *  [노래 기반 노트]
 *   mp3/wav 를 채팅에 올려주시면 BPM 분석 후
 *   BuildNotes() 안의 DATA[][] 를 교체해드립니다.
 * ================================================================
 */

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <vector>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include <ctime>
#include "AllGames.h"
#include "CommonTypes.h"

using namespace std;
using namespace std::chrono;

namespace TreasureNoteStage{
  
static int g_lastScore = 0;
static int g_lastPerfect = 0;
static int g_lastGood = 0;
static int g_lastMiss = 0;
static int g_lastMaxCombo = 0;
// ================================================================
//  [1] 화면 / 레이아웃 상수
//      이 블록의 값만 바꾸면 전체 레이아웃이 자동 조정됩니다.
// ================================================================

static const int SCREEN_W = 130;   // 콘솔 가로 (cols)
static const int SCREEN_H = 45;    // 콘솔 세로 (lines)

static const int LANE_COUNT = 6;    // 레인 수 (A S D J K L)
static const int MAX_LIVES = 3;    // 목숨 수

// ── 판정 허용 범위 (ms) ─────────────────────────────────────────
// 노트의 정확한 판정 시각(judge_ms)으로부터 얼마나 오차를 허용할지.
// 값을 크게 할수록 판정이 쉬워집니다.
static const int JUDGE_PERFECT_MS = 160;  // ±160ms → PERFECT
static const int JUDGE_GOOD_MS = 300;  // ±300ms → GOOD

// ── 막누르기 패널티 설정 ─────────────────────────────────────────
// 가장 가까운 노트가 이 ms 이상 멀리 있을 때 키를 누르면 MISS
static const int PRESS_MISS_MS = 450;     // 여유있게
// 같은 레인에서 MISS 패널티 후 이 시간(ms) 동안 재패널티 방지
static const int MISS_COOLDOWN = 400;

// ── 게임 영역 Y 좌표 ─────────────────────────────────────────────
static const int GAME_TOP = 4;             // 레인 시작 y (목숨 박스 아래)
static const int GAME_BOT = SCREEN_H - 3; // 레인 끝 y  = 42

// ── 판정선: 2줄로 구성해 가시성 확보 ────────────────────────────
//   JUDGE_TOP = 위쪽 선 (===)  → 여기 들어오면 판정 범위
//   JUDGE_BOT = 아래쪽 선 (===) → 노트가 여기를 넘으면 MISS
//   노트의 정확한 판정 기준 y = JUDGE_TOP + 1  (두 선 사이 중앙)
static const int JUDGE_TOP = GAME_BOT - 5; // = 37  위쪽 판정선
static const int JUDGE_BOT = GAME_BOT - 3; // = 39  아래쪽 판정선
static const int JUDGE_MID = JUDGE_TOP + 1; // = 38  실제 판정 기준 y

// ── 레인 배치 ───────────────────────────────────────────────────
static const int LANE_W = 18;                                    // 레인 폭 (문자 수)
static const int LANE_OFF = (SCREEN_W - LANE_W * LANE_COUNT) / 2; // 첫 레인 시작 x = 11
static const int HUD_X = LANE_OFF + LANE_W * LANE_COUNT + 2;   // HUD 시작 x  = 121

// 노트가 GAME_TOP → JUDGE_MID 까지 이동하는 칸 수
static const int TRAVEL_ROWS = JUDGE_MID - GAME_TOP; // = 34

// 속도 (ms/frame). 클수록 느려짐.  SLOW=80  NORMAL=55  FAST=35
static int g_frame_ms = 55;

// 난이도 (Easy = 0, Hard = 1)
static int g_diff_level = 0;

// 레인 i 의 왼쪽 벽 x 좌표 반환
static inline int LaneX(int i) { return LANE_OFF + LANE_W * i; }

enum GameMode { MODE_RANDOM = 0, MODE_MUSIC = 1 };
static GameMode g_current_mode = MODE_RANDOM;

#define JUDGE_MISS    0
#define JUDGE_PERFECT 1
#define JUDGE_GOOD    2


// ================================================================
//  [2] 더블 버퍼링
//      화면을 두 개의 오프스크린 버퍼에 번갈아 그린 뒤
//      완성된 버퍼만 화면에 표시 → 깜빡임 방지
// ================================================================

static HANDLE g_buf[2] = {NULL, NULL}; // 0번, 1번 버퍼 핸들
static int    g_idx = 0; // 현재 쓰기 중인 버퍼 인덱스

// 버퍼 2개를 생성하고 커서 숨기기 / 크기 설정
static void InitBuffers()
{
    for (int i = 0; i < 2; i++) {
        // 텍스트 모드 콘솔 버퍼 생성
        g_buf[i] = CreateConsoleScreenBuffer(
            GENERIC_READ | GENERIC_WRITE, 0, NULL,
            CONSOLE_TEXTMODE_BUFFER, NULL);

        // 커서 비표시 (깜빡임 제거)
        CONSOLE_CURSOR_INFO cci; cci.dwSize = 1; cci.bVisible = FALSE;
        SetConsoleCursorInfo(g_buf[i], &cci);

        // 버퍼 크기를 SCREEN_W × SCREEN_H 로 설정
        COORD sz = { (SHORT)SCREEN_W, (SHORT)SCREEN_H };
        SetConsoleScreenBufferSize(g_buf[i], sz);

        // 창 표시 영역을 버퍼 전체로 설정
        SMALL_RECT rc = { 0,0,(SHORT)(SCREEN_W - 1),(SHORT)(SCREEN_H - 1) };
        SetConsoleWindowInfo(g_buf[i], TRUE, &rc);
    }
}

// 현재 쓰기 버퍼에 ASCII 문자열 출력
static void BufPrint(int x, int y, const char* str)
{
    if (y < 0 || y >= SCREEN_H || x < 0 || x >= SCREEN_W) return; // 범위 초과 방어
    DWORD w; COORD pos = { (SHORT)x,(SHORT)y };
    SetConsoleCursorPosition(g_buf[g_idx], pos);
    int slen = (int)strlen(str);
    if (slen > SCREEN_W - x) slen = SCREEN_W - x; // 화면 밖으로 넘치지 않도록 자르기
    WriteConsoleA(g_buf[g_idx], str, (DWORD)slen, &w, NULL);
}

// 현재 쓰기 버퍼에 유니코드 문자열 출력 (하트 ♥♡ 등에 사용)
static void BufPrintW(int x, int y, const wchar_t* ws, int wlen)
{
    if (y < 0 || y >= SCREEN_H || x < 0 || x >= SCREEN_W) return;
    DWORD w; COORD pos = { (SHORT)x,(SHORT)y };
    SetConsoleCursorPosition(g_buf[g_idx], pos);
    WriteConsoleW(g_buf[g_idx], ws, (DWORD)wlen, &w, NULL);
}

// 현재 쓰기 버퍼를 공백으로 전부 지우기
// ★ FillConsoleOutputCharacterA(문자 지우기) +
//    FillConsoleOutputAttribute(색상 초기화) 를 둘 다 호출해야
//    색상 잔상이 남지 않습니다.
static void BufClear()
{
    COORD o = { 0,0 }; DWORD w;
    int total = SCREEN_W * SCREEN_H;
    // 문자를 공백으로 초기화
    FillConsoleOutputCharacterA(g_buf[g_idx], ' ', total, o, &w);
    // 색상 속성을 기본값(흰 글자 + 검정 배경 = 7)으로 초기화
    // 이걸 안 하면 이전 프레임 색상이 잔상으로 남음
    FillConsoleOutputAttribute(g_buf[g_idx], 7, total, o, &w);
}

// 현재 쓰기 버퍼를 화면에 표시하고 인덱스를 반전 (0↔1)
static void SwapBuffer()
{
    SetConsoleActiveScreenBuffer(g_buf[g_idx]);
    g_idx ^= 1; // XOR 로 0→1, 1→0 토글
}


// ================================================================
//  [3] Note 구조체
//      ms 기반 판정:  spawn_ms 에 생성, judge_ms 에 정확히 판정선 도달
//      화면 y 는 두 시각 사이를 선형 보간해 매 프레임 계산
// ================================================================

struct Note {
    int  lane;       // 레인 번호 0~5  (A=0 S=1 D=2 J=3 K=4 L=5)
    int  spawn_ms;   // 이 게임 시각(ms)에 y=GAME_TOP 에서 출발
    int  judge_ms;   // 이 게임 시각(ms)에 정확히 JUDGE_MID 에 도달
    int  y;          // 현재 화면 y 좌표 (렌더링 전용)
    bool active;     // true = 화면에 등장해 움직이는 중
    bool judged;     // true = 판정 완료 (제거됨)
    int  state;      // 0=대기 1=PERFECT 2=GOOD 3=MISS

    // --- 롱 노트 전용 변수 추가 ---
    bool is_long;       // true면 롱 노트
    int  duration_ms;   // 롱 노트의 길이 (ms)
    bool tail_judged;   // 꼬리(끝점) 판정 완료 여부
    int  tail_y;        // 꼬리의 현재 화면 y 좌표

    Note(int l, int s, int travel_ms, bool isL = false, int dur = 0)
        : lane(l), spawn_ms(s),
        judge_ms(s + travel_ms), // 생성 시각 + 이동 시간 = 판정 도달 시각
        y(GAME_TOP), active(false), judged(false), state(0),
        is_long(isL), duration_ms(dur), tail_judged(false), tail_y(GAME_TOP) {
    }
};

struct Song {
    const char* title;    // 메뉴에 표시될 이름
    const char* filename; // 실제 재생할 파일명 (예: "music1.wav")
    int bpm;              // 노트를 생성할 기준 BPM
};

static vector<Song> g_song_list = {
    { "Canned Heat - Jamiroquai", "Canned_Heat.wav", 128, },
    { "The Things We Could Share - Groove Armada", "The_Things_We_Could_Share.wav", 90 },
    {"Billie Jean - Michael Jackson", "Billie_Jean.wav", 90}
};
static int g_selected_song_idx = 0;
// ================================================================
//  [4] 노트 데이터
//      DATA[i] = { spawn_ms, lane }
//      spawn_ms : 노트가 화면 위에 처음 나타나는 게임 시각 (ms)
//      lane     : 0=A 1=S 2=D 3=J 4=K 5=L
//
//      ★ 노래 파일(mp3/wav)을 올려주시면 이 DATA를 교체해드립니다.
// ================================================================

static vector<Note> BuildNotes()
{
    int travel_ms = TRAVEL_ROWS * g_frame_ms;
    vector<Note> v;
    srand((unsigned int)time(NULL));

    // [모드 공통] 레인 점유 상태 확인용 배열
    int lane_busy_until[6] = { 0 };

    // -----------------------------------------------------------
    // [CASE 1] RANDOM MODE (g_current_mode == 0)
    // -----------------------------------------------------------
    if (g_current_mode == 0) 
    {
        int current_ms = 2000;
        int total_duration = 60000;

        while (current_ms < total_duration)
        {
            // 난이도별 설정: 0(EASY), 1(MEDIUM), 2(HARD)
            int double_prob = (g_diff_level == 2) ? 30 : (g_diff_level == 1 ? 20 : 10);
            int note_count = (rand() % 100 < double_prob) ? 2 : 1;
            bool used_in_this_beat[6] = { false };

            for (int i = 0; i < note_count; i++) {
                int lane = -1;
                for (int try_cnt = 0; try_cnt < 15; try_cnt++) {
                    // EASY, MEDIUM은 1~4번 레인 / HARD는 0~5번 전 레인
                    int cand = (g_diff_level == 2) ? (rand() % 6) : (1 + rand() % 4);
                    if (!used_in_this_beat[cand] && current_ms > lane_busy_until[cand]) {
                        lane = cand; break;
                    }
                }

                if (lane != -1) {
                    bool isLong = (rand() % 100 < 15);
                    int duration = isLong ? (500 + rand() % 800) : 0;
                    v.push_back(Note(lane, current_ms, travel_ms, isLong, duration));
                    lane_busy_until[lane] = current_ms + duration + 150;
                    used_in_this_beat[lane] = true;
                }
            }

            // [MEDIUM 핵심] 박자 간격: MEDIUM은 HARD처럼 촘촘하게 (250~500ms)
            int gap = (g_diff_level >= 1) ? (250 + rand() % 250) : (500 + rand() % 400);
            current_ms += gap;
        }
    }
    // -----------------------------------------------------------
    // [CASE 2] MUSIC MODE (g_current_mode = 1)
    // -----------------------------------------------------------
    else 
    {
        // "Canned Heat" 전용 수동/반자동 채보
        if (g_selected_song_idx == 0) 
        {
            const double BEAT = 60000.0 / g_song_list[g_selected_song_idx].bpm;
            int current_ms = 3000;
            int end_ms = 33000;
            int note_count = 0;

            while (current_ms < end_ms) {
                int pattern_type = (note_count % 16);

                // [수정] 난이도별 설정
                // 0: EASY(70%), 1: MEDIUM(100%), 2: HARD(90%)
                int chance = (g_diff_level == 1) ? 100 : (g_diff_level == 2 ? 90 : 70);

                bool used_this_time[6] = { false };

                if (rand() % 100 < chance) {
                    int lane = -1;

                    // [수정] 난이도별 레인 범위 결정
                    // EASY, MEDIUM은 1~4번 레인 / HARD는 0~5번 레인
                    int start_l = (g_diff_level == 2) ? 0 : 1;
                    int range_l = (g_diff_level == 2) ? 6 : 4;

                    for (int try_cnt = 0; try_cnt < 10; try_cnt++) {
                        int cand;
                        if (g_diff_level == 2) { // HARD
                            cand = (pattern_type < 8) ? rand() % 6 : (note_count % 6);
                        }
                        else { // EASY, MEDIUM
                            cand = 1 + (rand() % 4);
                        }

                        if (current_ms > lane_busy_until[cand] && !used_this_time[cand]) {
                            lane = cand;
                            break;
                        }
                    }

                    if (lane != -1) {
                        // 32박자마다 롱노트
                        bool isLong = (note_count % 32 == 0);
                        int duration = isLong ? (int)(BEAT * 1.5) : 0;

                        v.push_back(Note(lane, current_ms, travel_ms, isLong, duration));
                        used_this_time[lane] = true;
                        if (isLong) lane_busy_until[lane] = current_ms + duration + 100;

                        // [수정] 동시치기 생성 (MEDIUM은 15% 확률, HARD는 25% 확률)
                        int double_prob = (g_diff_level == 2) ? 25 : (g_diff_level == 1 ? 15 : 0);
                        if (!isLong && rand() % 100 < double_prob) {
                            int d_lane = -1;
                            for (int d_try = 0; d_try < 10; d_try++) {
                                int d_cand = start_l + (rand() % range_l);
                                if (d_cand != lane && !used_this_time[d_cand] && current_ms > lane_busy_until[d_cand]) {
                                    d_lane = d_cand;
                                    break;
                                }
                            }
                            if (d_lane != -1) {
                                v.push_back(Note(d_lane, current_ms, travel_ms, false, 0));
                                used_this_time[d_lane] = true;
                            }
                        }
                    }
                }

                // [수정] 하드 모드 전용 8분 음표(엇박)는 HARD(2)에서만 작동하도록 변경
                if (g_diff_level == 2 && (note_count % 4 == 3) && (rand() % 100 < 40)) {
                    int off_ms = current_ms + (int)(BEAT / 2);
                    int off_lane = -1;
                    for (int o_try = 0; o_try < 10; o_try++) {
                        int o_cand = rand() % 6;
                        if (off_ms > lane_busy_until[o_cand]) {
                            off_lane = o_cand;
                            break;
                        }
                    }
                    if (off_lane != -1) {
                        v.push_back(Note(off_lane, off_ms, travel_ms, false, 0));
                    }
                    current_ms += (int)BEAT;
                }
                else {
                    current_ms += (int)BEAT;
                }
                note_count++;
            }
        }
        if (g_selected_song_idx == 1) // Groove Armada - The Things We Could Share
        {
            // BPM 90 기준: 1박자 = 666ms
            const double BEAT = 60000.0 / g_song_list[g_selected_song_idx].bpm;
            int current_ms = 3000;
            int end_ms = 33000;
            int note_count = 0;

            while (current_ms < end_ms) {
                bool used_this_time[6] = { false };

                // [난이도별 확률 설정] 
                // EASY(0): 70%, MEDIUM(1): 100% (빈틈 없음), HARD(2): 95%
                int chance = (g_diff_level == 1) ? 100 : (g_diff_level == 2 ? 95 : 70);

                if (rand() % 100 < chance) {
                    int lane = -1;
                    // [레인 범위 설정] EASY, MEDIUM은 1~4번 / HARD는 0~5번
                    int start_l = (g_diff_level == 2) ? 0 : 1;
                    int range_l = (g_diff_level == 2) ? 6 : 4;

                    for (int try_cnt = 0; try_cnt < 10; try_cnt++) {
                        int cand = start_l + (rand() % range_l);
                        if (current_ms > lane_busy_until[cand]) {
                            lane = cand; break;
                        }
                    }

                    if (lane != -1) {
                        // 8박자마다 롱노트 (MEDIUM은 밀도를 위해 조금 더 짧게 설정 가능)
                        bool isLong = (note_count % 8 == 0);
                        int duration = isLong ? (int)(BEAT * 0.8) : 0;

                        v.push_back(Note(lane, current_ms, travel_ms, isLong, duration));
                        used_this_time[lane] = true;
                        if (isLong) lane_busy_until[lane] = current_ms + duration + 100;

                        // [보통/어려움 공통] 동시치기 (박자에 맞춰 풍성하게)
                        // 4박자 중 2번째 박자(엇박 지점)에서 발생
                        if (g_diff_level >= 1 && (note_count % 4 == 2)) {
                            int d_lane = -1;
                            for (int d_try = 0; d_try < 5; d_try++) {
                                int d_cand = start_l + (rand() % range_l);
                                if (!used_this_time[d_cand] && current_ms > lane_busy_until[d_cand]) {
                                    d_lane = d_cand; break;
                                }
                            }
                            if (d_lane != -1) {
                                v.push_back(Note(d_lane, current_ms, travel_ms, false, 0));
                                used_this_time[d_lane] = true;
                            }
                        }
                    }
                }

                // [하드 모드(2) 전용] 16분 음표 '따닥' 연타 (트릴)
                // 보통 난이도에서는 손가락 과부하 방지를 위해 제거하고 HARD에서만 나오게 설정
                if (g_diff_level == 2 && (note_count % 4 == 0)) {
                    int trill_ms = current_ms + (int)(BEAT / 4);
                    int trill_lane = (rand() % 6);
                    if (trill_ms > lane_busy_until[trill_lane]) {
                        v.push_back(Note(trill_lane, trill_ms, travel_ms, false, 0));
                    }
                }

                // [이지 모드(0) 전용] 허전함 방지용 8분 음표
                if (g_diff_level == 0 && (note_count % 2 == 1) && (rand() % 100 < 30)) {
                    int easy_off_ms = current_ms + (int)(BEAT / 2);
                    int easy_lane = 1 + (rand() % 4);
                    if (easy_off_ms > lane_busy_until[easy_lane]) {
                        v.push_back(Note(easy_lane, easy_off_ms, travel_ms, false, 0));
                    }
                }

                current_ms += (int)BEAT;
                note_count++;
            }
        }
        if (g_selected_song_idx == 2) // Michael Jackson - Billie Jean
        {
            // BPM 117: 1박자 = 약 512ms
            const double BEAT = 60000.0 / g_song_list[g_selected_song_idx].bpm;
            int current_ms = 3000;
            int end_ms = 33000;
            int note_count = 0;

            while (current_ms < end_ms) {
                bool used_this_time[6] = { false };

                // [수정 1] 섹션 구분 (인트로/중반/후반)
                // 0~32박자: 인트로, 33~: 본격적인 보컬/베이스
                int section = (note_count / 32);

                // 난이도별 확률
                int chance = (g_diff_level == 1) ? 100 : (g_diff_level == 2 ? 95 : 70);

                if (rand() % 100 < chance) {
                    int lane = -1;
                    int start_l = (g_diff_level == 2) ? 0 : 1;
                    int range_l = (g_diff_level == 2) ? 6 : 4;

                    // [수정 2] '규칙적임'을 깨는 변칙 레인 배치
                    // 박자 위치(0,1,2,3)에 따라 특정 악기의 느낌을 부여
                    int beat_pos = note_count % 4;

                    for (int try_cnt = 0; try_cnt < 10; try_cnt++) {
                        int cand;
                        if (beat_pos == 0) { // 1박자: 강한 킥 드럼 (주로 1, 2번 레인)
                            cand = start_l + (rand() % 2);
                        }
                        else if (beat_pos == 2) { // 3박자: 베이스 라인 변화 (주로 2, 3번 레인)
                            cand = start_l + 1 + (rand() % 2);
                        }
                        else { // 2, 4박자: 스네어와 하이햇 (주로 3, 4번 레인)
                            cand = start_l + (range_l / 2) + (rand() % (range_l - range_l / 2));
                        }

                        if (current_ms > lane_busy_until[cand]) {
                            lane = cand; break;
                        }
                    }

                    if (lane != -1) {
                        // [수정 3] 보컬 라인에 맞춘 롱노트 변칙화
                        // 16박자마다 오던 롱노트를 섹션에 따라 8~24박자 사이로 변동성 부여
                        bool isLong = (note_count % (16 + (section % 2 == 0 ? 8 : 0)) == 0);
                        int duration = isLong ? (int)(BEAT * 1.2) : 0;

                        v.push_back(Note(lane, current_ms, travel_ms, isLong, duration));
                        used_this_time[lane] = true;
                        if (isLong) lane_busy_until[lane] = current_ms + duration + 100;

                        // [수정 4] 보통 난이도 이상 동시치기 (규칙성 완화)
                        // 매 2, 4박자에 무조건 나오던 것을 80% 확률로 섞어서 가끔 비워줌
                        if (g_diff_level >= 1 && (beat_pos == 1 || beat_pos == 3)) {
                            if (rand() % 100 < 80) {
                                int d_lane = start_l + (rand() % range_l);
                                if (d_lane != lane && !used_this_time[d_lane] && current_ms > lane_busy_until[d_lane]) {
                                    v.push_back(Note(d_lane, current_ms, travel_ms, false, 0));
                                    used_this_time[d_lane] = true;
                                }
                            }
                        }
                    }
                }

                // [수정 5] 보통(1) 난이도에도 아주 가끔 '엇박' 추가 (리듬감 강화)
                // 16박자 중 마지막 엇박자에 30% 확률로 노트 추가 (보통 난이도용 엇박)
                if (g_diff_level == 1 && (note_count % 16 == 15) && (rand() % 100 < 30)) {
                    int off_ms = current_ms + (int)(BEAT / 2);
                    int off_lane = 1 + (rand() % 4);
                    if (off_ms > lane_busy_until[off_lane]) {
                        v.push_back(Note(off_lane, off_ms, travel_ms, false, 0));
                    }
                }

                // 하드 모드 전용 하이햇은 기존 로직 유지하되 범위 체크 강화
                if (g_diff_level == 2 && (rand() % 100 < 45)) {
                    int off_ms = current_ms + (int)(BEAT / 2);
                    int off_lane = rand() % 6;
                    if (off_ms > lane_busy_until[off_lane]) {
                        v.push_back(Note(off_lane, off_ms, travel_ms, false, 0));
                    }
                }

                current_ms += (int)BEAT;
                note_count++;
            }
        }
        // 그 외 다른 곡이 있다면 여기에 추가 가능
    }

    return v;
}


// ================================================================
//  [5] 판정 메시지 (PERFECT! / GOOD / MISS)
//      각 레인 위에 일정 프레임 동안 표시 후 자동 소멸
// ================================================================

struct JudgeMsg { int lane, timer; char text[12]; };
static vector<JudgeMsg> g_msgs;

// 특정 레인에 메시지 추가 (같은 레인이면 갱신)
static void AddMsg(int lane, const char* txt, int frames)
{
    // 같은 레인 메시지가 이미 있으면 내용/타이머만 갱신
    for (int i = 0; i < (int)g_msgs.size(); i++) {
        if (g_msgs[i].lane == lane) {
            g_msgs[i].timer = frames;
            strncpy(g_msgs[i].text, txt, 11); g_msgs[i].text[11] = '\0';
            return;
        }
    }
    // 없으면 새로 추가
    JudgeMsg m; m.lane = lane; m.timer = frames;
    strncpy(m.text, txt, 11); m.text[11] = '\0';
    g_msgs.push_back(m);
}


// ================================================================
//  [6] 렌더링 함수들
// ================================================================

// ── (6-1) 왼쪽 위 목숨 하트 표시 ─────────────────────────────────
//    유니코드 U+2665(♥ 채움) / U+2661(♡ 빈) 을 WriteConsoleW 로 출력
static void DrawLives(int lives)
{
    // ASCII 박스 테두리
    BufPrint(0, 0, "+----------------------+");
    BufPrint(0, 1, "|                      |");
    BufPrint(0, 2, "+----------------------+");

    // 유니코드 하트 문자열 조립
    wchar_t ws[32]; int wi = 0;
    ws[wi++] = L'|'; ws[wi++] = L' ';
    ws[wi++] = L'L'; ws[wi++] = L'I'; ws[wi++] = L'V';
    ws[wi++] = L'E'; ws[wi++] = L'S'; ws[wi++] = L':'; ws[wi++] = L' ';
    for (int i = 0; i < MAX_LIVES; i++) {
        ws[wi++] = (i < lives) ? L'\u2665' : L'\u2661'; // 남은 목숨=♥, 소진=♡
        ws[wi++] = L' ';
    }
    ws[wi++] = L'|'; ws[wi] = L'\0';
    BufPrintW(0, 1, ws, wi); // 유니코드 출력
}

// ── (6-2) 레인 테두리 + 이중 판정선 + 키 레이블 ──────────────────
//    판정선을 JUDGE_TOP / JUDGE_BOT 2줄로 그려 범위 가시화
static void DrawBorder()
{
    int left = LANE_OFF;
    int total = LANE_W * LANE_COUNT; // = 108

    // 게임 영역 상단 / 하단 가로선
    {
        char h[200]; h[0] = '+';
        for (int i = 1; i < total - 1; i++) h[i] = '-';
        h[total - 1] = '+'; h[total] = '\0';
        BufPrint(left, GAME_TOP - 1, h); // 상단선
        BufPrint(left, GAME_BOT + 1, h); // 하단선
    }

    // 레인 세로 구분선 (레인 수+1 개)
    for (int y = GAME_TOP; y <= GAME_BOT; y++)
        for (int li = 0; li <= LANE_COUNT; li++)
            BufPrint(LaneX(li), y, "|");

    // ★ 이중 판정선 ─────────────────────────────────────────────
    //   위쪽 선 (JUDGE_TOP): 판정 범위 진입 시각 표시
    //   아래쪽 선(JUDGE_BOT): 판정 범위 마감 시각 표시
    //   두 선 사이(JUDGE_MID)가 실제 판정 기준점
    {
        int jlen = total - 1; char j[200];
        for (int i = 0; i < jlen; i++) j[i] = '='; j[jlen] = '\0';
        BufPrint(left + 1, JUDGE_TOP, j); // 위쪽 판정선 ===
        BufPrint(left + 1, JUDGE_BOT, j); // 아래쪽 판정선 ===
    }

    // 두 판정선 사이 공간에 > < 로 시각적 강조 (판정 기준점 표시)
    for (int li = 0; li < LANE_COUNT; li++) {
        int cx = LaneX(li) + LANE_W / 2; // 레인 중앙 x
        BufPrint(cx - 1, JUDGE_MID, "><"); // 판정 기준 중앙 표시
    }

    // 키 레이블 (판정선 아래에 표시)
    static const char* LBL[6] = { "[A]","[S]","[D]","[J]","[K]","[L]" };
    for (int i = 0; i < LANE_COUNT; i++) {
        int cx = LaneX(i) + LANE_W / 2 - 1;
        if ((g_diff_level == 0 || g_diff_level == 1)&& (i == 0 || i == 5)) continue;
        BufPrint(cx, JUDGE_BOT + 1, LBL[i]); // 아래쪽 판정선 바로 아래
    }
}

// ── (6-3) HUD (점수 / 콤보 / 시간 / 속도) ────────────────────────
static void DrawHUD(int score, int combo, int elapsed_ms)
{
    int x = HUD_X;
    if (x + 14 >= SCREEN_W) return; // HUD 가 화면 밖이면 생략

    BufPrint(x, GAME_TOP + 0, "+-----------+");
    BufPrint(x, GAME_TOP + 1, "|  SCORE    |");
    { char b[20]; sprintf(b, "|%11d|", score); BufPrint(x, GAME_TOP + 2, b); }
    BufPrint(x, GAME_TOP + 3, "+-----------+");
    BufPrint(x, GAME_TOP + 4, "|  COMBO    |");
    { char b[20]; sprintf(b, "|%11d|", combo); BufPrint(x, GAME_TOP + 5, b); }
    BufPrint(x, GAME_TOP + 6, "+-----------+");
    BufPrint(x, GAME_TOP + 7, "|   TIME    |");
    {
        int s = elapsed_ms / 1000, ms = (elapsed_ms % 1000) / 10;
        char b[20]; sprintf(b, "| %02d : %02d   |", s, ms);
        BufPrint(x, GAME_TOP + 8, b);
    }
    BufPrint(x, GAME_TOP + 9, "+-----------+");
    BufPrint(x, GAME_TOP + 11, "|  SPEED    |");
    {
        const char* s = (g_frame_ms == 80) ? "| SLOW      |"
            : (g_frame_ms == 35) ? "| FAST      |"
            : "| NORMAL    |";
        BufPrint(x, GAME_TOP + 12, s);
    }
    BufPrint(x, GAME_TOP + 13, "+-----------+");
    BufPrint(x, GAME_TOP + 15, " ESC: Quit");
}

// ── (6-4) 노트 그리기 ─────────────────────────────────────────────
//    레인별 고유 색상으로 1줄 얇은 노트 출력
//
//    Windows 콘솔 색상 코드 (전경색):
//      9=밝파랑  10=밝초록  11=밝하늘  12=밝빨강  13=밝보라  14=밝노랑
//
//    레인별 색상: A=하늘  S=초록  D=노랑  J=빨강  K=보라  L=파랑
static const WORD LANE_COLORS[6] = {
    11,  // lane 0 (A) : 밝은 하늘색  Bright Cyan
    10,  // lane 1 (S) : 밝은 초록    Bright Green
    14,  // lane 2 (D) : 밝은 노랑    Bright Yellow
    12,  // lane 3 (J) : 밝은 빨강    Bright Red
    13,  // lane 4 (K) : 밝은 보라    Bright Magenta
     9,  // lane 5 (L) : 밝은 파랑    Bright Blue
};

// x,y 위치에서 len 칸만큼 색상 속성만 바꾸는 헬퍼
// (문자 내용은 그대로, 색상만 덮어씌움)
static void BufColor(int x, int y, int len, WORD attr)
{
    if (y < 0 || y >= SCREEN_H || x < 0 || x >= SCREEN_W) return;
    if (x + len > SCREEN_W) len = SCREEN_W - x;
    COORD pos = { (SHORT)x,(SHORT)y };
    DWORD written;
    FillConsoleOutputAttribute(g_buf[g_idx], attr, (DWORD)len, pos, &written);
}

static void DrawNotes(const vector<Note>& notes)
{
    int bw = LANE_W - 2; // 레인 내부 폭 (양쪽 벽 제외)
    char head_bar[100];
    char body_bar[100];

    // 머리 모양: [=========]
    head_bar[0] = '[';
    for (int i = 1; i < bw - 1; i++) head_bar[i] = '=';
    head_bar[bw - 1] = ']'; head_bar[bw] = '\0';

    // 몸통 모양: |         |
    body_bar[0] = '|';
    for (int i = 1; i < bw - 1; i++) body_bar[i] = ' ';
    body_bar[bw - 1] = '|'; body_bar[bw] = '\0';

    for (const auto& n : notes) {
        if (!n.active) continue;
        if (n.is_long && n.tail_judged) continue; // 롱노트 끝났으면 삭제
        if (!n.is_long && n.judged) continue;    // 일반노트 끝났으면 삭제
        int x = LaneX(n.lane) + 1;
        WORD color = LANE_COLORS[n.lane];

        if (n.is_long) {
            // 롱 노트 몸통 그리기 (꼬리부터 머리 사이를 채움)
            // n.tail_y가 n.y보다 작으므로(위쪽에 있으므로) 그 사이를 루프
            for (int ly = n.tail_y; ly <= n.y; ly++) {
                if (ly < GAME_TOP || ly > GAME_BOT) continue;

                // 판정선을 지난 부분은 그리지 않음 (눌러서 사라지는 효과)
                if (n.judged && ly > JUDGE_MID) continue;

                BufPrint(x, ly, body_bar);
                // 몸통은 배경색을 살짝 넣어 강조 (0x10는 배경 파란색 계열 예시)
                BufColor(x, ly, bw, color);
            }
            // 꼬리 부분 (윗부분)
            if (n.tail_y >= GAME_TOP && n.tail_y <= GAME_BOT) {
                BufPrint(x, n.tail_y, head_bar);
                BufColor(x, n.tail_y, bw, color);
            }
        }

        // 일반 노트 또는 롱 노트의 머리 (아랫부분)
        if (!n.judged && n.y >= GAME_TOP && n.y <= GAME_BOT) {
            BufPrint(x, n.y, head_bar);
            BufColor(x, n.y, bw, color | FOREGROUND_INTENSITY); // 머리는 더 밝게
        }
    }
}

// ── (6-5) 키 누름 효과 ────────────────────────────────────────────
//    키를 누르면 판정선 사이를 해당 레인 색+밝은 배경으로 강조
static void DrawKeyEffect(const bool pressed[])
{
    int bw = LANE_W - 2;
    char bar[100];
    for (int i = 0; i < bw; i++) bar[i] = '#'; bar[bw] = '\0';

    for (int i = 0; i < LANE_COUNT; i++) {
        if (!pressed[i]) continue;
        int x = LaneX(i) + 1;
        BufPrint(x, JUDGE_MID, bar);
        // 배경을 어두운 버전(비트 4 shift), 글자는 레인 색
        WORD bg = (WORD)((LANE_COLORS[i] & 0x7) << 4); // 어두운 배경색
        WORD color = LANE_COLORS[i] | bg;
        BufColor(x, JUDGE_MID, bw, color);
    }
}

// ── (6-6) 판정 메시지 렌더링 ─────────────────────────────────────
//    PERFECT=밝은노랑(14)  GOOD=밝은초록(10)  MISS=밝은빨강(12)
static void DrawJudgeMsgs()
{
    int bw = LANE_W - 2;
    char line[100];
    for (int mi = 0; mi < (int)g_msgs.size(); mi++) {
        const JudgeMsg& m = g_msgs[mi];
        if (m.timer <= 0) continue;
        int len = (int)strlen(m.text);
        int pad = (bw - len) / 2;
        for (int i = 0; i < bw; i++) line[i] = ' '; line[bw] = '\0';
        if (pad >= 0 && pad + len <= bw) memcpy(line + pad, m.text, len);
        int jy = JUDGE_TOP - 2;
        if (jy < GAME_TOP) continue;

        int x = LaneX(m.lane) + 1;
        BufPrint(x, jy, line);

        // 텍스트 내용에 따라 색상 선택
        WORD color = 15; // 기본=흰색
        if (strstr(m.text, "PERFECT")) color = 14; // 밝은 노랑
        else if (strstr(m.text, "GOOD"))    color = 10; // 밝은 초록
        else if (strstr(m.text, "MISS"))    color = 12; // 밝은 빨강
        BufColor(x, jy, bw, color);
    }
}

// ── (6-7) 결과 화면 ──────────────────────────────────────────────
static void DrawResult(int score, int perfect, int good, int miss, bool gameover)
{
    BufClear();
    int cx = SCREEN_W / 2 - 20; if (cx < 0)cx = 0;

    if (gameover) {
        BufPrint(cx, 7, " #####  ###### ##   ## #######");
        BufPrint(cx, 8, "##      ##     ###  ## ##     ");
        BufPrint(cx, 9, "##  ### #####  ## # ## #####  ");
        BufPrint(cx, 10, "##   ## ##     ##  ### ##     ");
        BufPrint(cx, 11, " #####  ###### ##   ## ####### OVER");
    }
    else {
        BufPrint(cx, 7, " #####  ##     #######  #####  #####  ");
        BufPrint(cx, 8, "##      ##     ##      ##   ## ##  ## ");
        BufPrint(cx, 9, "##      ##     #####   ####### #####  ");
        BufPrint(cx, 10, "##      ##     ##      ##   ## ##  ## ");
        BufPrint(cx, 11, " #####  ###### ####### ##   ## ##   ##  !!");
    }
    BufPrint(cx, 14, "+------------------------------------------+");
    BufPrint(cx, 15, "|            R  E  S  U  L  T             |");
    BufPrint(cx, 16, "+------------------------------------------+");
    {
        char b[64];
        sprintf(b, "|  SCORE   : %10d                   |", score);   BufPrint(cx, 17, b);
        sprintf(b, "|  PERFECT : %5d                         |", perfect); BufPrint(cx, 18, b);
        sprintf(b, "|  GOOD    : %5d                         |", good);    BufPrint(cx, 19, b);
        sprintf(b, "|  MISS    : %5d                         |", miss);    BufPrint(cx, 20, b);
    }
    BufPrint(cx, 21, "+------------------------------------------+");
    BufPrint(cx, 24, "   [ENTER] Restart       [ESC] Back to Menu");
    SwapBuffer();
}


// ================================================================
//  [7] 게임 루프
//      매 프레임 순서:
//        1. 시간 계산
//        2. 키 입력
//        3. 쿨다운 감소
//        4. 노트 위치 업데이트
//        5. 판정 처리
//        6. 막누르기 패널티
//        7. 종료 조건 확인
//        8. 메시지 타이머
//        9. 렌더링
// ================================================================

static int JudgeNote(const Note& note, int current_ms)
{
    // 실제 노트가 눌려야 할 시간과 현재 시간의 차이(절대값)를 계산
    int diff = abs(current_ms - note.judge_ms);

    // [판정 기준 설정]
    // 사용자의 피드백을 반영하여 약간 넉넉하게 잡았습니다.
    if (diff <= 60) {
        return JUDGE_PERFECT; // ±60ms 이내: PERFECT
    }
    else if (diff <= 120) {
        return JUDGE_GOOD;    // ±120ms 이내: GOOD
    }

    // 그 외에는 아직 판정 범위에 들어오지 않았거나 너무 늦은 경우
    return JUDGE_MISS;
}

static StageResultType RunGame()
{
    // 1. 기존 장치 초기화
    mciSendStringA("close bgm", NULL, 0, NULL);

    vector<Note> notes = BuildNotes(); // 노트 데이터 초기화

    int  score = 0, combo = 0, lives = MAX_LIVES;
    int  cnt_p = 0, cnt_g = 0, cnt_m = 0; // 판정 카운터
    bool gameover = false;

    bool pressed[LANE_COUNT] = {};       // 현재 프레임 키 누름 상태 (렌더링용)
    bool just_pressed[LANE_COUNT] = {};  // [Bug3] 이번 프레임 새로 눌린 키 (판정용)
    bool hit_this_frame[LANE_COUNT] = {}; // [Bug2] 이번 프레임 판정 성공 레인 플래그
    int miss_cd[LANE_COUNT] = {};        // 레인별 막누르기 쿨다운 잔여 ms

    StageResultType result = StageResultType::GameOver;

    g_msgs.clear();

    // 마지막 노트 spawn_ms (곡 종료 판단에 사용)
    int last_spawn = 0;
    for (int i = 0; i < (int)notes.size(); i++)
        if (notes[i].spawn_ms > last_spawn) last_spawn = notes[i].spawn_ms;

    // 게임 시작 시각 기록
    auto startTime = system_clock::now();
    char open_cmd[512];
    sprintf(open_cmd, "open \"%s\" type mpegvideo alias bgm", g_song_list[g_selected_song_idx].filename);

    // 3. 파일 열기 및 에러 체크
    MCIERROR err = mciSendStringA(open_cmd, NULL, 0, NULL);
    if (err != 0) {
        // 소리가 안 날 경우 콘솔에 에러 메시지를 띄워줍니다.
        char err_msg[256];
        mciGetErrorStringA(err, err_msg, 256);
        // 메인 버퍼가 아닌 표준 출력이므로 게임 시작 전 잠깐 보일 수 있습니다.
        printf("음악 파일 열기 실패: %s\n", err_msg);
        printf("파일명 확인: %s\n", g_song_list[g_selected_song_idx].filename);
        Sleep(2000);
    }
    if (g_current_mode == MODE_MUSIC)
    {
        mciSendStringA("play bgm", NULL, 0, NULL);
    }
    while (true)
    {
        // ── 1. 경과 시간 계산 (ms) ──────────────────────────────
        auto now_tp = system_clock::now();
        int  elapsed = (int)duration_cast<milliseconds>(now_tp - startTime).count();

        // ── 2. 키 입력 ──────────────────────────────────────────
        // ★ 핵심: GetAsyncKeyState를 키 하나당 딱 한 번만 호출해야 합니다.
        //   0x0001(토글 비트)은 읽으면 소비되기 때문에
        //   pressed[i]와 just_pressed[i]를 따로 두 번 호출하면
        //   두 번째 호출에서 토글 비트가 이미 0이 되어 just_pressed가 항상 false.
        //   → 한 번만 호출해서 결과를 저장하고 이전 프레임과 비교해 "새로 눌림" 감지
        static const int VK[6] = { 'A','S','D','J','K','L' };
        for (int i = 0; i < LANE_COUNT; i++) {
            SHORT state = GetAsyncKeyState(VK[i]); // 딱 한 번만 호출
            bool  cur = (state & 0x8000) != 0;   // 현재 눌려있는지
            if (g_diff_level == 0 && (i == 0 || i == 5)) cur = false;
            just_pressed[i] = cur && !pressed[i];  // 이전엔 안눌렸고 지금 눌림 = 새로 누름
            pressed[i] = cur;                 // 현재 상태 갱신
            hit_this_frame[i] = false;
        }
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) { gameover = true; break; }

        // ── 3. 막누르기 쿨다운 감소 ─────────────────────────────
        for (int i = 0; i < LANE_COUNT; i++)
            if (miss_cd[i] > 0) miss_cd[i] -= g_frame_ms;

        // ── 4. 노트 위치 업데이트 (ms → 화면 y 선형 보간) ───────
        for (int i = 0; i < (int)notes.size(); i++) {
            Note& n = notes[i];
            if (n.judged && !n.is_long) continue;
            if (n.judged && n.tail_judged) continue; // 완전히 끝난 노트는 무시

            // spawn_ms 가 되면 노트를 활성화
            if (!n.active && elapsed >= n.spawn_ms) n.active = true;

            if (n.active) {
                int travel_ms = n.judge_ms - n.spawn_ms;

                // 1. 머리(Head) 위치 계산
                float ratio = (float)(elapsed - n.spawn_ms) / (float)travel_ms;
                n.y = GAME_TOP + (int)(ratio * TRAVEL_ROWS);

                // 2. 꼬리(Tail) 위치 계산 (롱 노트일 경우)
                if (n.is_long) {
                    float tail_ratio = (float)(elapsed - (n.spawn_ms + n.duration_ms)) / (float)travel_ms;
                    n.tail_y = GAME_TOP + (int)(tail_ratio * TRAVEL_ROWS);
                }
            }
        }

        // ── 5. 판정 처리 ────────────────────────────────────────
        bool lane_processed[LANE_COUNT] = { false };
        for (int i = 0; i < (int)notes.size(); i++) {
            Note& n = notes[i];
            if (!n.active || (n.judged && !n.is_long) || (n.judged && n.tail_judged)) continue;

            // 이미 이번 프레임에 이 레인에서 노트를 하나 처리했다면 더 이상 검사 안 함 (뒷 노트 보호)
            if (lane_processed[n.lane]) continue;

            int elapsed_ms = elapsed;
            int head_diff = elapsed_ms - n.judge_ms;         // 머리 도달 시각과의 차이
            int tail_ms = n.judge_ms + n.duration_ms;       // 꼬리 도달 시각 (머리 + 길이)
            int tail_diff = elapsed_ms - tail_ms;           // 꼬리 도달 시각과의 차이

            // 1. MISS 판정 (이미 지나침) - 이건 키 입력과 상관없이 항상 체크
            if (!n.judged && head_diff > JUDGE_GOOD_MS) {
                n.judged = true;
                if (n.is_long) n.tail_judged = true;
                combo = 0;
                if (g_current_mode != MODE_RANDOM) lives--;
                cnt_m++;
                AddMsg(n.lane, "  MISS  ", 15);
                if (lives <= 0) gameover = true;
                continue; // 미스는 여러 개 날 수 있으므로 break 안 함
            }
            // 2. 키 입력 판정 (새로 눌렀을 때)
            if (!n.judged && just_pressed[n.lane]) {
                int abs_d = abs(head_diff);
                if (abs_d <= JUDGE_GOOD_MS) { // 성공 범위
                    n.judged = true;
                    hit_this_frame[n.lane] = true;
                    lane_processed[n.lane] = true; // ★ 중요: 이 레인의 처리는 여기서 끝!

                    if (!n.is_long) {
                        combo++;
                        if (abs_d <= JUDGE_PERFECT_MS) {
                            score += 500; cnt_p++;
                            AddMsg(n.lane, "PERFECT!", 15);
                        }
                        else {
                            score += 100; cnt_g++;
                            AddMsg(n.lane, "  GOOD  ", 15);
                        }
                    }
                    else {
                        score += 100;
                        AddMsg(n.lane, " HOLDING ", 2);
                    }

                    // ★ 핵심: 노트를 하나 판정했으므로, 이 키 입력으로 뒤의 노트를 건드리지 않도록 break!
                    // (만약 동시치기라면 다른 i(노트)에서 처리될 것이므로 안전합니다)
                    continue;
                }
            }
            // [CASE 2] 롱 노트 유지 중 (머리는 맞췄고, 꼬리를 기다리는 상태)
            else if (n.is_long && n.judged && !n.tail_judged) {

                // 1. 중간에 키를 뗐을 때 (Release 판정)
                if (!pressed[n.lane]) {
                    int abs_tail_d = abs(tail_diff);

                    if (abs_tail_d <= JUDGE_GOOD_MS) {
                        // 정확한 타이밍에 뗌 (성공!)
                        n.tail_judged = true;
                        score += 400; // 나머지 점수 지급
                        combo++; cnt_p++; // PERFECT 카운트 증가
                        AddMsg(n.lane, "PERFECT!", 15);
                    }
                    else {
                        // 너무 일찍 뗌 (실패!)
                        n.tail_judged = true;
                        combo = 0;
                        if (g_current_mode != MODE_RANDOM) {
                            lives--; // 연습 모드(RANDOM)가 아닐 때만 목숨 차감
                        }
                        cnt_m++; // MISS 카운트 증가
                        AddMsg(n.lane, "  MISS  ", 15);
                        if (lives <= 0) gameover = true;
                    }
                }
                // 2. 키를 계속 누르고 있는 중
                else {
                    // 끝점을 지나쳤는데도 계속 누르고 있다면 (자동 성공 처리)
                    if (tail_diff > JUDGE_GOOD_MS) {
                        n.tail_judged = true;
                        score += 400; combo++; cnt_p++; // PERFECT 카운트 증가
                        AddMsg(n.lane, "PERFECT!", 15);
                    }
                    else {
                        // 정상적으로 유지 중 -> 메시지 갱신 및 보너스 점수
                        AddMsg(n.lane, " HOLDING ", 3);
                        score += 1; // 틱당 보너스 점수 (드르륵 올라가는 효과)
                    }
                }
            }
        }

        // ── 6. 막누르기 패널티 ──────────────────────────────────
        for (int li = 0; li < LANE_COUNT; li++) {
            if (!just_pressed[li])  continue;
            if (miss_cd[li] > 0)    continue;
            if (hit_this_frame[li]) continue;

            int closest_idx = -1;
            int min_diff = 999999;

            // 1. 해당 레인에서 아직 판정되지 않은 가장 가까운 노트를 찾습니다.
            for (int i = 0; i < (int)notes.size(); i++) {
                if (notes[i].lane != li || notes[i].judged) continue;

                int diff = abs(elapsed - notes[i].judge_ms);
                if (diff < min_diff) {
                    min_diff = diff;
                    closest_idx = i;
                }
            }

            // 2. 가장 가까운 노트를 찾았을 경우 판정을 진행합니다.
            if (closest_idx != -1) {
                // [수정 포인트] 판정 함수를 호출하여 결과(PERFECT:1, GOOD:2, 범위밖:0)를 받습니다.
                int res = JudgeNote(notes[closest_idx], elapsed);

                if (res > 0) {
                    // 성공 판정 (PERFECT 또는 GOOD)
                    notes[closest_idx].judged = true; // 이 노트는 이제 판정 완료
                    hit_this_frame[li] = true;        // 이번 프레임 중복 판정 방지

                    if (res == 1) { score += 500; combo++; cnt_p++; AddMsg(li, "PERFECT", 10); }
                    else { score += 100; combo++; cnt_g++; AddMsg(li, " GOOD ", 10); }

                    // ★ 중요: 노트를 하나 처리했으므로 이 레인 검사를 즉시 마칩니다. (뒷 노트 보호)
                    continue;
                }

                // 3. 가장 가까운 노트가 있지만, 판정 범위(예: 120ms)보다 훨씬 멀리 있다면? (막누르기 MISS)
                if (min_diff > PRESS_MISS_MS) {
                    combo = 0;
                    cnt_m++;
                    notes[closest_idx].judged = true; // 이 노트를 MISS로 처리하고 제거 (선택 사항)
                    if (g_current_mode != MODE_RANDOM) lives--;

                    AddMsg(li, "  MISS  ", 10);
                    miss_cd[li] = MISS_COOLDOWN;
                    if (lives <= 0) gameover = true;
                }
            }
        }


        if (gameover) break;

        // ── 7. 곡 종료 판단 ─────────────────────────────────────
        // 모든 노트 판정 완료 + 마지막 spawn_ms 로부터 2초 경과
        bool all_done = true;
        for (int i = 0; i < (int)notes.size(); i++)
            if (!notes[i].judged) { all_done = false; break; }
        if (all_done && elapsed > last_spawn + 2000) 
        {
            result = StageResultType::Clear;
            break;
        }

        // ── 8. 판정 메시지 타이머 감소 및 만료 제거 ─────────────
        for (int i = 0; i < (int)g_msgs.size(); i++) g_msgs[i].timer--;
        {
            vector<JudgeMsg> tmp;
            for (int i = 0; i < (int)g_msgs.size(); i++)
                if (g_msgs[i].timer > 0) tmp.push_back(g_msgs[i]);
            g_msgs = tmp;
        }

        // ── 9. 렌더링 (순서 중요: 아래 레이어부터 위 레이어 순) ──
        BufClear();                          // 버퍼 초기화
        DrawLives(lives);                    // 왼쪽 위 하트
        DrawBorder();                        // 레인 테두리 + 이중 판정선
        DrawHUD(score, combo, elapsed);      // 오른쪽 HUD
        DrawNotes(notes);                    // 노트 (1줄 얇은 바)
        DrawKeyEffect(pressed);              // 키 누름 # 효과
        DrawJudgeMsgs();                     // PERFECT!/GOOD/MISS 메시지
        SwapBuffer();                        // 완성된 버퍼를 화면에 표시

        Sleep(g_frame_ms); // 다음 프레임까지 대기
    }
    //음악 종료
    mciSendStringA("stop bgm", NULL, 0, NULL);
    mciSendStringA("close bgm", NULL, 0, NULL);

    g_lastScore = score;
    g_lastPerfect = cnt_p;
    g_lastGood = cnt_g;
    g_lastMiss = cnt_m;
    g_lastMaxCombo = combo;

    // 게임 종료 → 결과 화면 표시
    DrawResult(score, cnt_p, cnt_g, cnt_m, gameover && lives <= 0);
    Sleep(300); // 엔터 연타 방지

    return result;
}


// ================================================================
//  [8] 메뉴 출력 헬퍼 (표준 stdout 핸들 사용)
//      게임 중 더블 버퍼(g_buf)와 별도로 메뉴는 기본 핸들에 출력
// ================================================================

static void StdPrint(HANDLE h, int x, int y, const char* str)
{
    if (y < 0 || y >= SCREEN_H || x < 0 || x >= SCREEN_W) return;
    COORD pos = { (SHORT)x,(SHORT)y }; DWORD w;
    SetConsoleCursorPosition(h, pos);
    int slen = (int)strlen(str);
    if (slen > SCREEN_W - x) slen = SCREEN_W - x;
    WriteConsoleA(h, str, (DWORD)slen, &w, NULL);
}

// 메뉴 출력 전 화면 초기화
// 문자 + 색상 속성 둘 다 지워서 게임 화면 잔상 제거
static void StdClear(HANDLE h)
{
    COORD o = { 0,0 }; DWORD w;
    int total = SCREEN_W * SCREEN_H;
    FillConsoleOutputCharacterA(h, ' ', total, o, &w);
    FillConsoleOutputAttribute(h, 7, total, o, &w); // 흰글자+검정배경 초기화
}

static void CleanupBuffers(HANDLE hStd)
{
    // 반드시 표준 콘솔 버퍼로 복귀
    SetConsoleActiveScreenBuffer(hStd);

    // 표준 버퍼 화면 정리
    COORD o = { 0, 0 };
    DWORD w;
    int total = SCREEN_W * SCREEN_H;

    FillConsoleOutputCharacterA(hStd, ' ', total, o, &w);
    FillConsoleOutputAttribute(hStd, 7, total, o, &w);

    // 더블 버퍼 해제
    if (g_buf[0]) {
        CloseHandle(g_buf[0]);
        g_buf[0] = NULL;
    }
    if (g_buf[1]) {
        CloseHandle(g_buf[1]);
        g_buf[1] = NULL;
    }

    g_idx = 0;
}

// ================================================================
//  [9] 메인 메뉴
//      방향키 ↑↓ 로 항목 이동, ENTER 로 선택
//      항목: START / SLOW / NORMAL / FAST / EXIT
// ================================================================

static int ShowMenu()
{
    HANDLE hStd = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleActiveScreenBuffer(hStd); // 메뉴는 기본 핸들에 출력

    // 게임에서 사용한 더블버퍼 색상 잔상을 완전히 제거
    // (두 버퍼 모두 색상 속성을 기본값으로 초기화)
    for (int bi = 0; bi < 2; bi++) {
        COORD o = { 0,0 }; DWORD w;
        int total = SCREEN_W * SCREEN_H;
        FillConsoleOutputCharacterA(g_buf[bi], ' ', total, o, &w);
        FillConsoleOutputAttribute(g_buf[bi], 7, total, o, &w);
    }

    int sel = 0; // 현재 선택 커서 위치
    static const char* ITEMS[4] = {
        "  START GAME    ",
        "  DIFFICULTY    ",
        "  GAME SPEED    ",
        "    EXIT        "
    };
    static const int IY[4] = { 20,22,24,26}; // 각 항목의 y 좌표

    // 메뉴 전체 다시 그리기 람다
    auto Redraw = [&]() {
        StdClear(hStd);
        int cx = SCREEN_W / 2 - 22; if (cx < 0)cx = 0;

        // 타이틀 아스키 아트
        StdPrint(hStd, cx, 4, " #####  ##  ##  ##  ##  ##  ## ###  ###");
        StdPrint(hStd, cx, 5, "##   ## ##  ##  ##  ##  ##  ## ## ## ##");
        StdPrint(hStd, cx, 6, "#######  ####    ####   ###### ##  ###  ");
        StdPrint(hStd, cx, 7, "##   ##   ##      ##    ##  ## ##   #  ");
        StdPrint(hStd, cx, 8, "##   ##   ##      ##    ##  ## ##      ");
        StdPrint(hStd, cx, 10, "  C O N S O L E   R H Y T H M   G A M E");

        // 조작 안내 박스
        int bx = SCREEN_W / 2 - 27; if (bx < 0)bx = 0;
        StdPrint(hStd, bx, 13, "+-----------------------------------------------------+");
        StdPrint(hStd, bx, 14, "|  KEYS    :  A  S  D  J  K  L                       |");
        StdPrint(hStd, bx, 15, "|  PERFECT :  +500 pts      GOOD    : +100 pts        |");
        StdPrint(hStd, bx, 16, "|  MISS    :  lives -1      LIVES   : 3 (top-left)    |");
        StdPrint(hStd, bx, 17, "|  WARNING :  Wrong lane press = MISS (life -1)       |");
        StdPrint(hStd, bx, 18, "+-----------------------------------------------------+");

        // 메뉴 항목 출력 위쪽 여백

        // 메뉴 항목 출력 (선택된 항목은 >>> <<< 로 강조)
        // 현재 적용된 속도 항목에는 [NOW] 태그 추가
        int mx = SCREEN_W / 2 - 15; if (mx < 0)mx = 0;
        for (int i = 0; i < 4; i++) {
            char line[128];
            bool is_sel = (i == sel);
            if (i == 1) { // DIFFICULTY
                const char* d_txt = "EASY";
                if (g_diff_level == 1) d_txt = "MEDIUM (4K/100%)";
                else if (g_diff_level == 2) d_txt = "HARD (6K/90%)";
                else d_txt = "EASY (4K/70%)";

                sprintf(line, "%s %-12s : < %-16s > %s", is_sel ? ">>>" : "    ", "DIFFICULTY", d_txt, is_sel ? "<<<" : "    ");
            }
            else if (i == 2) {
                const char* s_txt = (g_frame_ms == 80) ? "SLOW" : (g_frame_ms == 35 ? "FAST" : "NORMAL");
                sprintf(line, "%s %-12s : < %-10s > %s", is_sel ? ">>>" : "   ", "GAME SPEED", s_txt, is_sel ? "<<<" : "   ");
            }
            else { // START or EXIT
                sprintf(line, "%s %-5s %s", is_sel ? ">>>" : "   ", ITEMS[i], is_sel ? "<<<" : "   ");
            }
            StdPrint(hStd, mx, IY[i], line);
        }
        StdPrint(hStd, mx, 32, "  UP/DOWN : Move    ENTER : Select    ESC : Quit");
     };

    Redraw();

    // 메뉴 입력 루프
    while (true) {
        if (GetAsyncKeyState(VK_UP) & 0x0001) { sel = (sel + 3) % 4; Redraw(); } // 위로 이동
        if (GetAsyncKeyState(VK_DOWN) & 0x0001) { sel = (sel + 1) % 4; Redraw(); } // 아래로 이동
        if (GetAsyncKeyState(VK_RETURN) & 0x0001) {
            if (sel == 0) return 1; // START 선택 시 1 반환 (메인에서 모드선택창 띄움)
            if (sel == 1) {
                g_diff_level = (g_diff_level + 1) % 3;
                Redraw();
            }
            if (sel == 2) {
                if (g_frame_ms == 80) g_frame_ms = 55;
                else if (g_frame_ms == 55) g_frame_ms = 35;
                else g_frame_ms = 80;
                Redraw();
            }
            if (sel == 3) return 0; // EXIT
        }
        if (GetAsyncKeyState(VK_ESCAPE) & 0x0001) return 0; // ESC = 종료
        Sleep(50);
    }
}

static int ShowModeSelect() {
    HANDLE hStd = GetStdHandle(STD_OUTPUT_HANDLE);
    int sel = 0; // 0: RANDOM, 1: MUSIC, 2: BACK

    auto RedrawSub = [&]() {
        StdClear(hStd);
        int mx = SCREEN_W / 2 - 20;

        StdPrint(hStd, mx, 10, "========================================");
        StdPrint(hStd, mx, 11, "           SELECT GAME MODE             ");
        StdPrint(hStd, mx, 12, "========================================");

        const char* m_items[3] = { "1. RANDOM MODE", "2. MUSIC MAP MODE", "[ BACK TO MENU ]" };
        for (int i = 0; i < 3; i++) {
            char line[128];
            bool is_sel = (sel == i);
            sprintf(line, "%s   %-20s   %s", is_sel ? ">>>" : "   ", m_items[i], is_sel ? "<<<" : "   ");
            StdPrint(hStd, mx, 16 + (i * 2), line);
        }

        // MUSIC MODE 선택 시 곡 선택 가이드 표시
        if (sel == 1) {
            char info[128];
            sprintf(info, "SONG: < %s > (BPM: %d)", g_song_list[g_selected_song_idx].title, g_song_list[g_selected_song_idx].bpm);
            StdPrint(hStd, mx + 5, 20, info);
            StdPrint(hStd, mx + 5, 21, "(Use LEFT/RIGHT keys to change song)");
        }

        StdPrint(hStd, mx, 28, "      ENTER : Select    ESC : Back");
        };

    RedrawSub();

    while (true) {
        if (GetAsyncKeyState(VK_UP) & 0x0001) { sel = (sel + 2) % 3; RedrawSub(); }
        if (GetAsyncKeyState(VK_DOWN) & 0x0001) { sel = (sel + 1) % 3; RedrawSub(); }

        // 곡 변경 (좌우 방향키)
        if (sel == 1) {
            if (GetAsyncKeyState(VK_LEFT) & 0x0001) {
                g_selected_song_idx = (g_selected_song_idx + (int)g_song_list.size() - 1) % g_song_list.size();
                RedrawSub();
            }
            if (GetAsyncKeyState(VK_RIGHT) & 0x0001) {
                g_selected_song_idx = (g_selected_song_idx + 1) % g_song_list.size();
                RedrawSub();
            }
        }

        if (GetAsyncKeyState(VK_RETURN) & 0x0001) {
            if (sel == 0) { g_current_mode = MODE_RANDOM; return 1; }
            if (sel == 1) { g_current_mode = MODE_MUSIC; return 1; }
            if (sel == 2) return 0;
        }
        if (GetAsyncKeyState(VK_ESCAPE) & 0x0001) return 0;
        Sleep(50);
    }
}
// ================================================================
//  [10] main
//       콘솔 크기 설정 → 커서 숨기기 → 버퍼 초기화 → 메뉴 루프
// ================================================================

StageSummary RunTreasureNoteStage()
{
    // 콘솔 창 크기를 SCREEN_W × SCREEN_H 로 설정
    char cmd[64];
    sprintf(cmd, "mode con: cols=%d lines=%d", SCREEN_W, SCREEN_H);
    system(cmd);
    HANDLE hStd = GetStdHandle(STD_OUTPUT_HANDLE);

    // 기본 핸들 커서 숨기기
    CONSOLE_CURSOR_INFO cci;
    cci.dwSize = 1;
    cci.bVisible = FALSE;
    SetConsoleCursorInfo(hStd, &cci);

    // 더블 버퍼 초기화
    InitBuffers();

    // 모드 선택
    int modeOk = ShowModeSelect();
    if (!modeOk)
    {
        CleanupBuffers(hStd);

        StageSummary out;
        out.stageName = L"Bit_Banger";
        out.result = StageResultType::GameOver;
        out.score = 0;
        out.maxCombo = 0;
        out.perfect = 0;
        out.good = 0;
        out.miss = 0;
        return out;
    }

    // 실제 게임 실행
    StageResultType result = RunGame();

    // 종료 정리
    CleanupBuffers(hStd);

    StageSummary out;
    out.stageName = L"Bit_Banger";
    out.result = result;
    out.score = g_lastScore;
    out.maxCombo = g_lastMaxCombo;
    out.perfect = g_lastPerfect;
    out.good = g_lastGood;
    out.miss = g_lastMiss;
    return out;
}
}