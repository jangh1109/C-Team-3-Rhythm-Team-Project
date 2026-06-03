#include <Windows.h>
#include "CommonTypes.h"
#include "CommonScreens.h"
#include "AllGames.h"

int main()
{
    while (true)
    {
       
        PlaySound(nullptr, 0, 0);

        // 시작 화면
        if (!ShowStartScreen())
            return 0;
        StageSummary stageResults[5];
        StageSummary summary;

        // ------------------------------------------------
        // 1.  Treasure_Hunt게임
        // ------------------------------------------------
        summary = TreasureHuntStage::RunTreasureHuntStage();
        if (summary.result == StageResultType::GameOver)
        {
            ShowGameOverScreen();
            continue;   // 시작 화면으로 복귀
        }
        stageResults[0] = summary;
        ShowStageClearScreen(summary, 1, 5.0);

        // ------------------------------------------------
        // 2. Bit_banger.cpp 게임
        // 
        // ------------------------------------------------
        summary = TreasureNoteStage::RunTreasureNoteStage();
        if (summary.result == StageResultType::GameOver)
        {
            ShowGameOverScreen();
            continue;   // 시작 화면으로 복귀
        }
        stageResults[3] = summary;
        ShowStageClearScreen(summary, 2, 5.0);

        // ------------------------------------------------
        // 3. Music_toktok.cpp 게임
        // ------------------------------------------------
        summary = TokTokStage::RunTokTokStage();
        if (summary.result == StageResultType::GameOver)
        {
            ShowGameOverScreen();
            continue;   // 시작 화면으로 복귀
        }
        stageResults[2] = summary;
        ShowStageClearScreen(summary, 3, 5.0);

        // ------------------------------------------------
        // 5.Beat and Avoid 게임
        // ------------------------------------------------



        summary = BeatAvoidStage::RunBeatAvoidStage();
        if (summary.result == StageResultType::GameOver)
        {
            ShowGameOverScreen();
            continue;   // 시작 화면으로 복귀
        }
        stageResults[4] = summary;
        ShowStageClearScreen(summary, 4, 5.0);

        // ------------------------------------------------
        // 4. Best trigger
        //    (박자 클릭 리듬 게임)
        // ------------------------------------------------
        
        summary = MyRhythmPack::RunMyRhythmPack();
        

        if (summary.result == StageResultType::GameOver)
        {
            ShowGameOverScreen();
            continue;   // 시작 화면으로 복귀
        }
        stageResults[1] = summary;
        ShowStageClearScreen(summary, 5, 5.0);

        

        // ------------------------------------------------
        // 최종 전체 클리어
        // ------------------------------------------------
        ShowFinalClearScreen(stageResults, 5);
    }

    return 0;
}