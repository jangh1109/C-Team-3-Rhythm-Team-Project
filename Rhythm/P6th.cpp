#include "P6th.h"
#include <algorithm>

namespace {
    const double WARNING_BUILD_MS = 2300.0;   // 경고가 천천히 차는 시간
    const double FULL_WARNING_HOLD_MS = 300.0; // 전부 표시 후 잠깐 유지
    const double ATTACK_ANIM_MS = 300.0;      // 폭발 애니메이션

    const double TOTAL_PATTERN_MS =
        WARNING_BUILD_MS + FULL_WARNING_HOLD_MS + ATTACK_ANIM_MS; // 2000ms

    static void PushSymmetric(std::vector<AttackCell>& out, AttackCell a, AttackCell b) {
        out.push_back(a);
        out.push_back(b);
    }
}

P6th::P6th() {
    init();
}

void P6th::init() {
    cells.clear();

    // ===== 여기 셀 배치는 P1과 동일하게 넣으세요 =====
    // 아래는 이전에 쓰던 P1 형태 기준 예시입니다.
    PushSymmetric(cells, { 0,0 }, { 8,8 });
    PushSymmetric(cells, { 1,0 }, { 7,8 });
    PushSymmetric(cells, { 2,0 }, { 6,8 });

    PushSymmetric(cells, { 3,0 }, { 5,8 });
    PushSymmetric(cells, { 4,0 }, { 4,8 });
    PushSymmetric(cells, { 5,0 }, { 3,8 });

    PushSymmetric(cells, { 6,0 }, { 2,8 });
    PushSymmetric(cells, { 7,0 }, { 1,8 });
    PushSymmetric(cells, { 8,0 }, { 0,8 });

    PushSymmetric(cells, { 8,1 }, { 0,7 });
    PushSymmetric(cells, { 8,2 }, { 0,6 });
    PushSymmetric(cells, { 8,3 }, { 0,5 });

    PushSymmetric(cells, { 8,4 }, { 0,4 });
    PushSymmetric(cells, { 8,5 }, { 0,3 });
    PushSymmetric(cells, { 8,6 }, { 0,2 });

    PushSymmetric(cells, { 8,7 }, { 0,1 });
    PushSymmetric(cells, { 7,7 }, { 1,1 });
    PushSymmetric(cells, { 6,7 }, { 2,1 });

    PushSymmetric(cells, { 5,7 }, { 3,1 });
    PushSymmetric(cells, { 4,7 }, { 4,1 });
    PushSymmetric(cells, { 3,7 }, { 5,1 });

    PushSymmetric(cells, { 2,7 }, { 6,1 });
    PushSymmetric(cells, { 1,7 }, { 7,1 });

    PushSymmetric(cells, { 1,6 }, { 7,2 });
    PushSymmetric(cells, { 1,5 }, { 7,3 });
    PushSymmetric(cells, { 1,4 }, { 7,4 });

    PushSymmetric(cells, { 1,3 }, { 7,5 });
    PushSymmetric(cells, { 1,2 }, { 7,6 });
    PushSymmetric(cells, { 2,2 }, { 6,6 });

    PushSymmetric(cells, { 3,2 }, { 5,6 });
    PushSymmetric(cells, { 4,2 }, { 4,6 });
    PushSymmetric(cells, { 5,2 }, { 3,6 });

    PushSymmetric(cells, { 6,2 }, { 2,6 });
    PushSymmetric(cells, { 6,3 }, { 2,5 });
    PushSymmetric(cells, { 6,4 }, { 2,4 });

    PushSymmetric(cells, { 6,5 }, { 2,3 });
    PushSymmetric(cells, { 5,5 }, { 3,3 });
    PushSymmetric(cells, { 4,5 }, { 4,3 });

    PushSymmetric(cells, { 3,5 }, { 5,3 });
    PushSymmetric(cells, { 3,4 }, { 5,4 });

    warningActive = true;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;
    revealedCount = 0;
    attackingIndex = -1;
    elapsedMs = 0.0;
}

void P6th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P6th::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += (double)deltaMs;
    bool hit = false;

    // 1) 경고가 천천히 차는 구간
    if (elapsedMs < WARNING_BUILD_MS) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;

        double t = elapsedMs / WARNING_BUILD_MS;
        revealedCount = (int)(t * cells.size());

        if (revealedCount < 1) revealedCount = 1;
        if (revealedCount > (int)cells.size()) revealedCount = (int)cells.size();

        return false;
    }

    // 2) 전부 표시 후 잠깐 유지
    if (elapsedMs < WARNING_BUILD_MS + FULL_WARNING_HOLD_MS) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;
        revealedCount = (int)cells.size();
        return false;
    }

    // 3) 전체 동시 폭발
    warningActive = false;
    attackActive = true;
    revealedCount = (int)cells.size();

    double attackElapsed = elapsedMs - (WARNING_BUILD_MS + FULL_WARNING_HOLD_MS);
    attackProgress = (float)(attackElapsed / ATTACK_ANIM_MS);
    attackProgress = std::clamp(attackProgress, 0.0f, 1.0f);

    if (!damageDone) {
        for (const auto& c : cells) {
            if (playerX == c.gx && playerY == c.gy) {
                hit = true;
                break;
            }
        }
        damageDone = true;
    }

    if (elapsedMs >= TOTAL_PATTERN_MS) {
        attackActive = false;
        attackProgress = 1.0f;
    }

    return hit;
}

const std::vector<AttackCell>& P6th::getCells() const {
    return cells;
}

bool P6th::isWarningActive() const {
    return warningActive;
}

bool P6th::isAttackActive() const {
    return attackActive;
}

int P6th::getRevealedCount() const {
    return revealedCount;
}

int P6th::getAttackingIndex() const {
    return attackingIndex;
}

float P6th::getAttackProgress() const {
    return attackProgress;
}