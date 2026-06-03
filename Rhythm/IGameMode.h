#pragma once

class IGameMode {
public:
    virtual ~IGameMode() {}

    virtual void init() = 0;
    virtual void handleInput() = 0;
    virtual void update(int deltaMs) = 0;
    virtual void render() = 0;

    // ✅ 추가
    virtual bool isFinished() const = 0;
    virtual bool isCleared() const = 0;
};