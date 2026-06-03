#pragma once
#include "PatternBase.h"
#include <vector>

class P8th : public PatternBase {
private:
    std::vector<AttackCell> topCells;
    std::vector<AttackCell> bottomCells;
    std::vector<AttackCell> allCells;

    std::vector<int> topRows;
    std::vector<int> bottomRows;

    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;

    int currentWarningGroup;   // 0 = 위, 1 = 아래, -1 = 없음
    int currentAttackGroup;    // 0 = 위, 1 = 아래, -1 = 없음

    double elapsedMs;

    int animOffset;
    bool beamToggle;
    int animTimer;

public:
    P8th();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;

    int getCurrentWarningGroup() const;
    int getCurrentAttackGroup() const;

    const std::vector<int>& getTopRows() const;
    const std::vector<int>& getBottomRows() const;

    const std::vector<AttackCell>& getTopCells() const;
    const std::vector<AttackCell>& getBottomCells() const;

    int getAnimOffset() const;
    bool getBeamToggle() const;
};
