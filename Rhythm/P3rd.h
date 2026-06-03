#pragma once

#pragma once
#include "PatternBase.h"
#include <vector>

class P3rd : public PatternBase {
private:
    std::vector<AttackCell> cells;

    bool warningActive;
    bool attackActive;
    float attackProgress;

    int revealedCount;
    int attackingIndex;
    int explosionRevealCount;

    int explosionStartIndex;
    int explosionEndIndex;

    double elapsedMs;
    double explosionElapsedMs;
    bool explosionStarted;

    int lastDamageStep;

public:
    P3rd();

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

    int getExplosionStartIndex() const;
    int getExplosionEndIndex() const;
};