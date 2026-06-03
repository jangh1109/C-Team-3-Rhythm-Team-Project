#include "P12th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;
    const double WARNING_MS = BEAT_MS;
    const double ATTACK_MS = BEAT_MS;
    const double END_HOLD_MS = 220.0;
    const float P12_EXPLOSION_ANIM_RATIO = 0.45f;
}

P12th::P12th() {
    init();
}

void P12th::addRing(std::vector<AttackCell>& out, int minX, int maxX, int minY, int maxY) {
    out.clear();

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            if (x == minX || x == maxX || y == minY || y == maxY) {
                out.push_back({ x, y });
            }
        }
    }
}

void P12th::init() {
    redCells.clear();
    orangeCells.clear();
    yellowCells.clear();
    blueCells.clear();
    purpleCells.clear();
    emptyCells.clear();

    addRing(redCells, 0, 8, 0, 8);
    addRing(orangeCells, 1, 7, 1, 7);
    addRing(yellowCells, 2, 6, 2, 6);
    addRing(blueCells, 3, 5, 3, 5);
    purpleCells.push_back({ 4,4 });

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    elapsedMs = 0.0;

    totalProgress = 0.0f;

    p5Effect.init();
}

void P12th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P12th::updateAnimation(int deltaMs, int playerX, int playerY) {

    elapsedMs += deltaMs;

    double totalDuration = (BEAT_MS * 10.0) + END_HOLD_MS;
    totalProgress = (float)(elapsedMs / totalDuration);
    totalProgress = std::clamp(totalProgress, 0.0f, 1.0f);

    bool hit = false;

    p5Effect.updateAnimation(deltaMs, playerX, playerY);

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    currentWarningGroup = -1;
    currentAttackGroup = -1;

    auto checkHit = [&](const std::vector<AttackCell>& cellsToCheck) {
        for (const auto& c : cellsToCheck) {
            if (playerX == c.gx && playerY == c.gy) {
                return true;
            }
        }
        return false;
        };

    double w1 = 0.0;
    double a1 = w1 + WARNING_MS;

    double w2 = a1 + ATTACK_MS;
    double a2 = w2 + WARNING_MS;

    double w3 = a2 + ATTACK_MS;
    double a3 = w3 + WARNING_MS;

    double w4 = a3 + ATTACK_MS;
    double a4 = w4 + WARNING_MS;

    double w5 = a4 + ATTACK_MS;
    double a5 = w5 + WARNING_MS;

    double endT = a5 + ATTACK_MS + END_HOLD_MS;

    if (elapsedMs >= w1 && elapsedMs < a1) {
        warningActive = true;
        currentWarningGroup = 0;
        damageDone = false;
        return hit;
    }

    if (elapsedMs >= a1 && elapsedMs < w2) {
        attackActive = true;
        currentAttackGroup = 0;
        attackProgress = (float)((elapsedMs - a1) / (ATTACK_MS * P12_EXPLOSION_ANIM_RATIO));
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        if (!damageDone && ((elapsedMs - a1) / ATTACK_MS) >= 0.15f) {
            if (checkHit(redCells)) hit = true;
            damageDone = true;
        }
        return hit;
    }

    if (elapsedMs >= w2 && elapsedMs < a2) {
        warningActive = true;
        currentWarningGroup = 1;
        damageDone = false;
        return hit;
    }

    if (elapsedMs >= a2 && elapsedMs < w3) {
        attackActive = true;
        currentAttackGroup = 1;
        attackProgress = (float)((elapsedMs - a2) / (ATTACK_MS * P12_EXPLOSION_ANIM_RATIO));
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        if (!damageDone && ((elapsedMs - a2) / ATTACK_MS) >= 0.15f) {
            if (checkHit(orangeCells)) hit = true;
            damageDone = true;
        }
        return hit;
    }

    if (elapsedMs >= w3 && elapsedMs < a3) {
        warningActive = true;
        currentWarningGroup = 2;
        damageDone = false;
        return hit;
    }

    if (elapsedMs >= a3 && elapsedMs < w4) {
        attackActive = true;
        currentAttackGroup = 2;
        attackProgress = (float)((elapsedMs - a3) / (ATTACK_MS * P12_EXPLOSION_ANIM_RATIO));
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        if (!damageDone && ((elapsedMs - a3) / ATTACK_MS) >= 0.15f) {
            if (checkHit(yellowCells)) hit = true;
            damageDone = true;
        }
        return hit;
    }

    if (elapsedMs >= w4 && elapsedMs < a4) {
        warningActive = true;
        currentWarningGroup = 3;
        damageDone = false;
        return hit;
    }

    if (elapsedMs >= a4 && elapsedMs < w5) {
        attackActive = true;
        currentAttackGroup = 3;
        attackProgress = (float)((elapsedMs - a4) / (ATTACK_MS * P12_EXPLOSION_ANIM_RATIO));
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        if (!damageDone && ((elapsedMs - a4) / ATTACK_MS) >= 0.15f) {
            if (checkHit(blueCells)) hit = true;
            damageDone = true;
        }
        return hit;
    }

    if (elapsedMs >= w5 && elapsedMs < a5) {
        warningActive = true;
        currentWarningGroup = 4;
        damageDone = false;
        return hit;
    }

    if (elapsedMs >= a5 && elapsedMs < endT) {
        attackActive = true;
        currentAttackGroup = 4;
        attackProgress = (float)((elapsedMs - a5) / (ATTACK_MS * P12_EXPLOSION_ANIM_RATIO));
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        if (!damageDone && ((elapsedMs - a5) / ATTACK_MS) >= 0.15f) {
            if (checkHit(purpleCells)) hit = true;
            damageDone = true;
        }

        if (elapsedMs >= a5 + ATTACK_MS) {
            attackActive = false;
            attackProgress = 1.0f;
        }

        return hit;
    }

    attackProgress = 1.0f;
    return hit;
}

const std::vector<AttackCell>& P12th::getCells() const { return emptyCells; }
bool P12th::isWarningActive() const { return warningActive; }
bool P12th::isAttackActive() const { return attackActive; }
int P12th::getRevealedCount() const { return 0; }
int P12th::getAttackingIndex() const { return currentAttackGroup; }
float P12th::getAttackProgress() const { return totalProgress; }
float P12th::getStageAttackProgress() const {
    return attackProgress;
}
int P12th::getCurrentWarningGroup() const { return currentWarningGroup; }
int P12th::getCurrentAttackGroup() const { return currentAttackGroup; }
const std::vector<AttackCell>& P12th::getRedCells() const { return redCells; }
const std::vector<AttackCell>& P12th::getOrangeCells() const { return orangeCells; }
const std::vector<AttackCell>& P12th::getYellowCells() const { return yellowCells; }
const std::vector<AttackCell>& P12th::getBlueCells() const { return blueCells; }
const std::vector<AttackCell>& P12th::getPurpleCells() const { return purpleCells; }
const P5th& P12th::getP5Effect() const { return p5Effect; }