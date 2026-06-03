#pragma once
#include "IGameMode.h"

class Game {
private:
    IGameMode* mode;
    bool running;

public:
    Game(IGameMode* gameMode);

    void run();
    void stop();
};