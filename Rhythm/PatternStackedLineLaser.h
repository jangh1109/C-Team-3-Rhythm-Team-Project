#pragma once
#include "PatternBase.h"
#include <vector>

class PatternStackedLineLaser : public PatternBase {
private:
    std::vector<AttackCell> cells;
    std::vector<int> rows;   // 아래에서 위로: 8,7,6,5

    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;

    int revealedCount;   // 경고로 몇 줄 보일지
    int attackingIndex;  // 현재 몇 번째 줄 발사 중인지

    int animOffset;
    bool beamToggle;
    int animTimer;

public:
    PatternStackedLineLaser();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;

    const std::vector<int>& getRows() const;
    int getAnimOffset() const;
    bool getBeamToggle() const;
};