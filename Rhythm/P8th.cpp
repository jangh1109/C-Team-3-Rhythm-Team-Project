#include "P8th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;

    // P7 끝나고 1초 뒤 시작
    const double PATTERN_START_DELAY_MS = 1000.0;

    // 각 단계
    const double WARNING_TOP_MS = BEAT_MS;      // 1박
    const double WARNING_BOTTOM_MS = BEAT_MS;   // 2박
    const double ATTACK_TOP_MS = BEAT_MS;       // 3박
    const double ATTACK_BOTTOM_MS = BEAT_MS;    // 4박
    const double END_HOLD_MS = 250.0;   // 0.25초, 취향 따라 조절

    const int LASER_FLOW_INTERVAL = 60;
}

P8th::P8th() {
    init();
}

void P8th::init() {
    topRows = { 0, 1 };
    bottomRows = { 2, 3 };

    topCells.clear();
    bottomCells.clear();
    allCells.clear();

    for (int row : topRows) {
        for (int x = 0; x < 9; x++) {
            topCells.push_back({ x, row });
            allCells.push_back({ x, row });
        }
    }

    for (int row : bottomRows) {
        for (int x = 0; x < 9; x++) {
            bottomCells.push_back({ x, row });
            allCells.push_back({ x, row });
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
    beamToggle = false;
    animTimer = 0;
}

void P8th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P8th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    attackProgress = 0.0f;
    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;

    double t0 = PATTERN_START_DELAY_MS;
    double t1 = t0 + WARNING_TOP_MS;
    double t2 = t1 + WARNING_BOTTOM_MS;
    double t3 = t2 + ATTACK_TOP_MS;
    double t4 = t3 + ATTACK_BOTTOM_MS;
    double t5 = t4 + END_HOLD_MS;

    auto updateAnim = [&]() {
        animTimer += deltaMs;
        while (animTimer >= LASER_FLOW_INTERVAL) {
            animTimer -= LASER_FLOW_INTERVAL;
            animOffset++;
            beamToggle = !beamToggle;
        }
        };

    // 0) 시작 대기
    if (elapsedMs < t0) {
        return false;
    }

    // 1) 위 2줄 경고
    if (elapsedMs < t1) {
        warningActive = true;
        currentWarningGroup = 0;
        damageDone = false;

        updateAnim();
        return false;
    }

    // 2) 위 + 아래 경고
    if (elapsedMs < t2) {
        warningActive = true;
        currentWarningGroup = 2;
        damageDone = false;

        updateAnim();
        return false;
    }

    // 3) 위 2줄 레이저 + 아래 경고 유지
    if (elapsedMs < t3) {
        attackActive = true;
        currentAttackGroup = 0;

        warningActive = true;
        currentWarningGroup = 1;

        attackProgress = (float)((elapsedMs - t2) / ATTACK_TOP_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (!damageDone && attackProgress >= 0.15f) {
            for (int row : topRows) {
                if (playerY == row) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }

        return hit;
    }

    // 4) 아래 2줄 레이저
    if (elapsedMs < t4) {
        attackActive = true;
        currentAttackGroup = 1;

        warningActive = false;
        currentWarningGroup = -1;

        attackProgress = (float)((elapsedMs - t3) / ATTACK_BOTTOM_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (damageDone) {
            damageDone = false;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            for (int row : bottomRows) {
                if (playerY == row) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }

        return hit;
    }

    // 5) 마지막 레이저 후 공백 시간
    // 패턴 전환이 바로 안 되도록 attackActive는 true로 유지
    if (elapsedMs < t5) {
        warningActive = false;
        attackActive = false;       // ⭐ 바로 화면에서 제거
        currentWarningGroup = -1;
        currentAttackGroup = -1;
        attackProgress = 0.999f;    // ⭐ 아직 패턴은 안 끝난 상태
        return false;
    }

    // 종료
    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    attackProgress = 1.0f;
    return false;
}

const std::vector<AttackCell>& P8th::getCells() const {
    return allCells;
}

bool P8th::isWarningActive() const {
    return warningActive;
}

bool P8th::isAttackActive() const {
    return attackActive;
}

int P8th::getRevealedCount() const {
    return (int)allCells.size();
}

int P8th::getAttackingIndex() const {
    return currentAttackGroup;
}

float P8th::getAttackProgress() const {
    return attackProgress;
}

int P8th::getCurrentWarningGroup() const {
    return currentWarningGroup;
}

int P8th::getCurrentAttackGroup() const {
    return currentAttackGroup;
}

const std::vector<int>& P8th::getTopRows() const {
    return topRows;
}

const std::vector<int>& P8th::getBottomRows() const {
    return bottomRows;
}

const std::vector<AttackCell>& P8th::getTopCells() const {
    return topCells;
}

const std::vector<AttackCell>& P8th::getBottomCells() const {
    return bottomCells;
}

int P8th::getAnimOffset() const {
    return animOffset;
}

bool P8th::getBeamToggle() const {
    return beamToggle;
}