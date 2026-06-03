#pragma once
#include "PatternBase.h"
#include <vector>

class P5th : public PatternBase {
private:
    std::vector<AttackCell> cells;

    bool warningActive;
    bool attackActive;
    bool finished;

    float attackProgress;
    double elapsedMs;

    bool bgFlashActive;
    bool bgFlashTriggered;

    float trailProgress1;
    float trailProgress2;



public:
    P5th();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;
    bool isWarningActive() const override;
    bool isAttackActive() const override;
    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;


    float getTrailProgress1() const;
    float getTrailProgress2() const;
    bool isBgFlashActive() const;

    float getFlashIntensity() const;
};