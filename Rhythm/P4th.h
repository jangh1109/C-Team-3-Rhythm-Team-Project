#pragma once
#include "PatternBase.h"
#include <vector>

class P4th : public PatternBase {
private:
    std::vector<AttackCell> cells;
    std::vector<int> targetRows;

    bool warningActive;
    bool attackActive;
    bool finished;
    bool damageDone;

    float attackProgress;
    double elapsedMs;

    int animOffset;
    bool beamToggle;
    int animTimer;

    int warningLineOffset;
    int warningLineTimer;

public:
    P4th();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;
    bool isWarningActive() const override;
    bool isAttackActive() const override;
    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;

    const std::vector<int>& getTargetRows() const;
    int getAnimOffset() const;
    bool getBeamToggle() const;
    int getWarningLineOffset() const;
};