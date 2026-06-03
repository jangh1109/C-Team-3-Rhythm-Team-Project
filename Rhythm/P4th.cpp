#include "P4th.h"

namespace {
    // ⭐ P4th 자체 시작을 늦추는 시간
    const double PATTERN_START_DELAY_MS = 550.0;

    // ⭐ P4th가 시작된 뒤, 경고가 유지되는 시간
    const double WARNING_TO_FIRE_MS = 1000.0;

    // 레이저 지속 시간
    const double LASER_DURATION_MS = 1200.0;

    const int WARNING_FLOW_INTERVAL = 80;
    const int LASER_FLOW_INTERVAL = 60;
}

P4th::P4th() {
    init();
}

void P4th::init() {
    // 그림 기준 빨간 줄 3개
    // 필요하면 여기만 바꾸면 됨
    targetRows = { 2, 4, 6 };

    cells.clear();
    for (int row : targetRows) {
        for (int x = 0; x < 9; x++) {
            cells.push_back({ x, row });
        }
    }

    warningActive = false;
    attackActive = false;
    finished = false;
    damageDone = false;

    attackProgress = 0.0f;
    elapsedMs = 0.0;

    animOffset = 0;
    beamToggle = false;
    animTimer = 0;

    warningLineOffset = 0;
    warningLineTimer = 0;
}

void P4th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P4th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    // 전체 시간축
    double warningStart = PATTERN_START_DELAY_MS;
    double fireStart = PATTERN_START_DELAY_MS + WARNING_TO_FIRE_MS;
    double endTime = fireStart + LASER_DURATION_MS;

    // 0단계: P4th 자체 시작 대기
    if (elapsedMs < warningStart) {
        warningActive = false;
        attackActive = false;
        attackProgress = 0.0f;
        return false;
    }

    // 1단계: 경고
    if (elapsedMs < fireStart) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;

        warningLineTimer += deltaMs;
        while (warningLineTimer >= WARNING_FLOW_INTERVAL) {
            warningLineTimer -= WARNING_FLOW_INTERVAL;
            warningLineOffset++;
        }

        return false;
    }

    // 2단계: 레이저 발사
    if (elapsedMs < endTime) {
        warningActive = false;
        attackActive = true;

        attackProgress = (float)((elapsedMs - fireStart) / LASER_DURATION_MS);

        animTimer += deltaMs;
        while (animTimer >= LASER_FLOW_INTERVAL) {
            animTimer -= LASER_FLOW_INTERVAL;
            animOffset++;
            beamToggle = !beamToggle;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            for (int row : targetRows) {
                if (playerY == row) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }

        return hit;
    }

    // 3단계: 종료
    warningActive = false;
    attackActive = false;
    attackProgress = 1.0f;
    finished = true;
    return false;
}

const std::vector<AttackCell>& P4th::getCells() const {
    return cells;
}

bool P4th::isWarningActive() const {
    return warningActive;
}

bool P4th::isAttackActive() const {
    return attackActive;
}

int P4th::getRevealedCount() const {
    return (int)cells.size();
}

int P4th::getAttackingIndex() const {
    return -1;
}

float P4th::getAttackProgress() const {
    return attackProgress;
}

const std::vector<int>& P4th::getTargetRows() const {
    return targetRows;
}

int P4th::getAnimOffset() const {
    return animOffset;
}

bool P4th::getBeamToggle() const {
    return beamToggle;
}

int P4th::getWarningLineOffset() const {
    return warningLineOffset;
}