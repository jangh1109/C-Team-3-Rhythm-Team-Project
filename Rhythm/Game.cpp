#include "Game.h"
#include <windows.h>

Game::Game(IGameMode* gameMode)
    : mode(gameMode), running(true) {
}

void Game::run() {
    DWORD prevTick = GetTickCount();

    mode->init();
    running = true;

    while (running) {
        DWORD currentTick = GetTickCount();
        int deltaMs = (int)(currentTick - prevTick);
        prevTick = currentTick;

        mode->handleInput();
        mode->update(deltaMs);
        mode->render();

        if (mode->isFinished()) {
            running = false;
        }

        Sleep(1);
    }
}

void Game::stop() {
    running = false;
}