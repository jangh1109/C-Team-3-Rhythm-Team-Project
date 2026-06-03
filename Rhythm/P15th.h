#pragma once
#include "PatternBase.h"
#include <vector>

class P15th : public PatternBase {
private:
    std::vector<std::vector<AttackCell>> rowCells;
    std::vector<AttackCell> allCells;

    bool warningActive;
    bool attackActive;

    int currentWarningRow; // 0~7, 없으면 -1
    int currentAttackRow;  // 0~7, 없으면 -1

    float attackProgress;
    bool damageDone;

    double elapsedMs;

    int animOffset;
    int animTimer;
    bool beamToggle;

public:
    P15th();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;

    int getCurrentWarningRow() const;
    int getCurrentAttackRow() const;

    const std::vector<AttackCell>& getRowCells(int row) const;
    std::vector<AttackCell> getActiveWarningCells() const;
    std::vector<int> getActiveWarningRows() const;

    int getAnimOffset() const;
    bool getBeamToggle() const;
};