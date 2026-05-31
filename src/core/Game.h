#pragma once

#include "entities/Ball.h"
#include "entities/Brick.h"
#include "entities/Paddle.h"
#include "effects/Particle.h"
#include "resources/AudioManager.h"
#include "resources/FontManager.h"

#include <vector>

namespace brick {

// 游戏界面状态枚举，用于控制主循环中的屏幕跳转逻辑。
enum class Screen {
    Menu,
    Guide,
    BrickGuide,
    Game,
    Result,
};

enum class Difficulty {
    Easy,
    Normal,
    Hard,
};

enum class PlayMode {
    Local,
    LanHost,
    LanClient,
};

// 保存游戏当前运行状态的数据结构。
// 包括分数、玩家状态、所有实体、砖块集合、额外小球、计时器、随机种子等。
struct GameState {
    Screen screen = Screen::Menu;
    bool won = false;
    int lostByPlayer = 0;
    bool penaltyApplied = false;
    int p1Score = 0;
    int p2Score = 0;
    Difficulty difficulty = Difficulty::Normal;
    PlayMode mode = PlayMode::Local;
    Paddle p1 {};
    Paddle p2 {};
    Ball ball {};
    std::vector<Ball> extraBalls;
    float spawnTimer = 0.0f;
    unsigned int seed = 0;
    std::vector<Brick> bricks;
    Fireworks fireworks;
};

class GameApp {
public:
    // 启动游戏主循环，并在窗口关闭后返回退出码。
    int run();

private:
    // 重置玩家分数，进入主菜单前调用。
    void resetScores();
    // 重置一次新游戏状态，包括砖块布局、球状态、随机种子和计时器。
    void resetGame();
    // 根据当前屏幕状态分发输入和游戏逻辑更新。
    void updateScreen(float dt);
    // 游戏进行中的主要逻辑更新，包括挡板、小球、砖块碰撞和掉球判定。
    void updatePlaying(float dt);
    // 根据当前屏幕绘制界面。
    void drawScreen() const;

    GameState game_;
    FontManager fontManager_;
    AudioManager audioManager_;
};

} // namespace brick
