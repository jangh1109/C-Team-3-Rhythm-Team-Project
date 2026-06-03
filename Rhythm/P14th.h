#pragma once
#include "PatternBase.h"
#include "P5th.h"
#include <vector>

class P14th : public PatternBase {
private:
    std::vector<AttackCell> redCells;     // 안쪽
    std::vector<AttackCell> orangeCells;  // 중간
    std::vector<AttackCell> yellowCells;  // 바깥
    std::vector<AttackCell> allCells;

    P5th p5Effect;

    bool warningActive;
    bool attackActive;
    bool finished;

    int currentWarningGroup; // 0=red, 1=orange, 2=yellow, -1=none
    int currentAttackGroup;  // 0=red, 1=orange, 2=yellow, -1=none

    float visualStageAttackProgress; // 출력용 폭발 애니메이션 진행도
    float attackProgress;       // 전체 진행
    float stageAttackProgress;  // 현재 단계 진행
    bool damageDone;

    double elapsedMs;

public:
    P14th();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;
    float getAttackProgress() const override;
    float getVisualStageAttackProgress() const;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;

    int getCurrentWarningGroup() const;
    int getCurrentAttackGroup() const;
    float getStageAttackProgress() const;

    const std::vector<AttackCell>& getRedCells() const;
    const std::vector<AttackCell>& getOrangeCells() const;
    const std::vector<AttackCell>& getYellowCells() const;

    const P5th& getP5Effect() const;
};