#pragma once
#include "PatternBase.h"
#include <vector>

class P10th : public PatternBase {
private:
    std::vector<int> topOuterRows;
    std::vector<int> topInnerRows;
    std::vector<int> bottomInnerRows;
    std::vector<int> bottomOuterRows;

    std::vector<AttackCell> redCells;     // 바깥쪽 경고/공격
    std::vector<AttackCell> orangeCells;  // 안쪽 경고/공격
    std::vector<AttackCell> allCells;

    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;

    int currentWarningGroup; // 0 = red, 1 = red+orange, -1 = none
    int currentAttackGroup;  // 0 = red attack, 1 = orange attack, -1 = none

    double elapsedMs;

    int animOffset;
    int animTimer;
    bool beamToggle;

public:
    P10th();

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

    const std::vector<AttackCell>& getRedCells() const;
    const std::vector<AttackCell>& getOrangeCells() const;

    std::vector<int> getRedRows() const;
    std::vector<int> getOrangeRows() const;

    int getAnimOffset() const;
    bool getBeamToggle() const;
};