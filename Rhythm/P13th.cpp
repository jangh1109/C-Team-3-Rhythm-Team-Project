#include "P13th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;

    const double WARNING_TOP_MS = BEAT_MS;      // 1박
    const double WARNING_BOTTOM_MS = BEAT_MS;   // 2박
    const double WARNING_PURPLE_MS = BEAT_MS;   // 3박
    const double HOLD_WARNING_MS = 0.0;     // 4박
    const double ATTACK_START_MS = BEAT_MS;     // 5박
    const double ATTACK_HOLD_MS = BEAT_MS;      // 6박
    const double END_GAP_MS = 250.0;            // 마지막 짧은 공백

    const int LASER_FLOW_INTERVAL = 60;
}

P13th::P13th() {
    init();
}

void P13th::init() {
    topBlueRows = { 0, 1, 2 };
    bottomBlueRows = { 6, 7, 8 };
    purpleRows = { 4 };

    topBlueCells.clear();
    bottomBlueCells.clear();
    purpleCells.clear();
    allCells.clear();

    for (int r : topBlueRows) {
        for (int x = 0; x < 9; x++) {
            topBlueCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }

    for (int r : bottomBlueRows) {
        for (int x = 0; x < 9; x++) {
            bottomBlueCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }

    for (int r : purpleRows) {
        for (int x = 0; x < 9; x++) {
            purpleCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;

    currentWarningGroup = -1;
    currentAttackGroup = -1;

    elapsedMs = 0.0;

    animOffset = 0;
    animTimer = 0;
    beamToggle = false;
}

void P13th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P13th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    attackProgress = 0.0f;

    auto updateAnim = [&]() {
        animTimer += deltaMs;
        while (animTimer >= LASER_FLOW_INTERVAL) {
            animTimer -= LASER_FLOW_INTERVAL;
            animOffset++;
            beamToggle = !beamToggle;
        }
        };

    double t1 = WARNING_TOP_MS;
    double t2 = t1 + WARNING_BOTTOM_MS;
    double t3 = t2 + WARNING_PURPLE_MS;
    double t4 = t3 + HOLD_WARNING_MS;
    double t5 = t4 + ATTACK_START_MS;
    double t6 = t5 + ATTACK_HOLD_MS;
    double t7 = t6 + END_GAP_MS;

    // 1박: 위쪽 파란 경고
    if (elapsedMs < t1) {
        warningActive = true;
        currentWarningGroup = 0;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 2박: 아래쪽 파란 경고
    if (elapsedMs < t2) {
        warningActive = true;
        currentWarningGroup = 1;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 3박: 보라 경고
    if (elapsedMs < t3) {
        warningActive = true;
        currentWarningGroup = 2;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 4박: 전체 경고 유지
    if (elapsedMs < t4) {
        warningActive = true;
        currentWarningGroup = 3;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 5박: 전체 공격 시작
    if (elapsedMs < t5) {
        attackActive = true;
        currentAttackGroup = 0;

        attackProgress = (float)((elapsedMs - t4) / ATTACK_START_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (!damageDone && attackProgress >= 0.15f) {
            for (const auto& c : allCells) {
                if (playerX == c.gx && playerY == c.gy) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 6박: 공격 유지
    if (elapsedMs < t6) {
        attackActive = true;
        currentAttackGroup = 0;
        attackProgress = 1.0f;
        updateAnim();
        return false;
    }

    // 마지막: 짧은 공백
    if (elapsedMs < t7) {
        warningActive = false;
        attackActive = false;
        currentWarningGroup = -1;
        currentAttackGroup = -1;
        attackProgress = 0.0f;
        return false;
    }

    // 패턴 종료 이후 완전 제거
    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    attackProgress = 0.0f;
    return false;
}

const std::vector<AttackCell>& P13th::getCells() const { return allCells; }

bool P13th::isWarningActive() const { return warningActive; }
bool P13th::isAttackActive() const { return attackActive; }

int P13th::getRevealedCount() const { return (int)allCells.size(); }
int P13th::getAttackingIndex() const { return currentAttackGroup; }
float P13th::getAttackProgress() const { return attackProgress; }

int P13th::getCurrentWarningGroup() const { return currentWarningGroup; }
int P13th::getCurrentAttackGroup() const { return currentAttackGroup; }

const std::vector<AttackCell>& P13th::getTopBlueCells() const { return topBlueCells; }
const std::vector<AttackCell>& P13th::getBottomBlueCells() const { return bottomBlueCells; }
const std::vector<AttackCell>& P13th::getPurpleCells() const { return purpleCells; }

std::vector<int> P13th::getTopBlueRows() const { return topBlueRows; }
std::vector<int> P13th::getBottomBlueRows() const { return bottomBlueRows; }
std::vector<int> P13th::getPurpleRows() const { return purpleRows; }

int P13th::getAnimOffset() const { return animOffset; }
bool P13th::getBeamToggle() const { return beamToggle; }