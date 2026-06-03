#pragma once
#include "PatternBase.h"
#include "P5th.h"
#include <vector>

class P12th : public PatternBase {
private:
    std::vector<AttackCell> redCells;
    std::vector<AttackCell> orangeCells;
    std::vector<AttackCell> yellowCells;
    std::vector<AttackCell> blueCells;
    std::vector<AttackCell> purpleCells;
    std::vector<AttackCell> emptyCells;

    bool warningActive;
    bool attackActive;
    float attackProgress;
    float totalProgress;
    bool damageDone;

    int currentWarningGroup;
    int currentAttackGroup;

    double elapsedMs;

    P5th p5Effect;

public:
    P12th();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;
    float getStageAttackProgress() const;

    int getCurrentWarningGroup() const;
    int getCurrentAttackGroup() const;

    const std::vector<AttackCell>& getRedCells() const;
    const std::vector<AttackCell>& getOrangeCells() const;
    const std::vector<AttackCell>& getYellowCells() const;
    const std::vector<AttackCell>& getBlueCells() const;
    const std::vector<AttackCell>& getPurpleCells() const;

    const P5th& getP5Effect() const;

private:
    void addRing(std::vector<AttackCell>& out, int minX, int maxX, int minY, int maxY);
    
};