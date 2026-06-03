#include "P11th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;

    const double START_DELAY_MS = 1000.0;

    const double WARNING_RED_MS = BEAT_MS;      // 1박
    const double WARNING_ORANGE_MS = BEAT_MS;   // 2박
    const double WARNING_YELLOW_MS = BEAT_MS;   // 3박

    const double ATTACK_RED_MS = BEAT_MS * 0.5;       // 4박
    const double ATTACK_ORANGE_MS = BEAT_MS * 0.5;    // 5박
    const double ATTACK_YELLOW_MS = BEAT_MS * 0.3;    // 6박

    const double END_HOLD_MS = 0.0;           // 끝 공백

    const int LASER_FLOW_INTERVAL = 60;
}

P11th::P11th() {
    init();
}

void P11th::init() {
    redRows = { 4 };
    orangeRows = { 3, 5 };
    yellowRows = { 2, 6 };

    redCells.clear();
    orangeCells.clear();
    yellowCells.clear();
    allCells.clear();

    for (int r : redRows) {
        for (int x = 0; x < 9; x++) {
            redCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }

    for (int r : orangeRows) {
        for (int x = 0; x < 9; x++) {
            orangeCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }

    for (int r : yellowRows) {
        for (int x = 0; x < 9; x++) {
            yellowCells.push_back({ x, r });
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

void P11th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P11th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    warningActive = false;
    attackActive = false;
    currentWarningGroup = -1;
    currentAttackGroup = -1;
    attackProgress = 0.0f;

    double t0 = START_DELAY_MS;
    double t1 = t0 + WARNING_RED_MS;
    double t2 = t1 + WARNING_ORANGE_MS;
    double t3 = t2 + WARNING_YELLOW_MS;
    double t4 = t3 + ATTACK_RED_MS;
    double t5 = t4 + ATTACK_ORANGE_MS;
    double t6 = t5 + ATTACK_YELLOW_MS;
    double t7 = t6 + END_HOLD_MS;

    auto updateAnim = [&]() {
        animTimer += deltaMs;
        while (animTimer >= LASER_FLOW_INTERVAL) {
            animTimer -= LASER_FLOW_INTERVAL;
            animOffset++;
            beamToggle = !beamToggle;
        }
        };

    if (elapsedMs < t0) {
        return false;
    }

    // 1박: 빨강 경고
    if (elapsedMs < t1) {
        warningActive = true;
        currentWarningGroup = 0;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 2박: 빨강 + 주황 경고
    if (elapsedMs < t2) {
        warningActive = true;
        currentWarningGroup = 1;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 3박: 빨강 + 주황 + 노랑 경고
    if (elapsedMs < t3) {
        warningActive = true;
        currentWarningGroup = 2;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 4박: 빨강 레이저
    if (elapsedMs < t4) {
        attackActive = true;
        currentAttackGroup = 0;

        warningActive = true;
        currentWarningGroup = 3;   // 빨강 제거, 주+노만 유지

        attackProgress = (float)((elapsedMs - t3) / ATTACK_RED_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (!damageDone && attackProgress >= 0.15f) {
            for (int r : redRows) {
                if (playerY == r) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 5박: 주황 레이저
    if (elapsedMs < t5) {
        attackActive = true;
        currentAttackGroup = 1;

        warningActive = true;
        currentWarningGroup = 4;   // 주황도 제거, 노만 유지

        attackProgress = (float)((elapsedMs - t4) / ATTACK_ORANGE_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (attackProgress < 0.1f) {
            damageDone = false;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            for (int r : orangeRows) {
                if (playerY == r) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 6박: 노랑 레이저
    if (elapsedMs < t6) {
        attackActive = true;
        currentAttackGroup = 2;

        warningActive = false;
        currentWarningGroup = -1;

        attackProgress = (float)((elapsedMs - t5) / ATTACK_YELLOW_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (attackProgress < 0.1f) {
            damageDone = false;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            for (int r : yellowRows) {
                if (playerY == r) {
                    hit = true;
                    break;
                }
            }
            damageDone = true;
        }
        return hit;
    }

    // 끝 공백
    if (elapsedMs < t7) {
        warningActive = false;
        attackActive = false;
        currentWarningGroup = -1;
        currentAttackGroup = -1;
        attackProgress = 0.999f;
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

const std::vector<AttackCell>& P11th::getCells() const { return allCells; }
bool P11th::isWarningActive() const { return warningActive; }
bool P11th::isAttackActive() const { return attackActive; }
int P11th::getRevealedCount() const { return (int)allCells.size(); }
int P11th::getAttackingIndex() const { return currentAttackGroup; }
float P11th::getAttackProgress() const { return attackProgress; }

int P11th::getCurrentWarningGroup() const { return currentWarningGroup; }
int P11th::getCurrentAttackGroup() const { return currentAttackGroup; }

const std::vector<AttackCell>& P11th::getRedCells() const { return redCells; }
const std::vector<AttackCell>& P11th::getOrangeCells() const { return orangeCells; }
const std::vector<AttackCell>& P11th::getYellowCells() const { return yellowCells; }

const std::vector<int>& P11th::getRedRows() const { return redRows; }
const std::vector<int>& P11th::getOrangeRows() const { return orangeRows; }
const std::vector<int>& P11th::getYellowRows() const { return yellowRows; }

int P11th::getAnimOffset() const { return animOffset; }
bool P11th::getBeamToggle() const { return beamToggle; }