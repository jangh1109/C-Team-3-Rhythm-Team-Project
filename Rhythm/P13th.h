#pragma once
#include "PatternBase.h"
#include <vector>

class P13th : public PatternBase {
private:
    std::vector<int> topBlueRows;
    std::vector<int> bottomBlueRows;
    std::vector<int> purpleRows;

    std::vector<AttackCell> topBlueCells;
    std::vector<AttackCell> bottomBlueCells;
    std::vector<AttackCell> purpleCells;
    std::vector<AttackCell> allCells;

    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;

    int currentWarningGroup; // 0=위파랑, 1=아래파랑, 2=보라, 3=전체유지, -1=없음
    int currentAttackGroup;  // 0=전체공격, -1=없음

    double elapsedMs;

    int animOffset;
    int animTimer;
    bool beamToggle;

public:
    P13th();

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

    const std::vector<AttackCell>& getTopBlueCells() const;
    const std::vector<AttackCell>& getBottomBlueCells() const;
    const std::vector<AttackCell>& getPurpleCells() const;

    std::vector<int> getTopBlueRows() const;
    std::vector<int> getBottomBlueRows() const;
    std::vector<int> getPurpleRows() const;

    int getAnimOffset() const;
    bool getBeamToggle() const;
};