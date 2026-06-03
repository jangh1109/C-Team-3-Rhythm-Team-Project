#include "PatternSquareBurst.h"

namespace {
    const int ATTACK_ANIM_DURATION = 180;
}

PatternSquareBurst::PatternSquareBurst() {
    init();
}

void PatternSquareBurst::init() {
    cells.clear();
    cells.push_back({ 4, 3 });
    cells.push_back({ 4, 2 });
    cells.push_back({ 3, 2 });
    cells.push_back({ 3, 3 });

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;
    revealedCount = 0;
    attackingIndex = -1;
}

void PatternSquareBurst::updateOnBeat(int beatCount) {
    int beatInMeasure = beatCount % 4;
    int cycleMeasure = (beatCount / 4) % 2;

    if (cycleMeasure == 0) {
        warningActive = true;
        attackActive = false;
        attackingIndex = -1;
        attackProgress = 0.0f;
        damageDone = false;

        revealedCount = beatInMeasure + 1;
        if (revealedCount > (int)cells.size()) {
            revealedCount = (int)cells.size();
        }
    }
    else {
        warningActive = false;
        revealedCount = 0;

        if (beatInMeasure < (int)cells.size()) {
            attackActive = true;
            attackingIndex = beatInMeasure;
            attackProgress = 0.0f;
            damageDone = false;
        }
        else {
            attackActive = false;
            attackingIndex = -1;
        }
    }
}

bool PatternSquareBurst::updateAnimation(int deltaMs, int playerX, int playerY) {
    if (!attackActive) return false;
    if (attackingIndex < 0 || attackingIndex >= (int)cells.size()) return false;

    attackProgress += (float)deltaMs / (float)ATTACK_ANIM_DURATION;

    bool hit = false;

    if (!damageDone && attackProgress >= 0.18f) {
        const auto& cell = cells[attackingIndex];

        if (playerX == cell.gx && playerY == cell.gy) {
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

const std::vector<AttackCell>& PatternSquareBurst::getCells() const {
    return cells;
}

bool PatternSquareBurst::isWarningActive() const {
    return warningActive;
}

bool PatternSquareBurst::isAttackActive() const {
    return attackActive;
}

int PatternSquareBurst::getRevealedCount() const {
    return revealedCount;
}

int PatternSquareBurst::getAttackingIndex() const {
    return attackingIndex;
}

float PatternSquareBurst::getAttackProgress() const {
    return attackProgress;
}