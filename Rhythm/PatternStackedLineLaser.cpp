#include "PatternStackedLineLaser.h"

namespace { 
    const int LASER_ANIM_DURATION = 500;   // 발사 1줄 유지시간
    const int LASER_FLOW_INTERVAL = 60;    // 위/아래 선 움직임
}

PatternStackedLineLaser::PatternStackedLineLaser() {
    init();
}

void PatternStackedLineLaser::init() {
    rows.clear();
    rows.push_back(8); // 맨 아래
    rows.push_back(7);
    rows.push_back(6);
    rows.push_back(5);

    cells.clear();
    for (int row : rows) {
        for (int x = 0; x < 9; x++) {
            cells.push_back({ x, row });
        }
    }

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;

    revealedCount = 0;
    attackingIndex = -1;

    animOffset = 0;
    beamToggle = false;
    animTimer = 0;
}

void PatternStackedLineLaser::updateOnBeat(int beatCount) {
    int beatInMeasure = beatCount % 4;
    int cycleMeasure = (beatCount / 4) % 2;

    // 1마디: 아래줄부터 1줄씩 경고 추가
    if (cycleMeasure == 0) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;
        damageDone = false;
        attackingIndex = -1;

        revealedCount = beatInMeasure + 1;
        if (revealedCount > (int)rows.size()) {
            revealedCount = (int)rows.size();
        }

        animOffset = 0;
        beamToggle = false;
        animTimer = 0;
    }
    // 2마디: 발사 시작, 하지만 경고는 전체 유지
    else {
        warningActive = true;   // 계속 켜둠
        revealedCount = (int)rows.size(); // 4줄 다 경고 상태 유지

        if (beatInMeasure < (int)rows.size()) {
            attackActive = true;
            attackingIndex = beatInMeasure;
            attackProgress = 0.0f;
            damageDone = false;

            animOffset = 0;
            beamToggle = false;
            animTimer = 0;
        }
        else {
            attackActive = false;
            attackingIndex = (int)rows.size() - 1;
        }
    }
}

bool PatternStackedLineLaser::updateAnimation(int deltaMs, int playerX, int playerY) {
    if (!attackActive) return false;
    if (attackingIndex < 0 || attackingIndex >= (int)rows.size()) return false;

    attackProgress += (float)deltaMs / (float)LASER_ANIM_DURATION;
    animTimer += deltaMs;

    while (animTimer >= LASER_FLOW_INTERVAL) {
        animTimer -= LASER_FLOW_INTERVAL;
        animOffset++;
        beamToggle = !beamToggle;
    }

    bool hit = false;

    if (!damageDone && attackProgress >= 0.18f) {
        int currentRow = rows[attackingIndex];
        if (playerY == currentRow) {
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

const std::vector<AttackCell>& PatternStackedLineLaser::getCells() const {
    return cells;
}

bool PatternStackedLineLaser::isWarningActive() const {
    return warningActive;
}

bool PatternStackedLineLaser::isAttackActive() const {
    return attackActive;
}

int PatternStackedLineLaser::getRevealedCount() const {
    return revealedCount;
}

int PatternStackedLineLaser::getAttackingIndex() const {
    return attackingIndex;
}

float PatternStackedLineLaser::getAttackProgress() const {
    return attackProgress;
}

const std::vector<int>& PatternStackedLineLaser::getRows() const {
    return rows;
}

int PatternStackedLineLaser::getAnimOffset() const {
    return animOffset;
}

bool PatternStackedLineLaser::getBeamToggle() const {
    return beamToggle;
}