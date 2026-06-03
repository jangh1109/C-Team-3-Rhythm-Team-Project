#include "PatternLineLaser.h"

namespace {
    const int LASER_ANIM_DURATION = 1000;   // 1박 정도 유지
    const int LASER_FLOW_INTERVAL = 60;    // 위/아래 패턴 흐름 속도
    const int LASER_BLINK_INTERVAL = 80;   // #### <-> ▒▒▒▒ 전환 속도
}

PatternLineLaser::PatternLineLaser() {
    init();
}

void PatternLineLaser::init() {
    targetRow = 4;

    cells.clear();
    for (int x = 0; x < 9; x++) {
        cells.push_back({ x, targetRow });
    }

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;

    animOffset = 0;
    beamToggle = false;
    animTimer = 0;

    warningLineOffset = 0;
    warningLineTimer = 0;
    warningLineToggle = false;
}

void PatternLineLaser::updateOnBeat(int beatCount) {
    int beatInMeasure = beatCount % 4;
    int cycleMeasure = (beatCount / 4) % 2;

    // 1마디 경고
    if (cycleMeasure == 0) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;
        damageDone = false;
        animOffset = 0;
        beamToggle = false;
        animTimer = 0;

        warningLineOffset = 0;
        warningLineTimer = 0;
        warningLineToggle = false;
    }
    // 다음 마디 첫 박 공격
    else {
        warningActive = false;

        if (beatInMeasure == 0) {
            attackActive = true;
            attackProgress = 0.0f;
            damageDone = false;
            animOffset = 0;
            beamToggle = false;
            animTimer = 0;
        }
    }
}

bool PatternLineLaser::updateAnimation(int deltaMs, int playerX, int playerY) {
    // 1) 경고 라인 애니메이션 먼저 갱신
    if (warningActive) {
        warningLineTimer += deltaMs;

        const int WARNING_FLOW_INTERVAL = 80;

        while (warningLineTimer >= WARNING_FLOW_INTERVAL) {
            warningLineTimer -= WARNING_FLOW_INTERVAL;
            warningLineOffset++;
        }
    }

    // 2) 공격 중이 아니면 여기서 종료
    if (!attackActive) return false;

    attackProgress += (float)deltaMs / (float)LASER_ANIM_DURATION;
    animTimer += deltaMs;

    while (animTimer >= LASER_FLOW_INTERVAL) {
        animTimer -= LASER_FLOW_INTERVAL;
        animOffset++;
        beamToggle = !beamToggle;
    }

    bool hit = false;

    if (!damageDone && attackProgress >= 0.18f) {
        if (playerY == targetRow) {
            hit = true;
        }
        damageDone = true;
    }

    if (attackProgress >= 1.0f) {
        attackProgress = 0.0f;
        attackActive = false;
        damageDone = false;
    }

    return hit;
}

const std::vector<AttackCell>& PatternLineLaser::getCells() const {
    return cells;
}

bool PatternLineLaser::isWarningActive() const {
    return warningActive;
}

bool PatternLineLaser::isAttackActive() const {
    return attackActive;
}

int PatternLineLaser::getRevealedCount() const {
    return 0;
}

int PatternLineLaser::getAttackingIndex() const {
    return -1;
}

float PatternLineLaser::getAttackProgress() const {
    return attackProgress;
}

int PatternLineLaser::getTargetRow() const {
    return targetRow;
}

int PatternLineLaser::getAnimOffset() const {
    return animOffset;
}

bool PatternLineLaser::getBeamToggle() const {
    return beamToggle;
}

int PatternLineLaser::getWarningLineOffset() const {
    return warningLineOffset;
}

bool PatternLineLaser::getWarningLineToggle() const {
    return warningLineToggle;
}