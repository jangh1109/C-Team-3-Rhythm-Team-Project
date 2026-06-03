#include "P15th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;

    const double START_DELAY_MS = 0.0;
    const double STEP_MS = BEAT_MS;     // 한 박마다 다음 줄로 진행
    const double ATTACK_STEP_MS = BEAT_MS * 0.25; // 발사는 더 빠르게
    const double END_HOLD_MS = 250.0;

    const int LASER_FLOW_INTERVAL = 60;
    const int TOTAL_WARNING_ROWS = 8;   // 0~7
}

P15th::P15th() {
    init();
}

void P15th::init() {
    rowCells.clear();
    rowCells.resize(TOTAL_WARNING_ROWS);
    allCells.clear();

    for (int y = 0; y < TOTAL_WARNING_ROWS; y++) {
        for (int x = 0; x < 9; x++) {
            rowCells[y].push_back({ x, y });
            allCells.push_back({ x, y });
        }
    }

    warningActive = false;
    attackActive = false;

    currentWarningRow = -1;
    currentAttackRow = -1;

    attackProgress = 0.0f;
    damageDone = false;

    elapsedMs = 0.0;

    animOffset = 0;
    animTimer = 0;
    beamToggle = false;
}

void P15th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P15th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    warningActive = false;
    attackActive = false;
    currentWarningRow = -1;
    currentAttackRow = -1;
    attackProgress = 0.0f;

    auto updateAnim = [&]() {
        animTimer += deltaMs;
        while (animTimer >= LASER_FLOW_INTERVAL) {
            animTimer -= LASER_FLOW_INTERVAL;
            animOffset++;
            beamToggle = !beamToggle;
        }
        };

    double start = START_DELAY_MS;

    // 경고 8박 + 공격 8박
    double warningEnd = start + 8 * STEP_MS;                 // 경고는 기존 박자
    double attackEnd = warningEnd + 8 * ATTACK_STEP_MS;     // 공격은 더 빠르게
    double finalEnd = attackEnd + END_HOLD_MS;

    if (elapsedMs < start) {
        return false;
    }

    // =========================
// 1) 경고 구간
// =========================
    if (elapsedMs < warningEnd) {
        int warningStep = (int)((elapsedMs - start) / STEP_MS); // 0~7
        if (warningStep > 7) warningStep = 7;

        updateAnim();

        warningActive = true;
        attackActive = false;
        currentWarningRow = warningStep;
        currentAttackRow = -1;
        attackProgress = 0.0f;
        damageDone = false;

        return false;
    }

    // =========================
    // 2) 공격 구간
    // =========================
    if (elapsedMs < attackEnd) {
        double attackElapsed = elapsedMs - warningEnd;

        int attackStep = (int)(attackElapsed / ATTACK_STEP_MS); // 0~7
        if (attackStep > 7) attackStep = 7;

        double stepStart = warningEnd + attackStep * ATTACK_STEP_MS;
        double localT = (elapsedMs - stepStart) / ATTACK_STEP_MS;
        localT = std::clamp(localT, 0.0, 1.0);

        updateAnim();

        warningActive = true;      // 아직 공격 안 한 줄들의 경고는 남김
        attackActive = true;
        currentWarningRow = 7;     // 이미 전 줄 경고 완료
        currentAttackRow = attackStep;
        attackProgress = (float)localT;

        if (attackProgress < 0.1f) {
            damageDone = false;
        }

        if (!damageDone && attackProgress >= 0.15f) {
            if (playerY == currentAttackRow) {
                hit = true;
            }
            damageDone = true;
        }

        return hit;
    }

    if (elapsedMs < finalEnd) {
        warningActive = false;
        attackActive = false;
        currentWarningRow = -1;
        currentAttackRow = -1;
        attackProgress = 1.0f;
        return false;
    }

    warningActive = false;
    attackActive = false;
    currentWarningRow = -1;
    currentAttackRow = -1;
    attackProgress = 1.0f;
    return false;
}

const std::vector<AttackCell>& P15th::getCells() const {
    return allCells;
}

bool P15th::isWarningActive() const {
    return warningActive;
}

bool P15th::isAttackActive() const {
    return attackActive;
}

int P15th::getRevealedCount() const {
    return (int)allCells.size();
}

int P15th::getAttackingIndex() const {
    return currentAttackRow;
}

float P15th::getAttackProgress() const {
    return attackProgress;
}

int P15th::getCurrentWarningRow() const {
    return currentWarningRow;
}

int P15th::getCurrentAttackRow() const {
    return currentAttackRow;
}

const std::vector<AttackCell>& P15th::getRowCells(int row) const {
    return rowCells[row];
}

std::vector<AttackCell> P15th::getActiveWarningCells() const {
    std::vector<AttackCell> out;

    if (currentWarningRow < 0) return out;

    // 이미 공격한 줄은 경고에서 제거
    for (int row = 0; row <= currentWarningRow; row++) {
        if (row <= currentAttackRow) continue;

        const auto& cells = rowCells[row];
        out.insert(out.end(), cells.begin(), cells.end());
    }

    return out;
}

std::vector<int> P15th::getActiveWarningRows() const {
    std::vector<int> rows;

    if (currentWarningRow < 0) return rows;

    for (int row = 0; row <= currentWarningRow; row++) {
        if (row <= currentAttackRow) continue;
        rows.push_back(row);
    }

    return rows;
}

int P15th::getAnimOffset() const {
    return animOffset;
}

bool P15th::getBeamToggle() const {
    return beamToggle;
}