#include "P9th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;

    const double START_DELAY_MS = 1000.0;

    const double WARNING1 = BEAT_MS;
    const double WARNING2 = BEAT_MS;
    const double ATTACK1 = BEAT_MS;
    const double ATTACK2 = BEAT_MS;

    const int LASER_FLOW_INTERVAL = 60;
}

P9th::P9th() {
    init();
}

void P9th::init() {
    topRows = { 5,6 };
    bottomRows = { 7,8 };

    topCells.clear();
    bottomCells.clear();
    allCells.clear();

    for (int r : topRows)
        for (int x = 0; x < 9; x++) {
            topCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }

    for (int r : bottomRows)
        for (int x = 0; x < 9; x++) {
            bottomCells.push_back({ x, r });
            allCells.push_back({ x, r });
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

void P9th::updateOnBeat(int) {}

bool P9th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    attackProgress = 0.0f;

    double t0 = START_DELAY_MS;
    double t1 = t0 + WARNING1;
    double t2 = t1 + WARNING2;
    double t3 = t2 + ATTACK1;
    double t4 = t3 + ATTACK2;
    double t5 = t4 + 180.0;   // 공백 조금

    auto updateAnim = [&]() {
        animTimer += deltaMs;
        while (animTimer >= LASER_FLOW_INTERVAL) {
            animTimer -= LASER_FLOW_INTERVAL;
            animOffset++;
            beamToggle = !beamToggle;
        }
        };

    // 0) 대기
    if (elapsedMs < t0) return false;

    // 1박: 아래 경고
    if (elapsedMs < t1) {
        warningActive = true;
        currentWarningGroup = 1;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 2박: 아래 + 위 경고
    if (elapsedMs < t2) {
        warningActive = true;
        currentWarningGroup = 2;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 3박: 아래 레이저 + 위 경고 유지
    if (elapsedMs < t3) {
        attackActive = true;
        currentAttackGroup = 1;

        warningActive = true;
        currentWarningGroup = 0;

        updateAnim();

        attackProgress = (float)((elapsedMs - t2) / ATTACK1);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        if (!damageDone && attackProgress >= 0.15f) {
            for (int r : bottomRows) {
                if (playerY == r) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 4박: 위 레이저
    if (elapsedMs < t4) {
        attackActive = true;
        currentAttackGroup = 0;

        warningActive = false;
        currentWarningGroup = -1;

        updateAnim();

        attackProgress = (float)((elapsedMs - t3) / ATTACK2);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        // 위 레이저 시작 시 한 번만 리셋
        if (attackProgress < 0.1f) {
            damageDone = false;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            for (int r : topRows) {
                if (playerY == r) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 5) 공백
    if (elapsedMs < t5) {
        warningActive = false;
        attackActive = false;
        currentWarningGroup = -1;
        currentAttackGroup = -1;
        attackProgress = 0.999f;   // 아직 다음 패턴으로 안 넘김
        return false;
    }

    // 종료
    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    attackProgress = 1.0f;         // ⭐ 이게 중요
    return false;
}

const std::vector<AttackCell>& P9th::getCells() const { return allCells; }
bool P9th::isWarningActive() const { return warningActive; }
bool P9th::isAttackActive() const { return attackActive; }
int P9th::getRevealedCount() const { return (int)allCells.size(); }
int P9th::getAttackingIndex() const { return currentAttackGroup; }
float P9th::getAttackProgress() const { return attackProgress; }

int P9th::getCurrentWarningGroup() const { return currentWarningGroup; }
int P9th::getCurrentAttackGroup() const { return currentAttackGroup; }

const std::vector<int>& P9th::getTopRows() const { return topRows; }
const std::vector<int>& P9th::getBottomRows() const { return bottomRows; }

const std::vector<AttackCell>& P9th::getTopCells() const { return topCells; }
const std::vector<AttackCell>& P9th::getBottomCells() const { return bottomCells; }

int P9th::getAnimOffset() const { return animOffset; }
bool P9th::getBeamToggle() const { return beamToggle; }