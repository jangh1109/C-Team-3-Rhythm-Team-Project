#pragma once

#include <string>

enum class StageResultType
{
    Clear,
    GameOver
};

struct StageSummary
{
    StageResultType result = StageResultType::Clear;
    int score = 0;
    int maxCombo = 0;
    int perfect = 0;
    int good = 0;
    int miss = 0;
    int extra1 = 0;
    int extra2 = 0;
    std::wstring stageName;
};