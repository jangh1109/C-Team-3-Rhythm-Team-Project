#include "P5th.h"
#include <algorithm>
#include <cmath>

namespace {
    const double START_DELAY_MS = 20.0;
    const double IMPACT_TOTAL_MS = 460.0;   // 조금 더 자연스럽게
    const double BG_FLASH_MS = 40.0;        // 회색 반짝임은 짧게
}

static float EaseOutForP5(float t) {
    t = std::clamp(t, 0.0f, 1.0f);

    // 플레이어(♥)처럼 자연스러운 smoothstep
    float smooth = t * t * (3.0f - 2.0f * t);

    // 끝부분 살짝 감속 느낌 강화
    float extraSlow = 1.0f - (1.0f - smooth) * (1.0f - smooth);

    return std::clamp(extraSlow, 0.0f, 1.0f);
}

P5th::P5th() {
    init();
}

void P5th::init() {
    cells.clear();

    warningActive = false;
    attackActive = false;
    finished = false;

    attackProgress = 0.0f;
    trailProgress1 = 0.0f;
    trailProgress2 = 0.0f;
    elapsedMs = 0.0;

    bgFlashActive = false;
}

void P5th::updateOnBeat(int beatCount) {
    (void)beatCount;
}

bool P5th::updateAnimation(int deltaMs, int playerX, int playerY) {
    (void)playerX;
    (void)playerY;

    elapsedMs += deltaMs;

    warningActive = false;
    attackActive = false;
    bgFlashActive = false;

    if (elapsedMs < START_DELAY_MS) {
        attackProgress = 0.0f;
        trailProgress1 = 0.0f;
        trailProgress2 = 0.0f;
        return false;
    }

    double tMs = elapsedMs - START_DELAY_MS;

    if (tMs < IMPACT_TOTAL_MS) {
        attackActive = true;

        float linear = (float)(tMs / IMPACT_TOTAL_MS);
        linear = std::clamp(linear, 0.0f, 1.0f);

        attackProgress = EaseOutForP5(linear);

        // 플레이어처럼 "조금 전 위치" 잔상
        const double TRAIL_DELAY_1_MS = 28.0;
        const double TRAIL_DELAY_2_MS = 56.0;

        float trailLinear1 = (float)((tMs - TRAIL_DELAY_1_MS) / IMPACT_TOTAL_MS);
        float trailLinear2 = (float)((tMs - TRAIL_DELAY_2_MS) / IMPACT_TOTAL_MS);

        trailLinear1 = std::clamp(trailLinear1, 0.0f, 1.0f);
        trailLinear2 = std::clamp(trailLinear2, 0.0f, 1.0f);

        trailProgress1 = EaseOutForP5(trailLinear1);
        trailProgress2 = EaseOutForP5(trailLinear2);

        if (tMs < BG_FLASH_MS) {
            bgFlashActive = true;
        }

        return false;
    }

    attackActive = false;
    attackProgress = 1.0f;
    trailProgress1 = 0.92f;
    trailProgress2 = 0.84f;
    finished = true;
    return false;
}

const std::vector<AttackCell>& P5th::getCells() const { return cells; }

bool P5th::isWarningActive() const { return warningActive; }

bool P5th::isAttackActive() const { return attackActive; }

int P5th::getRevealedCount() const { return 0; }

int P5th::getAttackingIndex() const { return -1; }

float P5th::getAttackProgress() const { return attackProgress; }

float P5th::getTrailProgress1() const { return trailProgress1; }

float P5th::getTrailProgress2() const { return trailProgress2; }

bool P5th::isBgFlashActive() const { return bgFlashActive; }

float P5th::getFlashIntensity() const {
    if (!bgFlashActive) return 0.0f;

    double t = elapsedMs - START_DELAY_MS;

    if (t < 0.0) return 0.0f;
    if (t > BG_FLASH_MS) return 0.0f;

    float x = (float)(t / BG_FLASH_MS);

    // 처음엔 강하고 점점 약해짐
    return 1.0f - x;
}