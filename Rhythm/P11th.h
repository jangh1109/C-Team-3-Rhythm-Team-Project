#pragma once
#include "PatternBase.h"
#include <vector>

class P11th : public PatternBase {
private:
    std::vector<int> redRows;
    std::vector<int> orangeRows;
    std::vector<int> yellowRows;

    std::vector<AttackCell> redCells;
    std::vector<AttackCell> orangeCells;
    std::vector<AttackCell> yellowCells;
    std::vector<AttackCell> allCells;

    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;

    int currentWarningGroup; // 0=red, 1=red+orange, 2=red+orange+yellow, 3=orange+yellow, 4=yellow only, -1=none
    int currentAttackGroup;  // 0=red, 1=orange, 2=yellow, -1=none

    double elapsedMs;

    int animOffset;
    int animTimer;
    bool beamToggle;

public:
    P11th();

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
    const std::vector<AttackCell>& getYellowCells() const;

    const std::vector<int>& getRedRows() const;
    const std::vector<int>& getOrangeRows() const;
    const std::vector<int>& getYellowRows() const;

    int getAnimOffset() const;
    bool getBeamToggle() const;
};