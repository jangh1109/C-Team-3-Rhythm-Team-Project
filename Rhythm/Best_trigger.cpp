#include "AllGames.h"
#include "CommonScreens.h"
#include "chapter_2.h"   // FruitStage / VolleyStage / JumpStage 선언
#include <ctime>
namespace MyRhythmPack
{
    StageSummary RunMyRhythmPack()
    {
        int totalScore = 0;
        int totalPerfect = 0;
        int totalGood = 0;
        int totalMiss = 0;
        int bestCombo = 0;

        int select = 0, prev_select = 4545, repeat_count = 0;
        srand((unsigned int)time(NULL));

        while (true) {

            select = rand() % 3 + 1;
            
            StageSummary summary;
            if (prev_select != select)
                repeat_count++;
            else
                continue;

            if (select == 1) {
                // 2-1. 과일
                ShowRhythmGuideScreen(0);
                summary = FruitStage::RunFruitStage();
                if (summary.result == StageResultType::GameOver)
                    return summary;
                totalScore += summary.score;
                totalPerfect += summary.perfect;
                totalGood += summary.good;
                totalMiss += summary.miss;
                if (summary.maxCombo > bestCombo) bestCombo = summary.maxCombo;
                ShowStageClearScreen(summary, 21, 5.0);
            }
            if (select == 2) {
                // 2-2. 공 던지기
                ShowRhythmGuideScreen(1);
                summary = VolleyStage::RunVolleyStage();
                if (summary.result == StageResultType::GameOver)
                    return summary;
                totalScore += summary.score;
                totalPerfect += summary.perfect;
                totalGood += summary.good;
                totalMiss += summary.miss;
                if (summary.maxCombo > bestCombo) bestCombo = summary.maxCombo;
                ShowStageClearScreen(summary, 22, 5.0);
            }
            if (select == 3) {
                // 2-3. 점프
                ShowRhythmGuideScreen(2);
                summary = JumpStage::RunJumpStage();
                if (summary.result == StageResultType::GameOver)
                    return summary;
                totalScore += summary.score;
                totalPerfect += summary.perfect;
                totalGood += summary.good;
                totalMiss += summary.miss;
                if (summary.maxCombo > bestCombo) bestCombo = summary.maxCombo;
                ShowStageClearScreen(summary, 23, 5.0);
            }

            prev_select = select;
            if (repeat_count == 2)
                break;
        }
        // 패키지 전체 결과
        StageSummary out;
        out.result = StageResultType::Clear;
        out.stageName = L"Best_trigger";
        out.score = totalScore;
        out.maxCombo = bestCombo;
        out.perfect = totalPerfect;
        out.good = totalGood;
        out.miss = totalMiss;
        return out;
    }
}