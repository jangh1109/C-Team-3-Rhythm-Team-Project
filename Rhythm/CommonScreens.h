#pragma once
#include "CommonTypes.h"

bool ShowStartScreen();
void ShowStageClearScreen(const StageSummary& s, int stageIndex, double seconds = 5.0);
void ShowGameOverScreen();
void ShowFinalClearScreen(const StageSummary* summaries, int count);

bool ShowRhythmGuideScreen(int stageType);