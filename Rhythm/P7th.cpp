#include "P7th.h"
#include <algorithm>

namespace {
    const double BPM = 122.0;
    const double BEAT_MS = 60000.0 / BPM;
    const double TRIPLET_MS = BEAT_MS / 3.0;

    // 첫 LA = L 경고
    // 두 번째 LA = A 추가 경고
    // 마지막 LA = 전부 폭발
    const double WARNING_STEP1_MS = TRIPLET_MS;
    const double WARNING_STEP2_MS = TRIPLET_MS;
    const double BETWEEN_WARNING_AND_EXPLODE_MS = TRIPLET_MS * 0.6; // 살짝 텀
    const double EXPLOSION_TOTAL_MS = TRIPLET_MS;
    const double EXPLOSION_ANIM_RATIO = 0.85;

    // L 끝 인덱스
    const int L_END = 11;

    // A까지 포함한 전체 끝 인덱스
    const int ALL_END = 31;
}

P7th::P7th() {
    init();
}

void P7th::init() {
    cells.clear();

    // -------------------------
    // L 모양 (총 11칸)
    // 세로줄: x=0, y=0~8
    // 아래 가로: y=8, x=1~2
    // -------------------------
    cells.push_back({ 0,0 });
    cells.push_back({ 0,1 });
    cells.push_back({ 0,2 });
    cells.push_back({ 0,3 });
    cells.push_back({ 0,4 });
    cells.push_back({ 0,5 });
    cells.push_back({ 0,6 });
    cells.push_back({ 0,7 });
    cells.push_back({ 0,8 });
    cells.push_back({ 1,8 });
    cells.push_back({ 2,8 });

    // -------------------------
    // A 모양 (총 20칸)
    // 왼쪽 세로: x=5, y=1~8
    // 오른쪽 세로: x=8, y=1~8
    // 위 가로: y=0, x=6~7
    // 중간 가로: y=4, x=6~7
    // -------------------------
    cells.push_back({ 5,1 });
    cells.push_back({ 5,2 });
    cells.push_back({ 5,3 });
    cells.push_back({ 5,4 });
    cells.push_back({ 5,5 });
    cells.push_back({ 5,6 });
    cells.push_back({ 5,7 });
    cells.push_back({ 5,8 });

    cells.push_back({ 8,1 });
    cells.push_back({ 8,2 });
    cells.push_back({ 8,3 });
    cells.push_back({ 8,4 });
    cells.push_back({ 8,5 });
    cells.push_back({ 8,6 });
    cells.push_back({ 8,7 });
    cells.push_back({ 8,8 });

    cells.push_back({ 6,0 });
    cells.push_back({ 7,0 });

    cells.push_back({ 6,4 });
    cells.push_back({ 7,4 });

    warningActive = true;
    attackActive = false;
    attackProgress = 0.0f;

    revealedCount = 0;
    attackingIndex = -1;

    explosionRevealCount = 0;
    explosionStartIndex = 0;
    explosionEndIndex = 0;

    elapsedMs = 0.0;
    lastDamageStep = -1;
}

void P7th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P7th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += deltaMs;
    bool hit = false;

    warningActive = false;
    attackActive = false;
    attackProgress = 0.0f;
    explosionRevealCount = 0;
    explosionStartIndex = 0;
    explosionEndIndex = 0;

    const double phase1End = WARNING_STEP1_MS;
    const double phase2End = phase1End + WARNING_STEP2_MS;
    const double explodeStart = phase2End + BETWEEN_WARNING_AND_EXPLODE_MS;
    const double explodeEnd = explodeStart + EXPLOSION_TOTAL_MS;

    // 1차 경고: L
    if (elapsedMs < phase1End) {
        warningActive = true;
        revealedCount = L_END;
        lastDamageStep = -1;
        return false;
    }

    // 2차 경고: L + A
    if (elapsedMs < phase2End) {
        warningActive = true;
        revealedCount = ALL_END;
        lastDamageStep = -1;
        return false;
    }

    // 폭발 직전 짧은 유지
    if (elapsedMs < explodeStart) {
        warningActive = true;
        revealedCount = ALL_END;
        return false;
    }

    // 마지막 LA: 전체 동시 폭발
    if (elapsedMs < explodeEnd) {
        attackActive = true;

        double local = elapsedMs - explodeStart;
        attackProgress = (float)(local / (EXPLOSION_TOTAL_MS * EXPLOSION_ANIM_RATIO));
        attackProgress = std::min(1.0f, attackProgress);

        explosionStartIndex = 0;
        explosionEndIndex = ALL_END;
        explosionRevealCount = ALL_END;

        if (lastDamageStep != 0) {
            for (int i = explosionStartIndex; i < explosionEndIndex && i < (int)cells.size(); i++) {
                if (playerX == cells[i].gx && playerY == cells[i].gy) {
                    hit = true;
                    break;
                }
            }
            lastDamageStep = 0;
        }

        return hit;
    }

    // 종료
    warningActive = false;
    attackActive = false;
    attackProgress = 1.0f;
    revealedCount = 0;
    explosionRevealCount = 0;
    explosionStartIndex = 0;
    explosionEndIndex = 0;
    lastDamageStep = -1;

    return false;
}

const std::vector<AttackCell>& P7th::getCells() const {
    return cells;
}

bool P7th::isWarningActive() const {
    return warningActive;
}

bool P7th::isAttackActive() const {
    return attackActive;
}

int P7th::getRevealedCount() const {
    return revealedCount;
}

int P7th::getAttackingIndex() const {
    return attackingIndex;
}

float P7th::getAttackProgress() const {
    return attackProgress;
}

int P7th::getExplosionRevealCount() const {
    return explosionRevealCount;
}

int P7th::getExplosionStartIndex() const {
    return explosionStartIndex;
}

int P7th::getExplosionEndIndex() const {
    return explosionEndIndex;
}