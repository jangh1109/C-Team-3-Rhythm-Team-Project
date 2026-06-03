#include "beat_and_avoid.h"
#include "PatternSquareBurst.h"
#include "PatternLineLaser.h"
#include "PatternStackedLineLaser.h"
#include "P1st.h"
#include "P2nd.h"
#include "P3rd.h"
#include "P4th.h"
#include "P5th.h"
#include "P6th.h"
#include "P7th.h"
#include "P8th.h"
#include "P9th.h"
#include "P10th.h"
#include "P11th.h"
#include "P12th.h"
#include "P13th.h"
#include "P14th.h"
#include "P15th.h"
#include <conio.h>
#include <iostream>
#include <algorithm>
#include <locale.h>
#include <cstdlib>
#include "BGM.h"
#include <ctime>
#include <cmath>

static std::wstring RepeatWide(const std::wstring& unit, int count) {
    std::wstring result;
    for (int i = 0; i < count; i++) {
        result += unit;
    }
    return result;
}

static bool IsP5WeakFlash(PatternBase* pattern) {
    P5th* p5 = dynamic_cast<P5th*>(pattern);
    if (!p5) return false;
    return p5->isBgFlashActive();
}

static const P5th* GetEmbeddedP5(PatternBase* pattern) {
    if (!pattern) return nullptr;

    if (P5th* p5 = dynamic_cast<P5th*>(pattern)) {
        return p5;
    }

    if (P12th* p12 = dynamic_cast<P12th*>(pattern)) {
        return &p12->getP5Effect();
    }

    return nullptr;
}

static bool IsP5FlashActive(PatternBase* pattern) {
    const P5th* p5 = GetEmbeddedP5(pattern);
    return p5 ? p5->isBgFlashActive() : false;
}

static std::wstring ShiftPattern(const std::wstring& base, int offset, int length) {
    if (base.empty() || length <= 0) return L"";

    std::wstring tiled = base;
    while ((int)tiled.size() < length + (offset % (int)base.size()) + (int)base.size()) {
        tiled += base;
    }

    int start = offset % (int)base.size();
    return tiled.substr(start, length);
}

// 입력 판정은 화면 깜빡임 기준으로 처리
static const int HIT_INNER_SHIFT = 2;

// BGM 시작 후 시각 박자가 약간 늦게 출발하도록 보정
static const int BGM_VISUAL_OFFSET_MS = -80;

RhythmMode::RhythmMode()
    : remainMin(0), remainSec(56),
    playerX(4), playerY(4),
    maxHp(6),
    currentHp(6),
    isGameOver(false),
    isGameClear(false),
    finished(false),
    cleared(false),
    hitFlashTimer(0),
    isTitleScreen(true),
    movedThisBeat(false),
    totalBeatCount(0),
    nextBeatType(0), currentBeatDisplay(1),
    judgeText(L""), judgeTextTimer(0),
    beatFlashOn(false), beatFlashTimer(0),
    currentBuffer(0),
    spawnTimer(0), timeAccumulator(0),
    currentPatternIndex(0),
    pendingPatternChange(false),
    preStartCountdown(false),
    preStartDelayMs(0),
    gameStarted(false),
    bgmStarted(false),
    rhythmStarted(false),
    lastSpawnBeatIndex(-1),
    visualOffsetMs(-408.0) {
}

void RhythmMode::init() {
    setlocale(LC_ALL, "");
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    setConsoleSize();

    hBuffers[0] = CreateConsoleScreenBuffer(
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        CONSOLE_TEXTMODE_BUFFER,
        NULL
    );

    hBuffers[1] = CreateConsoleScreenBuffer(
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        CONSOLE_TEXTMODE_BUFFER,
        NULL
    );

    hideCursor(hBuffers[0]);
    hideCursor(hBuffers[1]);

    remainMin = 0;
    remainSec = 56;

    playerX = 4;
    playerY = 4;

    maxHp = 6;
    currentHp = 6;

    isGameOver = false;
    isGameClear = false;

    finished = false;
    cleared = false;

    while (_kbhit()) _getch();// 이전 스테이지에서 남은 입력 제거

    // GetAsyncKeyState 기반 edge 입력 플래그도 리셋
    prevEscDown = false;
    prevSpaceDown = false;
    prevEnterDown = false;

    hitFlashTimer = 0;

    isTitleScreen = true;
    movedThisBeat = false;

    preStartCountdown = false;
    preStartDelayMs = 0;
    gameStarted = false;
    bgmStarted = false;

    rhythmStarted = false;
    lastSpawnBeatIndex = -1;
    visualOffsetMs = -446.0;

    totalBeatCount = 0;
    nextBeatType = 1;
    currentBeatDisplay = 1;

    judgeText = L"";
    judgeTextTimer = 0;

    beatFlashOn = false;
    beatFlashTimer = 0;

    currentBuffer = 0;
    spawnTimer = 0;
    timeAccumulator = 0;

    visualPlayerX = (float)playerX;
    visualPlayerY = (float)playerY;

    moveStartX = (float)playerX;
    moveStartY = (float)playerY;
    moveTargetX = (float)playerX;
    moveTargetY = (float)playerY;

    isPlayerMoving = false;
    moveAnimTimer = 0;
    moveAnimDuration = 150; // 60~100 정도 추천

    waves.clear();

    srand((unsigned int)time(nullptr));

    currentPatternIndex = 0;
    pendingPatternChange = false;
    createCurrentPattern();

    StopBGM();
}

void RhythmMode::applyDamage(int amount) {
    if (isGameOver || isGameClear) return;

    currentHp -= amount;
    if (currentHp < 0) currentHp = 0;

    hitFlashTimer = HIT_FLASH_DURATION;
    setJudge(L"HIT");

    if (currentHp <= 0) {
        triggerGameOver();
    }
}

void RhythmMode::triggerGameOver() {
    isGameOver = true;
    finished = true;
    cleared = false;

    gameStarted = false;
    rhythmStarted = false;
    preStartCountdown = false;

    if (bgmStarted) {
        StopBGM();
        bgmStarted = false;
    }

    patternAttack.reset();
    judgeText = L"GAME OVER";
    judgeTextTimer = 999999;
}

void RhythmMode::restartGame() {
    if (bgmStarted) {
        StopBGM();
        bgmStarted = false;
    }

    patternAttack.reset();
    init();
}

void RhythmMode::setConsoleSize() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    COORD bufferSize = { (SHORT)SCREEN_WIDTH, (SHORT)SCREEN_HEIGHT };
    SetConsoleScreenBufferSize(hOut, bufferSize);

    SMALL_RECT rect = { 0, 0, (SHORT)(SCREEN_WIDTH - 1), (SHORT)(SCREEN_HEIGHT - 1) };
    SetConsoleWindowInfo(hOut, TRUE, &rect);

    std::string cmd = "mode con cols=" + std::to_string(SCREEN_WIDTH) +
        " lines=" + std::to_string(SCREEN_HEIGHT);
    system(cmd.c_str());
}

void RhythmMode::hideCursor(HANDLE hConsole) {
    CONSOLE_CURSOR_INFO info;
    info.dwSize = 1;
    info.bVisible = FALSE;
    SetConsoleCursorInfo(hConsole, &info);
}

WORD RhythmMode::getBaseAttr() {
    WORD base = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;

    const P5th* p5 = GetEmbeddedP5(patternAttack.get());
    if (p5) {
        float f = p5->getFlashIntensity();

        // 아주 강한 순간에만 글자 밝아짐
        if (f > 0.75f) {
            base |= FOREGROUND_INTENSITY;
        }
    }

    return base;
}

WORD RhythmMode::getDimAttr() {
    if (beatFlashOn) {
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    }

    if (IsP5WeakFlash(patternAttack.get())) {
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    }

    return FOREGROUND_INTENSITY;
}

WORD RhythmMode::getAccentAttr() {
    if (beatFlashOn) {
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
    }
    return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
}

void RhythmMode::clearBuffer() {
    WORD attr = getBaseAttr();

    float flash = 0.0f;

    const P5th* p5 = GetEmbeddedP5(patternAttack.get());
    if (p5) {
        flash = p5->getFlashIntensity();
    }

    flash = std::clamp(flash, 0.0f, 1.0f);

    float bgFlash = flash * 0.35f;

    if (bgFlash > 0.22f) {
        attr |= BACKGROUND_INTENSITY;
    }

    // 피격 플래시는 짧고 약하게
    if (hitFlashTimer > 0) {
        attr |= BACKGROUND_RED;
        // BACKGROUND_INTENSITY는 넣지 마세요
    }

    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            screenBuf[y][x].Char.UnicodeChar = L' ';
            screenBuf[y][x].Attributes = attr;
        }
    }
}

void RhythmMode::putChar(int x, int y, wchar_t ch, WORD attr) {
    if (x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) {
        screenBuf[y][x].Char.UnicodeChar = ch;
        screenBuf[y][x].Attributes = (attr == 0 ? getBaseAttr() : attr);
    }
}

void RhythmMode::putString(int x, int y, const std::wstring& s, WORD attr) {
    WORD finalAttr = (attr == 0 ? getBaseAttr() : attr);
    for (int i = 0; i < (int)s.size(); i++) {
        int nx = x + i;
        if (nx >= 0 && nx < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) {
            screenBuf[y][nx].Char.UnicodeChar = s[i];
            screenBuf[y][nx].Attributes = finalAttr;
        }
    }
}

int RhythmMode::getCellCenterX(int gx) {
    return GRID_START_X + gx * CELL_SPACING_X + 1;
}

int RhythmMode::getCellCenterY(int gy) {
    return GRID_START_Y + gy * CELL_SPACING_Y;
}

double RhythmMode::getRhythmElapsedMs() const {
    if (!rhythmStarted) return 0.0;

    auto now = std::chrono::steady_clock::now();
    auto diff = now - rhythmStartTime;
    return std::chrono::duration<double, std::milli>(diff).count();
}

void RhythmMode::playMoveTick() {
    Beep(1400, 25);
}

void RhythmMode::setJudge(const std::wstring& text, int ms) {
    judgeText = text;
    judgeTextTimer = ms;
}

int RhythmMode::getClosestWaveOffset() {
    int best = 9999;
    double elapsedMs = getRhythmElapsedMs();

    for (const auto& w : waves) {
        double life = elapsedMs - w.spawnMs;
        if (life < 0.0 || life >= WAVE_LIFETIME_MS) continue;

        double t = life / WAVE_LIFETIME_MS;
        double offsetF = WAVE_MAX_OFFSET - (WAVE_MAX_OFFSET - WAVE_MIN_OFFSET) * t;
        int offset = (int)std::round(offsetF);

        int d = abs(offset - HIT_INNER_SHIFT);
        if (d < best) best = d;
    }// 입력 판정은 화면 깜빡임 기준

    return best;
}

bool RhythmMode::isInputTiming() {
    return beatFlashTimer > 0;
}

void RhythmMode::tryMove(int dx, int dy) {
    if (movedThisBeat) {
        setJudge(L"MISS");
        return;
    }

    if (!isInputTiming()) {
        setJudge(L"MISS");
        return;
    }

    int nextX = playerX + dx;
    int nextY = playerY + dy;

    if (nextX >= 0 && nextX < GRID_SIZE &&
        nextY >= 0 && nextY < GRID_SIZE) {

        moveStartX = visualPlayerX;
        moveStartY = visualPlayerY;

        playerX = nextX;
        playerY = nextY;

        moveTargetX = (float)playerX;
        moveTargetY = (float)playerY;

        isPlayerMoving = true;
        moveAnimTimer = 0;

        movedThisBeat = true;
        setJudge(L"OK");
        playMoveTick();
    }
    else {
        movedThisBeat = true;
        setJudge(L"BLOCK");
    }
}

void RhythmMode::handleInput() {
    if (isTitleScreen) {
        handleTitleInputInternal();
        return;
    }

    if (isGameOver) {
        while (_kbhit()) {
            int key = _getch();

            if (key == ' ') {
                restartGame();
                return;
            }
            else if (key == 27) {
                if (bgmStarted) {
                    StopBGM();
                    bgmStarted = false;
                }
                finished = true;
                cleared = false;
                return;
            }
        }
        return;
    }

    if (preStartCountdown || !gameStarted) {
        while (_kbhit()) _getch();
        return;
    }

    handleGameInputInternal();
}

void RhythmMode::drawHp() {
    std::wstring hpText = L"HP : ";

    for (int i = 0; i < maxHp; i++) {
        if (i < currentHp) hpText += L"♥ ";
        else hpText += L"♡ ";
    }

    putString(BOX_LEFT + 3, BOX_TOP + 2, hpText, getAccentAttr());
}

void RhythmMode::drawGameOverOverlay() {
    int centerX = (BOX_LEFT + BOX_RIGHT) / 2;
    int centerY = (BOX_TOP + BOX_BOTTOM) / 2;

    std::wstring title = L"GAME OVER";
    std::wstring sub1 = L"Press SPACE to Retry";
    std::wstring sub2 = L"Press ESC to Exit";

    putString(centerX - (int)title.size() / 2, centerY - 2, title, getAccentAttr());
    putString(centerX - (int)sub1.size() / 2, centerY + 1, sub1, getAccentAttr());
    putString(centerX - (int)sub2.size() / 2, centerY + 3, sub2, getDimAttr());
}

void RhythmMode::handleTitleInputInternal() {
    while (_kbhit()) {
        int key = _getch();

        if (key == ' ') {
            if (!preStartCountdown) {
                isTitleScreen = false;
                preStartCountdown = true;
                preStartDelayMs = (int)(BEAT_INTERVAL_MS * 2.0);
                gameStarted = false;

                movedThisBeat = false;
                beatFlashOn = false;
                beatFlashTimer = 0;
                judgeText = L"";
                judgeTextTimer = 0;

                spawnTimer = 0;
                timeAccumulator = 0;
                totalBeatCount = 0;
                nextBeatType = 1;
                currentBeatDisplay = 1;

                lastSpawnBeatIndex = -1;

                waves.clear();
            }
        }
        else if (key == 27) {
            if (bgmStarted) {
                StopBGM();
                bgmStarted = false;
            }
            finished = true;
            cleared = false;
            return;
        }
    }
}

void RhythmMode::handleGameInputInternal() {
    while (_kbhit()) {
        int key = _getch();

        if (key == 0 || key == 224) {
            int arrow = _getch();

            if (arrow == 72) tryMove(0, -1);
            else if (arrow == 80) tryMove(0, 1);
            else if (arrow == 75) tryMove(-1, 0);
            else if (arrow == 77) tryMove(1, 0);
        }
        else {
            if (key == 'w' || key == 'W') tryMove(0, -1);
            else if (key == 's' || key == 'S') tryMove(0, 1);
            else if (key == 'a' || key == 'A') tryMove(-1, 0);
            else if (key == 'd' || key == 'D') tryMove(1, 0);
            else if (key == 27) {
                if (bgmStarted) {
                    StopBGM();
                    bgmStarted = false;
                }
                finished = true;
                cleared = false;
                gameStarted = false;
                rhythmStarted = false;
                return;
            }
        }
    }
}

void RhythmMode::updateWaves(int deltaMs) {
    (void)deltaMs;

    if (!rhythmStarted) return;

    double elapsedMs = getRhythmElapsedMs();
    if (elapsedMs < 0.0) return;

    int currentBeatIndex = (int)std::floor(elapsedMs / BEAT_INTERVAL_MS);

    while (lastSpawnBeatIndex < currentBeatIndex) {
        lastSpawnBeatIndex++;

        movedThisBeat = false;
        beatFlashOn = true;
        beatFlashTimer = BEAT_FLASH_DURATION;

        if (patternAttack) {
            patternAttack->updateOnBeat(totalBeatCount);
        }

        totalBeatCount++;

        double spawnMs = lastSpawnBeatIndex * BEAT_INTERVAL_MS;
        waves.push_back({ spawnMs, nextBeatType });

        currentBeatDisplay = nextBeatType + 1;
        nextBeatType = (nextBeatType + 1) % 4;
    }

    waves.erase(
        std::remove_if(waves.begin(), waves.end(),
            [elapsedMs](const Wave& w) {
                return (elapsedMs - w.spawnMs) >= WAVE_LIFETIME_MS;
            }),
        waves.end()
    );
}

void RhythmMode::updateTime(int deltaMs) {
    if (isGameOver || isGameClear) return;

    timeAccumulator += deltaMs;

    while (timeAccumulator >= 1000) {
        timeAccumulator -= 1000;

        if (remainMin == 0 && remainSec == 0) {
            isGameClear = true;

            if (bgmStarted) {
                StopBGM();
                bgmStarted = false;
            }

            finished = true;
            cleared = true;
            gameStarted = false;
            rhythmStarted = false;

            

            patternAttack.reset();
            judgeText = L"GAME CLEAR";
            judgeTextTimer = 999999;
            return;
        }

        if (remainSec > 0) {
            remainSec--;
        }
        else if (remainMin > 0) {
            remainMin--;
            remainSec = 59;
        }

        if (remainMin == 0 && remainSec == 0) {
            isGameClear = true;
            if (bgmStarted) {
                StopBGM();
                bgmStarted = false;
            }

            finished = true;
            cleared = true;
            gameStarted = false;
            rhythmStarted = false;

           

            patternAttack.reset();
            judgeText = L"GAME CLEAR";
            judgeTextTimer = 999999;
            return;
        }
    }
}

void RhythmMode::updateJudgeText(int deltaMs) {
    if (judgeTextTimer > 0) {
        judgeTextTimer -= deltaMs;
        if (judgeTextTimer <= 0) {
            judgeTextTimer = 0;
            judgeText = L"";
        }
    }
}

void RhythmMode::updateBeatFlash(int deltaMs) {
    if (beatFlashTimer > 0) {
        beatFlashTimer -= deltaMs;
        if (beatFlashTimer <= 0) {
            beatFlashTimer = 0;
            beatFlashOn = false;
        }
    }
}

void RhythmMode::updatePlayerAnimation(int deltaMs) {
    if (!isPlayerMoving) return;

    moveAnimTimer += deltaMs;

    float t = (float)moveAnimTimer / (float)moveAnimDuration;
    if (t >= 1.0f) {
        t = 1.0f;
        isPlayerMoving = false;
    }

    // 더 부드러운 ease-in-out
    float eased = t * t * (3.0f - 2.0f * t);

    visualPlayerX = moveStartX + (moveTargetX - moveStartX) * eased;
    visualPlayerY = moveStartY + (moveTargetY - moveStartY) * eased;
}

void RhythmMode::update(int deltaMs) {

    if (isTitleScreen) {
        return;
    }
    if (isGameClear) {
        return;
    }
    if (preStartCountdown) {
        preStartDelayMs -= deltaMs;

        if (preStartDelayMs <= 0) {
            preStartCountdown = false;
            gameStarted = true;

            StartBGM();
            bgmStarted = true;

            rhythmStartTime = std::chrono::steady_clock::now()
                + std::chrono::milliseconds((int)visualOffsetMs);
            rhythmStarted = true;
            lastSpawnBeatIndex = -1;

            timeAccumulator = 0;

            movedThisBeat = false;
            beatFlashOn = false;
            beatFlashTimer = 0;

            judgeText = L"";
            judgeTextTimer = 0;

            totalBeatCount = 0;
            nextBeatType = 1;
            currentBeatDisplay = 1;

            waves.clear();
        }

        return;
    }

    if (!gameStarted) {
        return;
    }

    updateWaves(deltaMs);

    if (patternAttack && patternAttack->updateAnimation(deltaMs, playerX, playerY)) {
        applyDamage(1);
    }

    if (patternAttack &&
        !pendingPatternChange &&
        patternAttack->getAttackProgress() >= 1.0f) {
        pendingPatternChange = true;
    }

    if (patternAttack && pendingPatternChange && !patternAttack->isAttackActive()) {
        if (currentPatternIndex < 21) {
            currentPatternIndex++;
            createCurrentPattern();
        }
        else {
            patternAttack.reset();   // 마지막 패턴 끝
        }

        pendingPatternChange = false;
    }

    updateTime(deltaMs);
    updateJudgeText(deltaMs);
    updateBeatFlash(deltaMs);
    updatePlayerAnimation(deltaMs);

    if (hitFlashTimer > 0) {
        hitFlashTimer -= deltaMs;
        if (hitFlashTimer < 0) hitFlashTimer = 0;
    }
}

void RhythmMode::drawBox() {
    WORD attr = getAccentAttr();

    for (int x = BOX_LEFT; x <= BOX_RIGHT; x++) {
        putChar(x, BOX_TOP, L'#', attr);
        putChar(x, BOX_BOTTOM, L'#', attr);
    }

    for (int y = BOX_TOP; y <= BOX_BOTTOM; y++) {
        putChar(BOX_LEFT, y, L'#', attr);
        putChar(BOX_RIGHT, y, L'#', attr);
    }
}

void RhythmMode::drawTitleBox() {
    WORD attr = getAccentAttr();

    for (int x = TITLE_LEFT; x <= TITLE_RIGHT; x++) {
        putChar(x, TITLE_TOP, L'#', attr);
        putChar(x, TITLE_BOTTOM, L'#', attr);
    }

    for (int y = TITLE_TOP; y <= TITLE_BOTTOM; y++) {
        putChar(TITLE_LEFT, y, L'#', attr);
        putChar(TITLE_RIGHT, y, L'#', attr);
    }
}

void RhythmMode::drawTime() {
    std::wstring timeText = L"Time : ";
    if (remainMin < 10) timeText += L"0";
    timeText += std::to_wstring(remainMin);
    timeText += L":";
    if (remainSec < 10) timeText += L"0";
    timeText += std::to_wstring(remainSec);

    int centerX = (BOX_LEFT + BOX_RIGHT) / 2;
    int drawX = centerX - (int)timeText.size() / 2;
    int drawY = BOX_TOP + 2;

    putString(drawX, drawY, timeText, getAccentAttr());
}

void RhythmMode::drawGrid() {
    WORD dotAttr = getDimAttr();
    WORD playerAttr = getAccentAttr();

    // 1. 그리드 점
    for (int row = 0; row < GRID_SIZE; row++) {
        for (int col = 0; col < GRID_SIZE; col++) {
            int drawX = GRID_START_X + col * CELL_SPACING_X;
            int drawY = GRID_START_Y + row * CELL_SPACING_Y;
            putString(drawX, drawY, L" ·", dotAttr);
        }
    }

    // 현재 플레이어 위치 계산
    int playerDrawX = GRID_START_X + (int)std::round(visualPlayerX * CELL_SPACING_X);
    int playerDrawY = GRID_START_Y + (int)std::round(visualPlayerY * CELL_SPACING_Y);

    // ⭐ 여기부터 잔상 추가 ⭐
    if (isPlayerMoving) {
        for (int i = 1; i <= 2; i++) {
            float prevT = (float)(moveAnimTimer - i * 25) / (float)moveAnimDuration;
            if (prevT < 0.0f) continue;

            float eased = prevT * prevT * (3.0f - 2.0f * prevT);

            float px = moveStartX + (moveTargetX - moveStartX) * eased;
            float py = moveStartY + (moveTargetY - moveStartY) * eased;

            int tx = GRID_START_X + (int)std::round(px * CELL_SPACING_X);
            int ty = GRID_START_Y + (int)std::round(py * CELL_SPACING_Y);

            putString(tx, ty, L" ·", getDimAttr());  // 잔상
        }
    }

    // 3. 플레이어 (맨 마지막에 그려야 덮임)
    putString(playerDrawX, playerDrawY, L" ♥", playerAttr);
}

int RhythmMode::getVisualPlayerDrawX() {
    return GRID_START_X + (int)std::round(visualPlayerX * CELL_SPACING_X);
}

int RhythmMode::getVisualPlayerDrawY() {
    return GRID_START_Y + (int)std::round(visualPlayerY * CELL_SPACING_Y);
}

void RhythmMode::drawAttacks() {
    if (!patternAttack) return;

    P12th* p12 = dynamic_cast<P12th*>(patternAttack.get());
    if (p12) {
        const P5th& p5 = p12->getP5Effect();

        // =========================
        // 🔴 P5 EFFECT (양옆 벽)
        // =========================
        if (p5.isAttackActive()) {
            float p = p5.getAttackProgress();

            int topY = 4;
            int bottomY = 29;

            int leftStartX = 27;
            int rightStartX = 81;

            int leftEndX = 20;
            int rightEndX = 88;

            WORD mainAttr = getAccentAttr();
            WORD trailAttr1 = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
            WORD trailAttr2 = FOREGROUND_INTENSITY;

            int leftX = (int)std::round(leftStartX + (leftEndX - leftStartX) * p);
            int rightX = (int)std::round(rightStartX + (rightEndX - rightStartX) * p);

            float p1 = p5.getTrailProgress1();
            float p2 = p5.getTrailProgress2();

            int leftTrail1X = (int)std::round(leftStartX + (leftEndX - leftStartX) * p1);
            int rightTrail1X = (int)std::round(rightStartX + (rightEndX - rightStartX) * p1);

            int leftTrail2X = (int)std::round(leftStartX + (leftEndX - leftStartX) * p2);
            int rightTrail2X = (int)std::round(rightStartX + (rightEndX - rightStartX) * p2);

            const int THICKNESS = 3;

            for (int y = topY; y <= bottomY; y++) {
                for (int dx = 0; dx < THICKNESS; dx++) {
                    putChar(leftTrail2X + dx, y, L'░', trailAttr2);
                    putChar(rightTrail2X - dx, y, L'░', trailAttr2);
                }

                for (int dx = 0; dx < THICKNESS; dx++) {
                    putChar(leftTrail1X + dx, y, L'▒', trailAttr1);
                    putChar(rightTrail1X - dx, y, L'▒', trailAttr1);
                }

                for (int dx = 0; dx < THICKNESS; dx++) {
                    putChar(leftX + dx, y, L'#', mainAttr);
                    putChar(rightX - dx, y, L'#', mainAttr);
                }
            }
        }

        // =========================
        // 🟡 WARNING
        // =========================
        if (p12->isWarningActive()) {
            std::vector<AttackCell> cells;

            if (p12->getCurrentWarningGroup() == 0) cells = p12->getRedCells();
            else if (p12->getCurrentWarningGroup() == 1) cells = p12->getOrangeCells();
            else if (p12->getCurrentWarningGroup() == 2) cells = p12->getYellowCells();
            else if (p12->getCurrentWarningGroup() == 3) cells = p12->getBlueCells();
            else if (p12->getCurrentWarningGroup() == 4) cells = p12->getPurpleCells();

            for (const auto& c : cells) {
                int cx = getCellCenterX(c.gx);
                int cy = getCellCenterY(c.gy);

                if (playerX == c.gx && playerY == c.gy)
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                else
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
            }
        }

        // =========================
        // 🔵 P12 EXPLOSION
        // 현재 단계만 완전한 폭발 애니메이션으로 출력
        // =========================
        if (p12->isAttackActive()) {
            std::vector<AttackCell> targetCells;

            if (p12->getCurrentAttackGroup() == 0) targetCells = p12->getRedCells();
            else if (p12->getCurrentAttackGroup() == 1) targetCells = p12->getOrangeCells();
            else if (p12->getCurrentAttackGroup() == 2) targetCells = p12->getYellowCells();
            else if (p12->getCurrentAttackGroup() == 3) targetCells = p12->getBlueCells();
            else if (p12->getCurrentAttackGroup() == 4) targetCells = p12->getPurpleCells();

            float p = p12->getStageAttackProgress();

            for (const auto& cell : targetCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (p < 0.18f) putString(cx, cy, L"■", getAccentAttr());
                else if (p < 0.38f) putString(cx - 1, cy, L"[■]", getAccentAttr());
                else if (p < 0.62f) putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
                else if (p < 0.82f) putString(cx - 1, cy, L"[□]", getAccentAttr());
                else putString(cx, cy, L"□", getAccentAttr());
            }
        }
        return;
    }

    P14th* p14 = dynamic_cast<P14th*>(patternAttack.get());
    if (p14) {
        const P5th& p5 = p14->getP5Effect();

        // =========================
        // 🔴 P5 EFFECT (양옆 벽)
        // =========================
        if (p5.isAttackActive()) {
            float p = p5.getAttackProgress();

            int topY = 4;
            int bottomY = 29;

            int leftStartX = 27;
            int rightStartX = 81;

            int leftEndX = 20;
            int rightEndX = 88;

            WORD mainAttr = getAccentAttr();
            WORD trailAttr1 = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
            WORD trailAttr2 = FOREGROUND_INTENSITY;

            int leftX = (int)std::round(leftStartX + (leftEndX - leftStartX) * p);
            int rightX = (int)std::round(rightStartX + (rightEndX - rightStartX) * p);

            float p1 = p5.getTrailProgress1();
            float p2 = p5.getTrailProgress2();

            int leftTrail1X = (int)std::round(leftStartX + (leftEndX - leftStartX) * p1);
            int rightTrail1X = (int)std::round(rightStartX + (rightEndX - rightStartX) * p1);

            int leftTrail2X = (int)std::round(leftStartX + (leftEndX - leftStartX) * p2);
            int rightTrail2X = (int)std::round(rightStartX + (rightEndX - rightStartX) * p2);

            const int THICKNESS = 3;

            for (int y = topY; y <= bottomY; y++) {
                for (int dx = 0; dx < THICKNESS; dx++) {
                    putChar(leftTrail2X + dx, y, L'░', trailAttr2);
                    putChar(rightTrail2X - dx, y, L'░', trailAttr2);
                }

                for (int dx = 0; dx < THICKNESS; dx++) {
                    putChar(leftTrail1X + dx, y, L'▒', trailAttr1);
                    putChar(rightTrail1X - dx, y, L'▒', trailAttr1);
                }

                for (int dx = 0; dx < THICKNESS; dx++) {
                    putChar(leftX + dx, y, L'#', mainAttr);
                    putChar(rightX - dx, y, L'#', mainAttr);
                }
            }
        }

        // =========================
        // 🟡 WARNING
        // =========================
        if (p14->isWarningActive()) {
            std::vector<AttackCell> cells;

            if (p14->getCurrentWarningGroup() == 0) cells = p14->getRedCells();
            else if (p14->getCurrentWarningGroup() == 1) cells = p14->getOrangeCells();
            else if (p14->getCurrentWarningGroup() == 2) cells = p14->getYellowCells();

            for (const auto& c : cells) {
                int cx = getCellCenterX(c.gx);
                int cy = getCellCenterY(c.gy);

                if (playerX == c.gx && playerY == c.gy)
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                else
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
            }
        }

        // =========================
        // 🔵 P14 EXPLOSION
        // =========================
        if (p14->isAttackActive()) {
            std::vector<AttackCell> targetCells;

            if (p14->getCurrentAttackGroup() == 0) targetCells = p14->getRedCells();
            else if (p14->getCurrentAttackGroup() == 1) targetCells = p14->getOrangeCells();
            else if (p14->getCurrentAttackGroup() == 2) targetCells = p14->getYellowCells();

            float p = p14->getVisualStageAttackProgress();

            for (const auto& cell : targetCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (p < 0.18f) putString(cx, cy, L"■", getAccentAttr());
                else if (p < 0.38f) putString(cx - 1, cy, L"[■]", getAccentAttr());
                else if (p < 0.62f) putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
                else if (p < 0.82f) putString(cx - 1, cy, L"[□]", getAccentAttr());
                else putString(cx, cy, L"□", getAccentAttr());
            }
        }

        return;
    }

    P4th* p4 = dynamic_cast<P4th*>(patternAttack.get());
    if (p4) {
        const auto& cells = p4->getCells();

        if (p4->isWarningActive()) {
            // [!] 표시
            for (const auto& cell : cells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // [!] 사이에 움직이는 '-' 표시
            for (int row : p4->getTargetRows()) {
                std::vector<AttackCell> rowCells;
                for (const auto& cell : cells) {
                    if (cell.gy == row) {
                        rowCells.push_back(cell);
                    }
                }

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {
                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;

                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p4->getWarningLineOffset();
                    int pos = phase % width;

                    // 오른쪽 -> 왼쪽 이동
                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        if (p4->isAttackActive()) {
            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p4->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p4->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p4->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            for (int row : p4->getTargetRows()) {
                int centerY = GRID_START_Y + row * CELL_SPACING_Y;

                putString(laserX, centerY - 1, topLine, getAccentAttr());
                putString(laserX, centerY, beamLine, getAccentAttr());
                putString(laserX, centerY + 1, bottomLine, getAccentAttr());
            }
        }

        return;
    }

    PatternLineLaser* laser = dynamic_cast<PatternLineLaser*>(patternAttack.get());
    if (laser) {
        int row = laser->getTargetRow();
        int centerY = GRID_START_Y + row * CELL_SPACING_Y;

        const auto& cells = laser->getCells();

        if (laser->isWarningActive()) {
            for (const auto& cell : cells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // 추가: [!]를 건드리지 않고, 위아래로 움직이는 점선 경고 라인
            for (size_t i = 0; i + 1 < cells.size(); i++) {
                int x1 = getCellCenterX(cells[i].gx);
                int x2 = getCellCenterX(cells[i + 1].gx);
                int y = getCellCenterY(cells[i].gy);

                int startX = x1 + 3;
                int endX = x2 - 3;

                if (endX < startX) continue;

                std::wstring dashLine;
                dashLine.reserve(endX - startX + 1);

                int phase = laser->getWarningLineOffset();

                for (size_t i = 0; i + 1 < cells.size(); i++) {
                    int x1 = getCellCenterX(cells[i].gx);
                    int x2 = getCellCenterX(cells[i + 1].gx);
                    int y = getCellCenterY(cells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;

                    if (endX < startX) continue;

                    int width = endX - startX + 1;

                    // ⭐ 핵심: 단 하나의 '-'만 이동
                    int pos = phase % width;

                    putChar(endX - pos, y, L'-', getAccentAttr());
                }

                putString(startX, y, dashLine, getAccentAttr());
            }
        }

        if (laser->isAttackActive()) {
            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, laser->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, laser->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (laser->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            putString(laserX, centerY - 1, topLine, getAccentAttr());
            putString(laserX, centerY, beamLine, getAccentAttr());
            putString(laserX, centerY + 1, bottomLine, getAccentAttr());
        }

        return;
    }
    P8th* p8 = dynamic_cast<P8th*>(patternAttack.get());
    if (p8) {
        if (p8->isWarningActive()) {
            std::vector<AttackCell> warningCells;

            if (p8->getCurrentWarningGroup() == 0) {
                warningCells = p8->getTopCells();
            }
            else if (p8->getCurrentWarningGroup() == 1) {
                warningCells = p8->getBottomCells();
            }
            else if (p8->getCurrentWarningGroup() == 2) {
                warningCells = p8->getTopCells();
                const auto& bottom = p8->getBottomCells();
                warningCells.insert(warningCells.end(), bottom.begin(), bottom.end());
            }

            // [!] 표시
            for (const auto& cell : warningCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // P4th처럼 [!] 사이에 '-' 하나가 흐르게 표시
            std::vector<int> rows;

            if (p8->getCurrentWarningGroup() == 0) {
                rows = p8->getTopRows();
            }
            else if (p8->getCurrentWarningGroup() == 1) {
                rows = p8->getBottomRows();
            }
            else if (p8->getCurrentWarningGroup() == 2) {
                rows = p8->getTopRows();
                const auto& b = p8->getBottomRows();
                rows.insert(rows.end(), b.begin(), b.end());
            }

            for (int row : rows) {
                std::vector<AttackCell> rowCells;

                for (const auto& cell : warningCells) {
                    if (cell.gy == row) {
                        rowCells.push_back(cell);
                    }
                }

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {
                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;

                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p8->getAnimOffset();
                    int pos = phase % width;

                    // P4th와 동일하게 오른쪽 -> 왼쪽 이동
                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        if (p8->isAttackActive()) {
            const auto& rows =
                (p8->getCurrentAttackGroup() == 0)
                ? p8->getTopRows()
                : p8->getBottomRows();

            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p8->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p8->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p8->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            for (int row : rows) {
                int centerY = GRID_START_Y + row * CELL_SPACING_Y;

                putString(laserX, centerY - 1, topLine, getAccentAttr());
                putString(laserX, centerY, beamLine, getAccentAttr());
                putString(laserX, centerY + 1, bottomLine, getAccentAttr());
            }
        }

        return;
    }
    P9th* p9 = dynamic_cast<P9th*>(patternAttack.get());
    if (p9) {

        // ======================
        // 🔶 경고 표시
        // ======================
        if (p9->isWarningActive()) {

            std::vector<AttackCell> warningCells;

            if (p9->getCurrentWarningGroup() == 0) {
                warningCells = p9->getTopCells();
            }
            else if (p9->getCurrentWarningGroup() == 1) {
                warningCells = p9->getBottomCells();
            }
            else if (p9->getCurrentWarningGroup() == 2) {
                warningCells = p9->getTopCells();
                const auto& b = p9->getBottomCells();
                warningCells.insert(warningCells.end(), b.begin(), b.end());
            }

            // [!] 표시
            for (const auto& cell : warningCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // ===== P4th 스타일 '-' 흐름 =====
            std::vector<int> rows;

            if (p9->getCurrentWarningGroup() == 0) {
                rows = p9->getTopRows();
            }
            else if (p9->getCurrentWarningGroup() == 1) {
                rows = p9->getBottomRows();
            }
            else if (p9->getCurrentWarningGroup() == 2) {
                rows = p9->getTopRows();
                const auto& b = p9->getBottomRows();
                rows.insert(rows.end(), b.begin(), b.end());
            }

            for (int row : rows) {

                std::vector<AttackCell> rowCells;

                for (const auto& cell : warningCells) {
                    if (cell.gy == row) {
                        rowCells.push_back(cell);
                    }
                }

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {

                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;

                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p9->getAnimOffset();
                    int pos = phase % width;

                    // 👉 오른쪽 → 왼쪽 이동
                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        // ======================
        // 🔶 레이저 공격
        // ======================
        if (p9->isAttackActive()) {

            const auto& rows =
                (p9->getCurrentAttackGroup() == 0)
                ? p9->getTopRows()
                : p9->getBottomRows();

            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p9->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p9->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p9->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            for (int row : rows) {
                int centerY = GRID_START_Y + row * CELL_SPACING_Y;

                putString(laserX, centerY - 1, topLine, getAccentAttr());
                putString(laserX, centerY, beamLine, getAccentAttr());
                putString(laserX, centerY + 1, bottomLine, getAccentAttr());
            }
        }

        return;
    }

    P10th* p10 = dynamic_cast<P10th*>(patternAttack.get());
    if (p10) {

        if (p10->isWarningActive()) {
            std::vector<AttackCell> warningCells;
            std::vector<int> rows;

            if (p10->getCurrentWarningGroup() == 0) {
                warningCells = p10->getRedCells();
                rows = p10->getRedRows();
            }
            else if (p10->getCurrentWarningGroup() == 1) {
                warningCells = p10->getRedCells();
                const auto& orange = p10->getOrangeCells();
                warningCells.insert(warningCells.end(), orange.begin(), orange.end());

                rows = p10->getRedRows();
                auto orangeRows = p10->getOrangeRows();
                rows.insert(rows.end(), orangeRows.begin(), orangeRows.end());
            }

            // [!] 표시
            for (const auto& cell : warningCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // - 흐름
            for (int row : rows) {
                std::vector<AttackCell> rowCells;

                for (const auto& cell : warningCells) {
                    if (cell.gy == row) {
                        rowCells.push_back(cell);
                    }
                }

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {
                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;
                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p10->getAnimOffset();
                    int pos = phase % width;

                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        if (p10->isAttackActive()) {
            std::vector<int> rows;

            if (p10->getCurrentAttackGroup() == 0) {
                rows = p10->getRedRows();
            }
            else if (p10->getCurrentAttackGroup() == 1) {
                rows = p10->getOrangeRows();
            }

            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p10->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p10->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p10->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            for (int row : rows) {
                int centerY = GRID_START_Y + row * CELL_SPACING_Y;

                putString(laserX, centerY - 1, topLine, getAccentAttr());
                putString(laserX, centerY, beamLine, getAccentAttr());
                putString(laserX, centerY + 1, bottomLine, getAccentAttr());
            }
        }

        return;
    }

    P15th* p15 = dynamic_cast<P15th*>(patternAttack.get());
    if (p15) {

        if (p15->isWarningActive()) {
            std::vector<AttackCell> warningCells = p15->getActiveWarningCells();
            std::vector<int> rows = p15->getActiveWarningRows();

            // [!] 표시
            for (const auto& cell : warningCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // - 흐름
            for (int row : rows) {
                const auto& rowCells = p15->getRowCells(row);

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {
                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;
                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p15->getAnimOffset();
                    int pos = phase % width;

                    // 오른쪽 -> 왼쪽 흐름
                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        if (p15->isAttackActive()) {
            int row = p15->getCurrentAttackRow();

            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p15->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p15->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p15->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            int centerY = GRID_START_Y + row * CELL_SPACING_Y;

            putString(laserX, centerY - 1, topLine, getAccentAttr());
            putString(laserX, centerY, beamLine, getAccentAttr());
            putString(laserX, centerY + 1, bottomLine, getAccentAttr());
        }

        return;
    }

    P11th* p11 = dynamic_cast<P11th*>(patternAttack.get());
    if (p11) {
        if (p11->isWarningActive()) {
            std::vector<AttackCell> warningCells;
            std::vector<int> rows;

            if (p11->getCurrentWarningGroup() == 0) {
                warningCells = p11->getRedCells();
                rows = std::vector<int>(p11->getRedRows().begin(), p11->getRedRows().end());
            }
            else if (p11->getCurrentWarningGroup() == 1) {
                warningCells = p11->getRedCells();
                const auto& orange = p11->getOrangeCells();
                warningCells.insert(warningCells.end(), orange.begin(), orange.end());

                rows = std::vector<int>(p11->getRedRows().begin(), p11->getRedRows().end());
                rows.insert(rows.end(), p11->getOrangeRows().begin(), p11->getOrangeRows().end());
            }
            else if (p11->getCurrentWarningGroup() == 2) {
                warningCells = p11->getRedCells();
                const auto& orange = p11->getOrangeCells();
                const auto& yellow = p11->getYellowCells();

                warningCells.insert(warningCells.end(), orange.begin(), orange.end());
                warningCells.insert(warningCells.end(), yellow.begin(), yellow.end());

                rows = std::vector<int>(p11->getRedRows().begin(), p11->getRedRows().end());
                rows.insert(rows.end(), p11->getOrangeRows().begin(), p11->getOrangeRows().end());
                rows.insert(rows.end(), p11->getYellowRows().begin(), p11->getYellowRows().end());
            }
            else if (p11->getCurrentWarningGroup() == 3) {
                warningCells = p11->getOrangeCells();
                const auto& yellow = p11->getYellowCells();
                warningCells.insert(warningCells.end(), yellow.begin(), yellow.end());

                rows = std::vector<int>(p11->getOrangeRows().begin(), p11->getOrangeRows().end());
                rows.insert(rows.end(), p11->getYellowRows().begin(), p11->getYellowRows().end());
            }
            else if (p11->getCurrentWarningGroup() == 4) {
                warningCells = p11->getYellowCells();
                rows = std::vector<int>(p11->getYellowRows().begin(), p11->getYellowRows().end());
            }

            for (const auto& cell : warningCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            for (int row : rows) {
                std::vector<AttackCell> rowCells;

                for (const auto& cell : warningCells) {
                    if (cell.gy == row) {
                        rowCells.push_back(cell);
                    }
                }

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {
                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;
                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p11->getAnimOffset();
                    int pos = phase % width;

                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        if (p11->isAttackActive()) {
            std::vector<int> rows;

            if (p11->getCurrentAttackGroup() == 0) {
                rows = std::vector<int>(p11->getRedRows().begin(), p11->getRedRows().end());
            }
            else if (p11->getCurrentAttackGroup() == 1) {
                rows = std::vector<int>(p11->getOrangeRows().begin(), p11->getOrangeRows().end());
            }
            else if (p11->getCurrentAttackGroup() == 2) {
                rows = std::vector<int>(p11->getYellowRows().begin(), p11->getYellowRows().end());
            }

            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p11->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p11->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p11->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            for (int row : rows) {
                int centerY = GRID_START_Y + row * CELL_SPACING_Y;

                putString(laserX, centerY - 1, topLine, getAccentAttr());
                putString(laserX, centerY, beamLine, getAccentAttr());
                putString(laserX, centerY + 1, bottomLine, getAccentAttr());
            }
        }

        return;
    }

    P13th* p13 = dynamic_cast<P13th*>(patternAttack.get());
    if (p13) {

        // ======================
        // 🔶 경고 표시
        // ======================
        if (p13->isWarningActive()) {
            std::vector<AttackCell> warningCells;
            std::vector<int> rows;

            if (p13->getCurrentWarningGroup() == 0) {
                warningCells = p13->getTopBlueCells();
                rows = p13->getTopBlueRows();
            }
            else if (p13->getCurrentWarningGroup() == 1) {
                warningCells = p13->getTopBlueCells();
                const auto& bottom = p13->getBottomBlueCells();
                warningCells.insert(warningCells.end(), bottom.begin(), bottom.end());

                rows = p13->getTopBlueRows();
                auto bottomRows = p13->getBottomBlueRows();
                rows.insert(rows.end(), bottomRows.begin(), bottomRows.end());
            }
            else if (p13->getCurrentWarningGroup() == 2 || p13->getCurrentWarningGroup() == 3) {
                warningCells = p13->getTopBlueCells();

                const auto& bottom = p13->getBottomBlueCells();
                const auto& purple = p13->getPurpleCells();

                warningCells.insert(warningCells.end(), bottom.begin(), bottom.end());
                warningCells.insert(warningCells.end(), purple.begin(), purple.end());

                rows = p13->getTopBlueRows();
                auto bottomRows = p13->getBottomBlueRows();
                auto purpleRows = p13->getPurpleRows();

                rows.insert(rows.end(), bottomRows.begin(), bottomRows.end());
                rows.insert(rows.end(), purpleRows.begin(), purpleRows.end());
            }

            // [!] 표시
            for (const auto& cell : warningCells) {
                int cx = getCellCenterX(cell.gx);
                int cy = getCellCenterY(cell.gy);

                if (playerX == cell.gx && playerY == cell.gy) {
                    putString(cx - 1, cy, L"[♥]", getAccentAttr());
                }
                else {
                    putString(cx - 1, cy, L"[!]", getAccentAttr());
                }
            }

            // P10th 스타일: [!] 사이에 '-' 하나가 흐르도록
            for (int row : rows) {
                std::vector<AttackCell> rowCells;

                for (const auto& cell : warningCells) {
                    if (cell.gy == row) {
                        rowCells.push_back(cell);
                    }
                }

                for (size_t i = 0; i + 1 < rowCells.size(); i++) {
                    int x1 = getCellCenterX(rowCells[i].gx);
                    int x2 = getCellCenterX(rowCells[i + 1].gx);
                    int y = getCellCenterY(rowCells[i].gy);

                    int startX = x1 + 2;
                    int endX = x2 - 2;
                    if (endX < startX) continue;

                    int width = endX - startX + 1;
                    int phase = p13->getAnimOffset();
                    int pos = phase % width;

                    // 오른쪽 -> 왼쪽 이동
                    putChar(endX - pos, y, L'-', getAccentAttr());
                }
            }
        }

        // ======================
        // 🔶 레이저 공격
        // ======================
        if (p13->isAttackActive()) {
            std::vector<int> rows;

            rows = p13->getTopBlueRows();
            {
                auto bottomRows = p13->getBottomBlueRows();
                auto purpleRows = p13->getPurpleRows();

                rows.insert(rows.end(), bottomRows.begin(), bottomRows.end());
                rows.insert(rows.end(), purpleRows.begin(), purpleRows.end());
            }

            int laserX = GRID_START_X - 2;
            int laserLength = GRID_SIZE * CELL_SPACING_X + 4;

            std::wstring topBase = L"===---";
            std::wstring bottomBase = L"---===";

            std::wstring topLine = ShiftPattern(topBase, p13->getAnimOffset(), laserLength);
            std::wstring bottomLine = ShiftPattern(bottomBase, p13->getAnimOffset(), laserLength);

            std::wstring beamLine;
            if (p13->getBeamToggle()) {
                beamLine = RepeatWide(L"#", laserLength);
            }
            else {
                beamLine = RepeatWide(L"▒", laserLength);
            }

            for (int row : rows) {
                int centerY = GRID_START_Y + row * CELL_SPACING_Y;

                putString(laserX, centerY - 1, topLine, getAccentAttr());
                putString(laserX, centerY, beamLine, getAccentAttr());
                putString(laserX, centerY + 1, bottomLine, getAccentAttr());
            }
        }

        return;
    }

    const auto& cells = patternAttack->getCells();

    // 일반 패턴 경고 표시
    if (patternAttack->isWarningActive()) {
        drawWarningCells(cells, patternAttack->getRevealedCount());
    }

    // 일반 패턴 폭발 표시
    if (patternAttack->isAttackActive()) {
        float p = patternAttack->getAttackProgress();

        P2nd* p2 = dynamic_cast<P2nd*>(patternAttack.get());
        P3rd* p3 = dynamic_cast<P3rd*>(patternAttack.get());
        P7th* p7 = dynamic_cast<P7th*>(patternAttack.get());

        if (p2) {
            int start = p2->getExplosionStartIndex();
            int end = p2->getExplosionEndIndex();

            for (int i = start; i < end && i < (int)cells.size(); i++) {
                int cx = getCellCenterX(cells[i].gx);
                int cy = getCellCenterY(cells[i].gy);

                if (p < 0.18f) {
                    putString(cx, cy, L"■", getAccentAttr());
                }
                else if (p < 0.38f) {
                    putString(cx - 1, cy, L"[■]", getAccentAttr());
                }
                else if (p < 0.62f) {
                    putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
                }
                else if (p < 0.82f) {
                    putString(cx - 1, cy, L"[□]", getAccentAttr());
                }
                else {
                    putString(cx, cy, L"□", getAccentAttr());
                }
            }
        }
        else if (p3) {
            int start = p3->getExplosionStartIndex();
            int end = p3->getExplosionEndIndex();

            for (int i = start; i < end && i < (int)cells.size(); i++) {
                int cx = getCellCenterX(cells[i].gx);
                int cy = getCellCenterY(cells[i].gy);

                if (p < 0.18f) {
                    putString(cx, cy, L"■", getAccentAttr());
                }
                else if (p < 0.38f) {
                    putString(cx - 1, cy, L"[■]", getAccentAttr());
                }
                else if (p < 0.62f) {
                    putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
                }
                else if (p < 0.82f) {
                    putString(cx - 1, cy, L"[□]", getAccentAttr());
                }
                else {
                    putString(cx, cy, L"□", getAccentAttr());
                }
            }
        }
        else if (p7) {
            int start = p7->getExplosionStartIndex();
            int end = p7->getExplosionEndIndex();

            for (int i = start; i < end && i < (int)cells.size(); i++) {
                int cx = getCellCenterX(cells[i].gx);
                int cy = getCellCenterY(cells[i].gy);

                if (p < 0.18f) {
                    putString(cx, cy, L"■", getAccentAttr());
                }
                else if (p < 0.38f) {
                    putString(cx - 1, cy, L"[■]", getAccentAttr());
                }
                else if (p < 0.62f) {
                    putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
                }
                else if (p < 0.82f) {
                    putString(cx - 1, cy, L"[□]", getAccentAttr());
                }
                else {
                    putString(cx, cy, L"□", getAccentAttr());
                }
            }
        }
        else {
            int explodeCount = patternAttack->getExplosionRevealCount();

            if (explodeCount >= 0) {
                if (explodeCount > 0) {
                    drawExplosionCells(cells, explodeCount, p);
                }
            }
            else {
                drawExplosionCells(cells, p);
            }
        }

        P5th* p5 = dynamic_cast<P5th*>(patternAttack.get());
        if (p5) {
            if (p5->isAttackActive()) {
                float p = p5->getAttackProgress();

                int topY = 4;
                int bottomY = 29;

                int leftStartX = 27;
                int rightStartX = 81;

                int leftEndX = 20;
                int rightEndX = 88;

                WORD mainAttr = getAccentAttr();
                WORD trailAttr1 = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
                WORD trailAttr2 = FOREGROUND_INTENSITY;

                // 현재 위치
                int leftX = (int)std::round(leftStartX + (leftEndX - leftStartX) * p);
                int rightX = (int)std::round(rightStartX + (rightEndX - rightStartX) * p);

                // ♥처럼 "조금 전 위치"를 다시 계산해서 잔상 만들기
                float p1 = p5->getTrailProgress1();
                float p2 = p5->getTrailProgress2();

                int leftTrail1X = (int)std::round(leftStartX + (leftEndX - leftStartX) * p1);
                int rightTrail1X = (int)std::round(rightStartX + (rightEndX - rightStartX) * p1);

                int leftTrail2X = (int)std::round(leftStartX + (leftEndX - leftStartX) * p2);
                int rightTrail2X = (int)std::round(rightStartX + (rightEndX - rightStartX) * p2);

                const int THICKNESS = 3;

                for (int y = topY; y <= bottomY; y++) {
                    // 가장 오래된 잔상
                    for (int dx = 0; dx < THICKNESS; dx++) {
                        putChar(leftTrail2X + dx, y, L'░', trailAttr2);
                        putChar(rightTrail2X - dx, y, L'░', trailAttr2);
                    }

                    // 조금 전 잔상
                    for (int dx = 0; dx < THICKNESS; dx++) {
                        putChar(leftTrail1X + dx, y, L'▒', trailAttr1);
                        putChar(rightTrail1X - dx, y, L'▒', trailAttr1);
                    }

                    // 현재 위치
                    for (int dx = 0; dx < THICKNESS; dx++) {
                        putChar(leftX + dx, y, L'#', mainAttr);
                        putChar(rightX - dx, y, L'#', mainAttr);
                    }
                }
            }

            return;
        }
    }
}

void RhythmMode::drawExplosionCells(const std::vector<AttackCell>& cells, float p) {
    for (const auto& cell : cells) {
        int cx = getCellCenterX(cell.gx);
        int cy = getCellCenterY(cell.gy);

        if (p < 0.18f) {
            putString(cx, cy, L"■", getAccentAttr());
        }
        else if (p < 0.38f) {
            putString(cx - 1, cy, L"[■]", getAccentAttr());
        }
        else if (p < 0.62f) {
            putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
        }
        else if (p < 0.82f) {
            putString(cx - 1, cy, L"[□]", getAccentAttr());
        }
        else {
            putString(cx, cy, L"□", getAccentAttr());
        }
    }
}

void RhythmMode::drawExplosionCells(const std::vector<AttackCell>& cells, int count, float p) {
    for (int i = 0; i < count && i < (int)cells.size(); i++) {
        int cx = getCellCenterX(cells[i].gx);
        int cy = getCellCenterY(cells[i].gy);

        if (p < 0.18f) {
            putString(cx, cy, L"■", getAccentAttr());
        }
        else if (p < 0.38f) {
            putString(cx - 1, cy, L"[■]", getAccentAttr());
        }
        else if (p < 0.62f) {
            putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
        }
        else if (p < 0.82f) {
            putString(cx - 1, cy, L"[□]", getAccentAttr());
        }
        else {
            putString(cx, cy, L"□", getAccentAttr());
        }
    }
}

void RhythmMode::drawWarningCells(const std::vector<AttackCell>& cells, int count) {
    for (int i = 0; i < count && i < (int)cells.size(); i++) {
        int cx = getCellCenterX(cells[i].gx);
        int cy = getCellCenterY(cells[i].gy);

        if (playerX == cells[i].gx && playerY == cells[i].gy) {
            putString(cx - 1, cy, L"[♥]", getAccentAttr());
        }
        else {
            putString(cx - 1, cy, L"[!]", getAccentAttr());
        }
    }
}

void RhythmMode::drawExplosionCellsRange(const std::vector<AttackCell>& cells, int start, int end, float p) {
    int count = (int)cells.size();

    start = (std::max)(0, start);
    end = (std::min)(end, count);

    for (int i = start; i < end; i++) {
        int cx = getCellCenterX(cells[i].gx);
        int cy = getCellCenterY(cells[i].gy);

        if (p < 0.18f) {
            putString(cx, cy, L"■", getAccentAttr());
        }
        else if (p < 0.38f) {
            putString(cx - 1, cy, L"[■]", getAccentAttr());
        }
        else if (p < 0.62f) {
            putString(cx - 2, cy, L"[ □ ]", getAccentAttr());
        }
        else if (p < 0.82f) {
            putString(cx - 1, cy, L"[□]", getAccentAttr());
        }
        else {
            putString(cx, cy, L"□", getAccentAttr());
        }
    }
}

void RhythmMode::drawJudgeText() {
    if (judgeText.empty() || judgeTextTimer <= 0) return;

    int centerX = (BOX_LEFT + BOX_RIGHT) / 2;
    int drawY = BOX_BOTTOM - 5;
    int drawX = centerX - (int)judgeText.size() / 2;

    putString(drawX, drawY, judgeText, getAccentAttr());
}

void RhythmMode::drawMetronome() {
    int centerX = (BOX_LEFT + BOX_RIGHT) / 2;
    int lineY = BOX_BOTTOM - 2;
    int waveY = lineY - 1;

    putChar(centerX, waveY, L'O', getAccentAttr());

    for (int i = -40; i <= 40; i += 4) {
        int x = centerX + i;
        if (i == 0) continue;
        if (x > BOX_LEFT && x < BOX_RIGHT) {
            putChar(x, lineY, L'|', getDimAttr());
        }
    }

    double elapsedMs = getRhythmElapsedMs();

    for (const auto& w : waves) {
        double life = elapsedMs - w.spawnMs;
        if (life < 0.0 || life >= WAVE_LIFETIME_MS) continue;

        double t = life / WAVE_LIFETIME_MS;
        double offsetF = WAVE_MAX_OFFSET - (WAVE_MAX_OFFSET - WAVE_MIN_OFFSET) * t;
        int offset = (int)std::round(offsetF);

        int leftX = centerX - offset;
        int rightX = centerX + offset;

        if (leftX > BOX_LEFT) putChar(leftX, waveY, L'(', getAccentAttr());
        if (rightX < BOX_RIGHT) putChar(rightX, waveY, L')', getAccentAttr());
    }

    std::wstring beatInfo = L"4/4 Beat: " + std::to_wstring(currentBeatDisplay);
    putString(centerX - 6, lineY + 2, beatInfo, getAccentAttr());
}

void RhythmMode::drawTitleScreen() {
    int centerX = (TITLE_LEFT + TITLE_RIGHT) / 2;
    int centerY = (TITLE_TOP + TITLE_BOTTOM) / 2;

    std::wstring title = L"Rhythm Game";
    std::wstring sub1 = L"Press SPACE to Start";
    std::wstring sub2 = L"Press ESC to Exit";
    std::wstring sub3 = L"WASD / Arrow Keys";
    std::wstring sub4 = L"Move on Beat";

    putString(centerX - (int)title.size() / 2, centerY - 5, title, getAccentAttr());
    putString(centerX - (int)sub1.size() / 2, centerY - 1, sub1, getAccentAttr());
    putString(centerX - (int)sub2.size() / 2, centerY + 2, sub2, getDimAttr());
    putString(centerX - (int)sub3.size() / 2, centerY + 5, sub3, getDimAttr());
    putString(centerX - (int)sub4.size() / 2, centerY + 7, sub4, getDimAttr());

    drawTitleBox();
}

void RhythmMode::createCurrentPattern() {

    int startAdvanceMs = 0;
    if (currentPatternIndex == 5)  {
        startAdvanceMs = 360;   // 두 번째 P2, P3만 조금 빠르게 시작
    }
    else if ( currentPatternIndex == 6) {
        startAdvanceMs = 180;   // 두 번째 P2, P3만 조금 빠르게 시작
    }

    //if (currentPatternIndex == 7) {
    //    waitingNextPatternCreate = true;
    //    nextPatternDelayMs = 180;      // 원하는 만큼 조절
    //    nextPatternDelayTimer = nextPatternDelayMs;
    //}

    if (currentPatternIndex == 0) {
        patternAttack = std::make_unique<P1st>();
    }
    else if (currentPatternIndex == 1) {
        patternAttack = std::make_unique<P2nd>();
    }
    else if (currentPatternIndex == 2) {
        patternAttack = std::make_unique<P3rd>();
    }
    else if (currentPatternIndex == 3) {
        patternAttack = std::make_unique<P4th>();
    }
    else if (currentPatternIndex == 4) {
        patternAttack = std::make_unique<P5th>();
    }
    else if (currentPatternIndex == 5) {
        patternAttack = std::make_unique<P2nd>();
    }
    else if (currentPatternIndex == 6) {
        patternAttack = std::make_unique<P3rd>();
    }
    else if (currentPatternIndex == 7) {
        patternAttack = std::make_unique<P6th>();
    }
    else if (currentPatternIndex == 8) {
        patternAttack = std::make_unique<P7th>();
    }
    else if (currentPatternIndex == 9) {
        patternAttack = std::make_unique<P8th>();
    }
    else if (currentPatternIndex == 10) {
        patternAttack = std::make_unique<P7th>();
    }
    else if (currentPatternIndex == 11) {
        patternAttack = std::make_unique<P9th>();
    }
    else if (currentPatternIndex == 12) {
        patternAttack = std::make_unique<P5th>();
    }
    else if (currentPatternIndex == 13) {
        patternAttack = std::make_unique<P7th>();
    }
    else if (currentPatternIndex == 14) {
        patternAttack = std::make_unique<P10th>();
    }
    else if (currentPatternIndex == 15) {
        patternAttack = std::make_unique<P7th>();
    }
    else if (currentPatternIndex == 16) {
        patternAttack = std::make_unique<P11th>();
    }
    else if (currentPatternIndex == 17) {
        patternAttack = std::make_unique<P12th>();
    }
    else if (currentPatternIndex == 18) {
        patternAttack = std::make_unique<P13th>();
    }
    else if (currentPatternIndex == 19) {
        patternAttack = std::make_unique<P14th>();
    }
    else if (currentPatternIndex == 20) {
        patternAttack = std::make_unique<P15th>();
    }
    else if (currentPatternIndex == 21) {
        patternAttack = std::make_unique<P5th>();
    }
    else {
        patternAttack.reset();
    }

    if (!patternAttack) return;

    patternAttack->init();

    if (startAdvanceMs > 0) {
        patternAttack->updateAnimation(startAdvanceMs, playerX, playerY);
    }
}

void RhythmMode::renderToConsole() {
    SMALL_RECT rect = { 0, 0, (SHORT)(SCREEN_WIDTH - 1), (SHORT)(SCREEN_HEIGHT - 1) };
    COORD bufSize = { (SHORT)SCREEN_WIDTH, (SHORT)SCREEN_HEIGHT };
    COORD bufCoord = { 0, 0 };

    WriteConsoleOutputW(
        hBuffers[currentBuffer],
        &screenBuf[0][0],
        bufSize,
        bufCoord,
        &rect
    );

    SetConsoleActiveScreenBuffer(hBuffers[currentBuffer]);
    currentBuffer = 1 - currentBuffer;
}

void RhythmMode::render() {
    clearBuffer();

    if (isTitleScreen) {
        drawTitleScreen();
        drawBox();
    }
    else {
        drawTime();
        drawHp();
        drawGrid();
        drawAttacks();
        drawJudgeText();
        drawMetronome();
        drawBox();

        if (preStartCountdown) {
            int remainBeat = (preStartDelayMs + (int)BEAT_INTERVAL_MS - 1) / (int)BEAT_INTERVAL_MS;
            if (remainBeat < 1) remainBeat = 1;

            std::wstring msg = L"Starting in " + std::to_wstring(remainBeat) + L"...";
            int centerX = (BOX_LEFT + BOX_RIGHT) / 2;
            putString(centerX - (int)msg.size() / 2, BOX_TOP + 2, msg, getAccentAttr());
        }

        if (isGameOver) {
            drawGameOverOverlay();
        }
    }

    renderToConsole();
}