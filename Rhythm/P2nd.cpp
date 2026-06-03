#include "P2nd.h"
#include <algorithm>

namespace {
    const double PHASE1_TOTAL_MS = 1000.0;
    const double PHASE2_TOTAL_MS = 1000.0;

    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;
    const double TRIPLET_MS = BEAT_MS / 3.0;

    const double HOLD_MS = 380.0;
    const double POST_PATTERN_HOLD_MS = 420.0;
    const double EXPLOSION_HOLD_MS = 170.0;
    const double PHASE2_START_DELAY_MS = 300.0;

    const int PHASE1_STEP1_END = 1;
    const int PHASE1_STEP2_END = 5;
    const int PHASE1_STEP3_END = 13;

    const int PHASE2_STEP1_END = 21;
    const int PHASE2_STEP2_END = 37;
    const int PHASE2_STEP3_END = 41;

    const int EXPLODE_STEP1_END = 1;
    const int EXPLODE_STEP2_END = 5;
    const int EXPLODE_STEP3_END = 13;
    const int EXPLODE_STEP4_END = 21;
    const int EXPLODE_STEP5_END = 37;
}

P2nd::P2nd() {
    init();
}

void P2nd::init() {
    cells.clear();

    // 1차
    cells.push_back({ 4,4 });

    cells.push_back({ 4,3 });
    cells.push_back({ 3,4 });
    cells.push_back({ 5,4 });
    cells.push_back({ 4,5 });

    cells.push_back({ 4,2 });
    cells.push_back({ 3,3 });
    cells.push_back({ 5,3 });
    cells.push_back({ 2,4 });
    cells.push_back({ 6,4 });
    cells.push_back({ 3,5 });
    cells.push_back({ 5,5 });
    cells.push_back({ 4,6 });

    // 2차
    cells.push_back({ 4,0 }); cells.push_back({ 4,1 });
    cells.push_back({ 0,4 }); cells.push_back({ 1,4 });
    cells.push_back({ 7,4 }); cells.push_back({ 8,4 });
    cells.push_back({ 4,7 }); cells.push_back({ 4,8 });

    cells.push_back({ 3,1 }); cells.push_back({ 5,1 });
    cells.push_back({ 3,0 }); cells.push_back({ 5,0 });

    cells.push_back({ 1,3 }); cells.push_back({ 1,5 });
    cells.push_back({ 0,3 }); cells.push_back({ 0,5 });

    cells.push_back({ 7,3 }); cells.push_back({ 7,5 });
    cells.push_back({ 8,3 }); cells.push_back({ 8,5 });

    cells.push_back({ 3,7 }); cells.push_back({ 5,7 });
    cells.push_back({ 3,8 }); cells.push_back({ 5,8 });

    cells.push_back({ 4,2 });
    cells.push_back({ 2,4 });
    cells.push_back({ 6,4 });
    cells.push_back({ 4,6 });

    warningActive = true;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;

    revealedCount = 0;
    attackingIndex = -1;
    elapsedMs = 0.0;

    explosionRevealCount = 0;
    explosionStartIndex = 0;
    explosionEndIndex = 0;
    explosionElapsedMs = 0.0;
    explosionStarted = false;
}

bool P2nd::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    // 1차 경고
    if (elapsedMs < PHASE1_TOTAL_MS) {
        warningActive = true;
        attackActive = false;
        explosionStarted = false;
        damageDone = false;

        if (elapsedMs < HOLD_MS)
            revealedCount = 0;
        else if (elapsedMs < HOLD_MS + TRIPLET_MS)
            revealedCount = PHASE1_STEP1_END;
        else if (elapsedMs < HOLD_MS + TRIPLET_MS * 2.0)
            revealedCount = PHASE1_STEP2_END;
        else
            revealedCount = PHASE1_STEP3_END;

        return false;
    }

    // 2차 경고
    double phase2Time = elapsedMs - PHASE1_TOTAL_MS;

    if (phase2Time < PHASE2_START_DELAY_MS) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;
        explosionRevealCount = 0;
        explosionStartIndex = 0;
        explosionEndIndex = 0;

        explosionStarted = false;
        damageDone = false;

        revealedCount = PHASE1_STEP3_END;
        return false;
    }

    double phase2LocalTime = phase2Time - PHASE2_START_DELAY_MS;

    if (phase2LocalTime < PHASE2_TOTAL_MS) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;
        explosionRevealCount = 0;
        explosionStartIndex = 0;
        explosionEndIndex = 0;

        explosionStarted = false;
        damageDone = false;

        if (phase2LocalTime < HOLD_MS) {
            revealedCount = PHASE1_STEP3_END;
        }
        else if (phase2LocalTime < HOLD_MS + TRIPLET_MS) {
            revealedCount = PHASE2_STEP1_END;
        }
        else if (phase2LocalTime < HOLD_MS + TRIPLET_MS * 2.0) {
            revealedCount = PHASE2_STEP2_END;
        }
        else {
            revealedCount = PHASE2_STEP3_END;
        }

        return false;
    }

    // 패턴 완성 후 잠깐 유지
    double postHoldTime = phase2LocalTime - PHASE2_TOTAL_MS;

    if (postHoldTime < POST_PATTERN_HOLD_MS) {
        warningActive = true;
        attackActive = false;
        explosionStarted = false;
        damageDone = false;

        revealedCount = PHASE2_STEP3_END;
        return false;
    }

    // 폭발 시작
    if (!explosionStarted) {
        explosionElapsedMs = 0.0;
        explosionStarted = true;
        damageDone = false;
    }

    warningActive = false;
    attackActive = true;

    explosionElapsedMs += (double)deltaMs;
    double t = explosionElapsedMs;

    if (t < EXPLOSION_HOLD_MS) {
        explosionStartIndex = 0;
        explosionEndIndex = 0;
        attackProgress = 0.0f;
    }
    else {
        double explodeTime = t - EXPLOSION_HOLD_MS;
        int stepIndex = (int)(explodeTime / TRIPLET_MS);
        double stepLocal = explodeTime - (stepIndex * TRIPLET_MS);

        attackProgress = (std::min)(1.0f, (float)(stepLocal / (TRIPLET_MS * 0.85)));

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
        else if (stepIndex == 3) {
            explosionStartIndex = EXPLODE_STEP3_END;
            explosionEndIndex = EXPLODE_STEP4_END;
        }
        else if (stepIndex == 4) {
            explosionStartIndex = EXPLODE_STEP4_END;
            explosionEndIndex = EXPLODE_STEP5_END;
        }
        else {
            explosionStartIndex = 0;
            explosionEndIndex = 0;
        }

        explosionRevealCount = explosionEndIndex;
    }

    // 이번 단계 폭발이 조금 진행된 뒤 1회만 판정
    if (attackProgress < 0.1f) {
        damageDone = false;
    }

    if (!damageDone && attackProgress >= 0.15f) {
        for (int i = explosionStartIndex; i < explosionEndIndex && i < (int)cells.size(); i++) {
            if (playerX == cells[i].gx && playerY == cells[i].gy) {
                hit = true;
                break;
            }
        }
        damageDone = true;
    }

    if (explosionElapsedMs > EXPLOSION_HOLD_MS + TRIPLET_MS * 5.0 + 150.0) {
        attackActive = false;
        explosionStarted = false;
    }

    return hit;
}

const std::vector<AttackCell>& P2nd::getCells() const {
    return cells;
}

bool P2nd::isWarningActive() const {
    return warningActive;
}

bool P2nd::isAttackActive() const {
    return attackActive;
}

int P2nd::getRevealedCount() const {
    return revealedCount;
}

int P2nd::getAttackingIndex() const {
    return attackingIndex;
}

float P2nd::getAttackProgress() const {
    return attackProgress;
}

int P2nd::getExplosionRevealCount() const {
    return explosionRevealCount;
}

int P2nd::getExplosionStartIndex() const {
    return explosionStartIndex;
}

int P2nd::getExplosionEndIndex() const {
    return explosionEndIndex;
}

void P2nd::updateOnBeat(int beatCount) {
    (void)beatCount;
}