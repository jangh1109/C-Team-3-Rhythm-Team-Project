#pragma once
#include "PatternBase.h"
#include <vector>



class PatternLineLaser : public PatternBase {
private:
    std::vector<AttackCell> cells;
    bool warningActive;
    bool attackActive;
    float attackProgress;
    bool damageDone;
    int targetRow;

    int animOffset;      // 위아래 레이저 테두리 흐름용
    bool beamToggle;     // #### / ▒▒▒▒ 교체용
    int animTimer;       // 애니메이션 시간 누적

    int warningLineOffset;   // 추가
    int warningLineTimer;    // 추가
    bool warningLineToggle;  // 추가

public:
    PatternLineLaser();

    void init() override;
    void updateOnBeat(int beatCount) override;
    bool updateAnimation(int deltaMs, int playerX, int playerY) override;

    const std::vector<AttackCell>& getCells() const override;

    bool isWarningActive() const override;
    bool isAttackActive() const override;

    int getRevealedCount() const override;
    int getAttackingIndex() const override;
    float getAttackProgress() const override;

    int getTargetRow() const;

    int getAnimOffset() const;
    bool getBeamToggle() const;

    int getWarningLineOffset() const;
    bool getWarningLineToggle() const;
};