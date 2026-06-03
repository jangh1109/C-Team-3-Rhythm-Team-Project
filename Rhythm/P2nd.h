#pragma once
#include "PatternBase.h"
#include <vector>

class P2nd : public PatternBase {
private:
    std::vector<AttackCell> cells;

    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;

    int revealedCount;
    int attackingIndex;
    int explosionRevealCount;

    // 이번 단계에서 실제로 터질 구간
    int explosionStartIndex;
    int explosionEndIndex;

    double elapsedMs;
    double explosionElapsedMs;
    bool explosionStarted;

public:
    P2nd();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;
    int getExplosionRevealCount() const override;

    // P2nd 전용 getter
    int getExplosionStartIndex() const;
    int getExplosionEndIndex() const;
};