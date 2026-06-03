#include "P3rd.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;
    const double TRIPLET_MS = BEAT_MS / 3.0;

    const double PHASE1_TOTAL_MS = TRIPLET_MS * 3.0;   // 1차 경고
    const double PHASE2_TOTAL_MS = TRIPLET_MS * 3.0;   // 2차 폭발

    const double PHASE1_HOLD_MS = 0.0;
    const double BETWEEN_PHASE_MS = TRIPLET_MS*1.5;        // 1차 끝나고 한 박자(셋잇단 1칸) 쉬기
    const double EXPLOSION_ANIM_RATIO = 0.85;              //폭발간격
    const double PHASE2_HOLD_MS = 0.0;

    const int PHASE1_STEP1_END = 4;    // 빨강
    const int PHASE1_STEP2_END = 16;   // 빨강 + 주황
    const int PHASE1_STEP3_END = 36;   // 빨강 + 주황 + 노랑

    const int EXPLODE_STEP1_END = 4;   // 빨강 폭발
    const int EXPLODE_STEP2_END = 16;  // 주황 폭발
    const int EXPLODE_STEP3_END = 36;  // 노랑 폭발
}
P3rd::P3rd() {
    init();
}

void P3rd::init() {
    cells.clear();

    // 빨강 4칸
    cells.push_back({ 0,0 });
    cells.push_back({ 8,0 });
    cells.push_back({ 0,8 });
    cells.push_back({ 8,8 });

    // 주황 추가 12칸
    cells.push_back({ 1,0 }); cells.push_back({ 0,1 }); cells.push_back({ 1,1 });
    cells.push_back({ 7,0 }); cells.push_back({ 8,1 }); cells.push_back({ 7,1 });
    cells.push_back({ 0,7 }); cells.push_back({ 1,8 }); cells.push_back({ 1,7 });
    cells.push_back({ 7,8 }); cells.push_back({ 8,7 }); cells.push_back({ 7,7 });

    // 노랑 추가 20칸
    cells.push_back({ 2,0 }); cells.push_back({ 2,1 }); cells.push_back({ 0,2 }); cells.push_back({ 1,2 }); cells.push_back({ 2,2 });
    cells.push_back({ 6,0 }); cells.push_back({ 6,1 }); cells.push_back({ 6,2 }); cells.push_back({ 7,2 }); cells.push_back({ 8,2 });
    cells.push_back({ 0,6 }); cells.push_back({ 1,6 }); cells.push_back({ 2,6 }); cells.push_back({ 2,7 }); cells.push_back({ 2,8 });
    cells.push_back({ 6,6 }); cells.push_back({ 6,7 }); cells.push_back({ 6,8 }); cells.push_back({ 7,6 }); cells.push_back({ 8,6 });

    warningActive = true;
    attackActive = false;
    attackProgress = 0.0f;

    revealedCount = 0;
    attackingIndex = -1;
    explosionRevealCount = 0;

    explosionStartIndex = 0;
    explosionEndIndex = 0;

    elapsedMs = 0.0;
    explosionElapsedMs = 0.0;
    explosionStarted = false;

    lastDamageStep = -1;
}

bool P3rd::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    explosionRevealCount = 0;
    explosionStartIndex = 0;
    explosionEndIndex = 0;

    // -----------------------------
    // 1차: 경고 셋잇단
    // -----------------------------
    double phase1End = PHASE1_TOTAL_MS + PHASE1_HOLD_MS;
    double phase2Start = phase1End + BETWEEN_PHASE_MS;
    double phase2End = phase2Start + PHASE2_TOTAL_MS + PHASE2_HOLD_MS;

    // -----------------------------
    // 1차: 경고 셋잇단
    // -----------------------------
    if (elapsedMs < phase1End) {
        warningActive = true;
        attackActive = false;
        explosionStarted = false;
        lastDamageStep = -1;

        if (elapsedMs < TRIPLET_MS) {
            revealedCount = PHASE1_STEP1_END;
        }
        else if (elapsedMs < TRIPLET_MS * 2.0) {
            revealedCount = PHASE1_STEP2_END;
        }
        else {
            revealedCount = PHASE1_STEP3_END;
        }

        return false;
    }

    // -----------------------------
    // 1차 끝난 뒤 잠깐 유지
    // -----------------------------
    if (elapsedMs < phase2Start) {
        warningActive = true;                  // 마지막 경고 상태 유지
        attackActive = false;
        revealedCount = PHASE1_STEP3_END;      // 전부 보인 상태 유지
        return false;
    }

    // -----------------------------
    // 2차: 폭발 셋잇단
    // -----------------------------
    double phase2Time = elapsedMs - phase2Start;

    if (elapsedMs < phase2End) {
        warningActive = false;
        attackActive = true;
        revealedCount = 0;

        int stepIndex = (int)(phase2Time / TRIPLET_MS);
        double stepLocal = phase2Time - (stepIndex * TRIPLET_MS);

        attackProgress = (std::min)(1.0f, (float)(stepLocal / (TRIPLET_MS * EXPLOSION_ANIM_RATIO)));

        if (stepIndex <= 0) {
            explosionStartIndex = 0;
            explosionEndIndex = EXPLODE_STEP1_END;
        }
        else if (stepIndex == 1) {
            explosionStartIndex = EXPLODE_STEP1_END;
            explosionEndIndex = EXPLODE_STEP2_END;
        }
        else if (stepIndex == 2) {
            explosionStartIndex = EXPLODE_STEP2_END;
            explosionEndIndex = EXPLODE_STEP3_END;
        }
        else {
            attackActive = false;
            return false;
        }

        if (lastDamageStep != stepIndex) {
            for (int i = explosionStartIndex; i < explosionEndIndex && i < (int)cells.size(); i++) {
                if (playerX == cells[i].gx && playerY == cells[i].gy) {
                    hit = true;
                    break;
                }
            }
            lastDamageStep = stepIndex;
        }

        explosionRevealCount = explosionEndIndex;
        return hit;
    }

    // -----------------------------
    // 종료
    // -----------------------------
    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    revealedCount = 0;
    explosionRevealCount = 0;
    explosionStartIndex = 0;
    explosionEndIndex = 0;
    explosionStarted = false;
    lastDamageStep = -1;

    return false;
}

const std::vector<AttackCell>& P3rd::getCells() const {
    return cells;
}

bool P3rd::isWarningActive() const {
    return warningActive;
}

bool P3rd::isAttackActive() const {
    return attackActive;
}

int P3rd::getRevealedCount() const {
    return revealedCount;
}

int P3rd::getAttackingIndex() const {
    return attackingIndex;
}

float P3rd::getAttackProgress() const {
    return attackProgress;
}

int P3rd::getExplosionRevealCount() const {
    return explosionRevealCount;
}

int P3rd::getExplosionStartIndex() const {
    return explosionStartIndex;
}

int P3rd::getExplosionEndIndex() const {
    return explosionEndIndex;
}

void P3rd::updateOnBeat(int beatCount) {
    (void)beatCount;
}