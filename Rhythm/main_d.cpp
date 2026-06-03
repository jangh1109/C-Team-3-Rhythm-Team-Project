#include "AllGames.h"
#include "Game.h"
#include "beat_and_avoid.h"
//여기는 다른 사람 게임의 메인 파트임, 헷갈리지 말 것
namespace BeatAvoidStage {
    StageSummary RunBeatAvoidStage() {
        RhythmMode mode;
        Game game(&mode);
        game.run();


        StageSummary out;
        out.stageName = L"Beat And Avoid";
        out.result = mode.isCleared() ? StageResultType::Clear
            : StageResultType::GameOver; // mode 내부 게임오버 상태 꺼낼 수 있으면 반영
        out.score = 0;
        out.maxCombo = 0;
        out.miss = 0;
        return out;
    }
}