#pragma once
#include "IGameMode.h"
#include "PatternBase.h"
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>
#include <memory>
#include <chrono>
struct Wave {
    double spawnMs;
    int beatType;
};

class RhythmMode : public IGameMode {
private:

    int maxHp;
    int currentHp;

    int hitFlashTimer;
    static const int HIT_FLASH_DURATION = 20;

    static const int SCREEN_WIDTH = 120;
    static const int SCREEN_HEIGHT = 80;

    static const int BOX_LEFT = 2;
    static const int BOX_RIGHT = 108;
    static const int BOX_TOP = 1;
    static const int BOX_BOTTOM = 34;

    static const int TITLE_LEFT = BOX_LEFT + 6;
    static const int TITLE_RIGHT = BOX_RIGHT - 6;
    static const int TITLE_TOP = BOX_TOP + 4;
    static const int TITLE_BOTTOM = BOX_BOTTOM - 4;

    static const int GRID_SIZE = 9;
    static const int CELL_SPACING_X = 6;
    static const int CELL_SPACING_Y = 3;
    static const int GRID_START_X = 31;
    static const int GRID_START_Y = 5;

    static constexpr double BPM = 122.0;
    static constexpr double BEAT_INTERVAL_MS = 60000.0 / BPM;
    static constexpr double WAVE_LIFETIME_MS = BEAT_INTERVAL_MS * 2.0;

    static const int WAVE_MAX_OFFSET = 34;
    static const int WAVE_MIN_OFFSET = 0;
    static const int HIT_OFFSET_THRESHOLD = 2;
    static const int HIT_INNER_SHIFT = 1;
    static const int BEAT_FLASH_DURATION =150;

    int remainMin;
    int remainSec;

    int playerX;
    int playerY;

    bool isTitleScreen;
    bool movedThisBeat;

    int totalBeatCount;
    int nextBeatType;
    int currentBeatDisplay;

    std::wstring judgeText;
    int judgeTextTimer;

    bool beatFlashOn;
    int beatFlashTimer;

    bool preStartCountdown;
    int preStartDelayMs;
    bool gameStarted;
    bool bgmStarted;

    float visualPlayerX;
    float visualPlayerY;

    float moveStartX;
    float moveStartY;
    float moveTargetX;
    float moveTargetY;

    bool isPlayerMoving;
    int moveAnimTimer;
    int moveAnimDuration;

    std::vector<Wave> waves;
    std::unique_ptr<PatternBase> patternAttack;

    std::chrono::steady_clock::time_point rhythmStartTime;
    bool rhythmStarted;
    int lastSpawnBeatIndex;
    double visualOffsetMs;

    bool waitingNextPatternCreate = false;
    int nextPatternDelayMs = 0;
    int nextPatternDelayTimer = 0;

    double getRhythmElapsedMs() const;

    CHAR_INFO screenBuf[SCREEN_HEIGHT][SCREEN_WIDTH];
    HANDLE hBuffers[2];
    int currentBuffer;

    int spawnTimer;
    int timeAccumulator;

    bool finished = false;
    bool cleared = false;

    bool isGameClear = false;
    bool isGameOver = false;

    bool prevEscDown = false;
    bool prevSpaceDown = false;
    bool prevEnterDown = false;

private:
    void setConsoleSize();
    void hideCursor(HANDLE hConsole);

    WORD getBaseAttr();
    WORD getDimAttr();
    WORD getAccentAttr();    

    void clearBuffer();
    void putChar(int x, int y, wchar_t ch, WORD attr = 0);
    void putString(int x, int y, const std::wstring& s, WORD attr = 0);

    void drawExplosionCells(const std::vector<AttackCell>& cells, float p);
    void drawWarningCells(const std::vector<AttackCell>& cells, int count);

    void drawExplosionCells(const std::vector<AttackCell>& cells, int count, float p);
    void drawExplosionCellsRange(const std::vector<AttackCell>& cells, int start, int end, float p);

    int getCellCenterX(int gx);
    int getCellCenterY(int gy);

    int getVisualPlayerDrawX();
    int getVisualPlayerDrawY();

    void playMoveTick();
    void setJudge(const std::wstring& text, int ms = 250);

    
    void tryMove(int dx, int dy);

    void updateJudgeText(int deltaMs);
    void updateBeatFlash(int deltaMs);
    void updateWaves(int deltaMs);
    void updateTime(int deltaMs);
    void updatePlayerAnimation(int deltaMs);


    void drawBox();
    void drawTitleBox();
    void drawTime();
    void drawGrid();
    void drawAttacks();
    void drawJudgeText();
    void drawMetronome();
    void drawTitleScreen();

    void renderToConsole();
    void handleTitleInputInternal();
    void handleGameInputInternal();

    int getClosestWaveOffset();
    bool isInputTiming();

    int currentPatternIndex;
    bool pendingPatternChange;
    void createCurrentPattern();

    void applyDamage(int amount = 1);
    void triggerGameOver();
    void restartGame();
    void drawHp();
    void drawGameOverOverlay();

public:
    RhythmMode();

    void init() override;
    void handleInput() override;
    void update(int deltaMs) override;
    void render() override;

    // ✅ 추가
    bool isFinished() const override { return finished; }
    bool isCleared() const override { return cleared; }
};