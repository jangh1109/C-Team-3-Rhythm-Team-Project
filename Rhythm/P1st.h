#pragma once
#pragma once
#include "PatternBase.h"
#include <vector>

class P1st : public PatternBase {
private:
    std::vector<AttackCell> cells;   // 실제로 표시/폭발될 전체 칸
    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;
    int revealedCount;
    int attackingIndex;

    double elapsedMs;

public:
    P1st();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;
};