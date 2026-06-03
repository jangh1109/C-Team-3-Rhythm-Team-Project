#pragma once
#include <vector>

struct AttackCell {
    int gx;
    int gy;
};

class PatternBase {
public:
    virtual ~PatternBase() {}

    virtual void init() = 0;
    virtual void updateOnBeat(int beatCount) = 0;
    virtual bool updateAnimation(int deltaMs, int playerX, int playerY) = 0;

    virtual const std::vector<AttackCell>& getCells() const = 0;

    virtual bool isWarningActive() const = 0;
    virtual bool isAttackActive() const = 0;
    //virtual bool isFinished() const = 0;

    virtual int getRevealedCount() const = 0;
    virtual int getAttackingIndex() const = 0;
    virtual float getAttackProgress() const = 0;

    virtual int getExplosionRevealCount() const { return -1; }

    virtual int getExplosionStartIndex() const { return 0; }
    virtual int getExplosionEndIndex() const { return -1; }
};