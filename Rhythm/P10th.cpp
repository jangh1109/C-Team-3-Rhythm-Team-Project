#include "P10th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;

    const double START_DELAY_MS = 1000.0;

    const double WARNING_RED_MS = BEAT_MS;       // 1박
    const double WARNING_ORANGE_MS = BEAT_MS;    // 2박
    const double ATTACK_RED_MS = BEAT_MS;        // 3박
    const double ATTACK_ORANGE_MS = BEAT_MS;     // 4박
    const double END_HOLD_MS = 250.0;            // 마지막 공백

    const int LASER_FLOW_INTERVAL = 60;
}

P10th::P10th() {
    init();
}

void P10th::init() {
    topOuterRows = { 0,1 };
    topInnerRows = { 2,3 };
    bottomInnerRows = { 5,6 };
    bottomOuterRows = { 7,8 };

    redCells.clear();
    orangeCells.clear();
    allCells.clear();

    for (int r : topOuterRows) {
        for (int x = 0; x < 9; x++) {
            redCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }
    for (int r : bottomOuterRows) {
        for (int x = 0; x < 9; x++) {
            redCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }

    for (int r : topInnerRows) {
        for (int x = 0; x < 9; x++) {
            orangeCells.push_back({ x, r });
            allCells.push_back({ x, r });
        }
    }
    for (int r : bottomInnerRows) {
        for (int x = 0; x < 9; x++) {
            orangeCells.push_back({ x, r });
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

void P10th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P10th::updateAnimation(int deltaMs, int playerX, int playerY) {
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
    double t3 = t2 + ATTACK_RED_MS;
    double t4 = t3 + ATTACK_ORANGE_MS;
    double t5 = t4 + END_HOLD_MS;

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

    // 1박: 바깥쪽 경고
    if (elapsedMs < t1) {
        warningActive = true;
        currentWarningGroup = 0;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 2박: 바깥쪽 + 안쪽 경고
    if (elapsedMs < t2) {
        warningActive = true;
        currentWarningGroup = 1;
        damageDone = false;
        updateAnim();
        return false;
    }

    // 3박: 바깥쪽(위+아래) 동시 레이저
    if (elapsedMs < t3) {
        attackActive = true;
        currentAttackGroup = 0;

        warningActive = true;      // 안쪽 경고 유지
        currentWarningGroup = 1;   // draw 쪽에서 attack group과 겹쳐도 괜찮게 처리하거나
        // 필요하면 2로 나눠도 됨

        attackProgress = (float)((elapsedMs - t2) / ATTACK_RED_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (!damageDone && attackProgress >= 0.15f) {
            auto redRows = getRedRows();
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

    // 4박: 안쪽(위+아래) 동시 레이저
    if (elapsedMs < t4) {
        attackActive = true;
        currentAttackGroup = 1;

        warningActive = false;
        currentWarningGroup = -1;

        attackProgress = (float)((elapsedMs - t3) / ATTACK_ORANGE_MS);
        attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

        updateAnim();

        if (attackProgress < 0.1f) {
            damageDone = false;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            auto orangeRows = getOrangeRows();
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

    // 공백
    if (elapsedMs < t5) {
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

const std::vector<AttackCell>& P10th::getCells() const { return allCells; }
bool P10th::isWarningActive() const { return warningActive; }
bool P10th::isAttackActive() const { return attackActive; }
int P10th::getRevealedCount() const { return (int)allCells.size(); }
int P10th::getAttackingIndex() const { return currentAttackGroup; }
float P10th::getAttackProgress() const { return attackProgress; }

int P10th::getCurrentWarningGroup() const { return currentWarningGroup; }
int P10th::getCurrentAttackGroup() const { return currentAttackGroup; }

const std::vector<AttackCell>& P10th::getRedCells() const { return redCells; }
const std::vector<AttackCell>& P10th::getOrangeCells() const { return orangeCells; }

std::vector<int> P10th::getRedRows() const {
    std::vector<int> out = topOuterRows;
    out.insert(out.end(), bottomOuterRows.begin(), bottomOuterRows.end());
    return out;
}

std::vector<int> P10th::getOrangeRows() const {
    std::vector<int> out = topInnerRows;
    out.insert(out.end(), bottomInnerRows.begin(), bottomInnerRows.end());
    return out;
}

int P10th::getAnimOffset() const { return animOffset; }
bool P10th::getBeamToggle() const { return beamToggle; }