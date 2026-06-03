#include "P14th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;
    const float EXPLOSION_VISUAL_SPEED = 1.55f; // 1.3~1.8 사이 추천

    const double WARNING_RED_MS = BEAT_MS;      // 1박
    const double ATTACK_RED_MS = BEAT_MS;       // 2박

    const double WARNING_ORANGE_MS = BEAT_MS;   // 3박
    const double ATTACK_ORANGE_MS = BEAT_MS;    // 4박

    const double WARNING_YELLOW_MS = BEAT_MS;   // 5박
    const double ATTACK_YELLOW_MS = BEAT_MS;    // 6박

    const double END_GAP_MS = 250.0;            // 마지막 짧은 공백
}

P14th::P14th() {
    init();
}

void P14th::init() {
    redCells.clear();
    orangeCells.clear();
    yellowCells.clear();
    allCells.clear();
    visualStageAttackProgress = 0.0f;

    // ===== 빨강: 3x3 안쪽 =====
    for (int y = 3; y <= 5; y++) {
        for (int x = 3; x <= 5; x++) {
            redCells.push_back({ x, y });
            allCells.push_back({ x, y });
        }
    }

    // ===== 주황: 5x5 테두리 (2~6) - 빨강 제외 =====
    for (int y = 2; y <= 6; y++) {
        for (int x = 2; x <= 6; x++) {
            bool inRed = (x >= 3 && x <= 5 && y >= 3 && y <= 5);
            if (!inRed) {
                orangeCells.push_back({ x, y });
                allCells.push_back({ x, y });
            }
        }
    }

    // ===== 노랑: 7x7 테두리 (1~7) - 주황/빨강 제외 =====
    for (int y = 1; y <= 7; y++) {
        for (int x = 1; x <= 7; x++) {
            bool inOrangeOrRed = (x >= 2 && x <= 6 && y >= 2 && y <= 6);
            if (!inOrangeOrRed) {
                yellowCells.push_back({ x, y });
                allCells.push_back({ x, y });
            }
        }
    }

    p5Effect.init();

    warningActive = false;
    attackActive = false;
    finished = false;

    currentWarningGroup = -1;
    currentAttackGroup = -1;

    attackProgress = 0.0f;
    stageAttackProgress = 0.0f;
    damageDone = false;

    elapsedMs = 0.0;
}

void P14th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P14th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    // 시작하자마자 P5 효과 같이 진행
    p5Effect.updateAnimation(deltaMs, playerX, playerY);

    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    stageAttackProgress = 0.0f;
    visualStageAttackProgress = 0.0f;

    double t1 = WARNING_RED_MS;
    double t2 = t1 + ATTACK_RED_MS;
    double t3 = t2 + WARNING_ORANGE_MS;
    double t4 = t3 + ATTACK_ORANGE_MS;
    double t5 = t4 + WARNING_YELLOW_MS;
    double t6 = t5 + ATTACK_YELLOW_MS;
    double t7 = t6 + END_GAP_MS;

    attackProgress = (float)(elapsedMs / t6);
    attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

    // 1박: 빨강 경고
    if (elapsedMs < t1) {
        warningActive = true;
        currentWarningGroup = 0;
        damageDone = false;
        return false;
    }

    // 2박: 빨강 공격
    if (elapsedMs < t2) {
        attackActive = true;
        currentAttackGroup = 0;

        stageAttackProgress = (float)((elapsedMs - t1) / ATTACK_RED_MS);
        stageAttackProgress = std::clamp(stageAttackProgress, 0.0f, 1.0f);

        visualStageAttackProgress = std::clamp(stageAttackProgress * EXPLOSION_VISUAL_SPEED, 0.0f, 1.0f);

        if (!damageDone && stageAttackProgress >= 0.15f) {
            for (const auto& c : redCells) {
                if (playerX == c.gx && playerY == c.gy) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 3박: 주황 경고
    if (elapsedMs < t3) {
        warningActive = true;
        currentWarningGroup = 1;
        damageDone = false;
        return false;
    }

    // 4박: 주황 공격
    if (elapsedMs < t4) {
        attackActive = true;
        currentAttackGroup = 1;

        stageAttackProgress = (float)((elapsedMs - t3) / ATTACK_ORANGE_MS);
        stageAttackProgress = std::clamp(stageAttackProgress, 0.0f, 1.0f);

        visualStageAttackProgress = std::clamp(stageAttackProgress * EXPLOSION_VISUAL_SPEED, 0.0f, 1.0f);

        if (!damageDone && stageAttackProgress >= 0.15f) {
            for (const auto& c : orangeCells) {
                if (playerX == c.gx && playerY == c.gy) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 5박: 노랑 경고
    if (elapsedMs < t5) {
        warningActive = true;
        currentWarningGroup = 2;
        damageDone = false;
        return false;
    }

    // 6박: 노랑 공격
    if (elapsedMs < t6) {
        attackActive = true;
        currentAttackGroup = 2;

        stageAttackProgress = (float)((elapsedMs - t5) / ATTACK_YELLOW_MS);
        stageAttackProgress = std::clamp(stageAttackProgress, 0.0f, 1.0f);

        visualStageAttackProgress = std::clamp(stageAttackProgress * EXPLOSION_VISUAL_SPEED, 0.0f, 1.0f);

        if (!damageDone && stageAttackProgress >= 0.15f) {
            for (const auto& c : yellowCells) {
                if (playerX == c.gx && playerY == c.gy) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 마지막 짧은 공백
    if (elapsedMs < t7) {
        warningActive = false;
        attackActive = false;
        currentWarningGroup = -1;
        currentAttackGroup = -1;
        stageAttackProgress = 0.0f;
        return false;
    }

    finished = true;
    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    stageAttackProgress = 0.0f;
    attackProgress = 1.0f;
    return false;
}

const std::vector<AttackCell>& P14th::getCells() const { return allCells; }

bool P14th::isWarningActive() const { return warningActive; }
bool P14th::isAttackActive() const { return attackActive; }
float P14th::getAttackProgress() const { return attackProgress; }

int P14th::getRevealedCount() const { return (int)allCells.size(); }
int P14th::getAttackingIndex() const { return currentAttackGroup; }

int P14th::getCurrentWarningGroup() const { return currentWarningGroup; }
int P14th::getCurrentAttackGroup() const { return currentAttackGroup; }
float P14th::getStageAttackProgress() const { return stageAttackProgress; }
float P14th::getVisualStageAttackProgress() const { return visualStageAttackProgress; }

const std::vector<AttackCell>& P14th::getRedCells() const { return redCells; }
const std::vector<AttackCell>& P14th::getOrangeCells() const { return orangeCells; }
const std::vector<AttackCell>& P14th::getYellowCells() const { return yellowCells; }

const P5th& P14th::getP5Effect() const { return p5Effect; }