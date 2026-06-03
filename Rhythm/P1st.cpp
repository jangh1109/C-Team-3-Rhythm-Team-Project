#include "P1st.h"
#include <algorithm>

namespace {
    const double WARNING_END_MS = 1500.0;   // 0 ~ 1.5초
    const double EXPLOSION_TIME_MS = 2000.0; // 2.0초에 폭발
    const int ATTACK_ANIM_DURATION = 220;

    static void PushSymmetric(std::vector<AttackCell>& out, AttackCell a, AttackCell b) {
        out.push_back(a);
        out.push_back(b);
    }
}

P1st::P1st() {
    init();
}

void P1st::init() {
    cells.clear();

    // [0,0] 쪽 진행
    // [8,8] 쪽 진행
    // 두 쪽을 번갈아 넣어서 동시에 원을 그리듯 채워지는 느낌으로 구성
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

    // 마지막 정지 위치
    PushSymmetric(cells, { 3,4 }, { 5,4 });

    // [4,4]는 아예 넣지 않음

    warningActive = true;
    attackActive = false;
    attackProgress = 0.0f;
    damageDone = false;
    revealedCount = 0;
    attackingIndex = -1;

    elapsedMs = 0.0;
}

void P1st::updateOnBeat(int beatCount) {
    // 이 패턴은 비트 기준이 아니라 시간 기준으로 동작
    (void)beatCount;
}

bool P1st::updateAnimation(int deltaMs, int playerX, int playerY) {
    elapsedMs += (double)deltaMs;

    bool hit = false;

    // 0 ~ 1500ms : 경고칸 점진 표시
    if (elapsedMs < WARNING_END_MS) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;

        double t = elapsedMs / WARNING_END_MS;
        revealedCount = (int)(t * cells.size());

        if (revealedCount < 1) revealedCount = 1;
        if (revealedCount > (int)cells.size()) revealedCount = (int)cells.size();

        return false;
    }

    // 1500 ~ 2000ms : 전부 표시된 채 정지
    if (elapsedMs < EXPLOSION_TIME_MS) {
        warningActive = true;
        attackActive = false;
        attackProgress = 0.0f;
        revealedCount = (int)cells.size();
        return false;
    }

    // 2000ms 이후 : 전체 동시 폭발
    warningActive = false;
    attackActive = true;
    revealedCount = (int)cells.size();

    attackProgress += (float)deltaMs / (float)ATTACK_ANIM_DURATION;

    // 폭발 시작 직후 아주 짧은 구간에서만 피격 판정 1회
    if (attackProgress < 0.1f) {
        damageDone = false;
    }

    if (!damageDone && attackProgress >= 0.15f) {
        for (const auto& c : cells) {
            if (playerX == c.gx && playerY == c.gy) {
                hit = true;
                break;
            }
        }
        damageDone = true;
    }

    if (attackProgress >= 1.0f) {
        attackProgress = 1.0f;
        attackActive = false;
    }

    return hit;
}

const std::vector<AttackCell>& P1st::getCells() const {
    return cells;
}

bool P1st::isWarningActive() const {
    return warningActive;
}

bool P1st::isAttackActive() const {
    return attackActive;
}

int P1st::getRevealedCount() const {
    return revealedCount;
}

int P1st::getAttackingIndex() const {
    return attackingIndex;
}

float P1st::getAttackProgress() const {
    return attackProgress;
}