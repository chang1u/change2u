#include "Game.h"

#include "raylib.h"

#ifdef USE_ENET
#include <enet/enet.h>
#endif

#include <algorithm>
#include <cmath>
#include <random>
#include <cstring>
#include <string>

// 本文件实现游戏主逻辑，包括游戏状态管理、砖块布局、球与挡板的碰撞、特效更新和屏幕绘制。
namespace brick {
namespace {

// 游戏全局屏幕、游戏区、砖块和挡板常量。
constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 640;
constexpr int kPlayX = 48;
constexpr int kPlayY = 92;
constexpr int kPlayWidth = 864;
constexpr int kPlayHeight = 468;
constexpr int kPaddleWidth = 150;
constexpr int kPaddleHeight = 14;
constexpr int kBrickRows = 4;
constexpr int kBrickCols = 12;
constexpr int kBrickWidth = 52;
constexpr int kBrickHeight = 22;
constexpr double kPi = 3.14159265358979323846;

constexpr Color kNormalBrickColor {74, 222, 128, 255};
constexpr Color kSplitBrickColor {217, 70, 239, 255};
constexpr Color kToughBrickHealth3Color {250, 204, 21, 255};
constexpr Color kToughBrickHealth2Color {249, 115, 22, 255};
constexpr Color kToughBrickHealth1Color {248, 250, 252, 255};
constexpr Color kMovingBrickColor {45, 212, 191, 255};
constexpr Color kAcceleratingBrickColor {59, 130, 246, 255};

// 返回全局随机数生成器引用，便于所有随机逻辑使用同一 RNG 实例。
std::mt19937& rng() {
    static std::mt19937 generator(std::random_device{}());
    return generator;
}

// 生成 [min, max] 区间的浮点随机数。
float randFloat(float min, float max) {
    std::uniform_real_distribution<float> distribution(min, max);
    return distribution(rng());
}

// 生成 [min, max] 区间的整数随机数。
int randInt(int min, int max) {
    std::uniform_int_distribution<int> distribution(min, max);
    return distribution(rng());
}

// 简单封装文字绘制，统一字体渲染方式。
void drawText(Font font, const std::string& text, float x, float y, float size, Color color) {
    DrawTextEx(font, text.c_str(), {x, y}, size, 2.0f, color);
}

// 在屏幕水平居中位置绘制文本。
void drawCenteredText(Font font, const std::string& text, float y, float size, Color color) {
    Vector2 measured = MeasureTextEx(font, text.c_str(), size, 2.0f);
    drawText(font, text, (kScreenWidth - measured.x) / 2.0f, y, size, color);
}

std::string modeName(PlayMode mode) {
    switch (mode) {
        case PlayMode::Local: return "本地双人";
        case PlayMode::LanHost: return "局域网主机";
        case PlayMode::LanClient: return "局域网客户端";
    }
    return "未知模式";
}

bool controlP1Locally(PlayMode mode) {
    return mode != PlayMode::LanClient;
}

bool controlP2Locally(PlayMode mode) {
    return mode != PlayMode::LanHost;
}

#ifdef USE_ENET
// ENet 网络状态（文件作用域，供 run() 中轮询使用）
ENetHost* netHost = nullptr;         // 当作服务器使用时的 host
ENetHost* netClientHost = nullptr;   // 当作客户端使用时的本地 host
ENetPeer* netPeer = nullptr;         // 连接的对端（client->server 或 server->client）
bool netConnected = false;
float netSendAccum = 0.0f;
const float kNetSendInterval = 1.0f / 30.0f;

bool netStartHost(uint16_t port = 12345) {
    ENetAddress address;
    address.host = ENET_HOST_ANY;
    address.port = port;
    netHost = enet_host_create(&address, 32, 2, 0, 0);
    return netHost != nullptr;
}

bool netStartClient(const char* host = "127.0.0.1", uint16_t port = 12345) {
    ENetAddress address;
    enet_address_set_host(&address, host);
    address.port = port;
    netClientHost = enet_host_create(NULL, 1, 2, 0, 0);
    if (!netClientHost) return false;
    netPeer = enet_host_connect(netClientHost, &address, 2, 0);
    return netPeer != nullptr;
}

void netStop() {
    if (netPeer) {
        enet_peer_disconnect_now(netPeer, 0);
        netPeer = nullptr;
    }
    if (netHost) {
        enet_host_destroy(netHost);
        netHost = nullptr;
    }
    if (netClientHost) {
        enet_host_destroy(netClientHost);
        netClientHost = nullptr;
    }
    netConnected = false;
    netSendAccum = 0.0f;
}
#endif

// 根据砖块类型返回对应颜色，便于绘制时区分效果。
Color brickColor(const Brick& brick) {
    if (brick.type == BrickType::Split) {
        return kSplitBrickColor;
    }
    if (brick.type == BrickType::Tough) {
        if (brick.health >= 3) {
            return kToughBrickHealth3Color;
        }
        if (brick.health == 2) {
            return kToughBrickHealth2Color;
        }
        return kToughBrickHealth1Color;
    }
    if (brick.type == BrickType::Moving) {
        return kMovingBrickColor;
    }
    if (brick.type == BrickType::Accelerating) {
        return kAcceleratingBrickColor;
    }
    return kNormalBrickColor;
}

// 返回初始化小球状态，根据难度调整速度。
Ball initialBall(Difficulty difficulty) {
    float multiplier = 1.0f;
    if (difficulty == Difficulty::Easy) {
        multiplier = 0.72f;
    } else if (difficulty == Difficulty::Hard) {
        multiplier = 1.32f;
    }
    return {kPlayX + kPlayWidth / 2.0f, kPlayY + kPlayHeight - 72.0f, 300.0f * multiplier, -170.0f * multiplier, 8.0f, 0};
}

// 创建一个砖块实体，移动型砖块根据初始位置设置移动范围和速度。
Brick makeBrick(float x, float y, BrickType type, int health) {
    Brick brick;
    brick.x = x;
    brick.y = y;
    brick.type = type;
    brick.health = health;
    brick.alive = true;
    brick.minX = x;
    brick.maxX = x;

    if (type == BrickType::Moving || type == BrickType::Accelerating) {
        brick.minX = std::max<float>(kPlayX + 8.0f, x - 12.0f);
        brick.maxX = std::min<float>(kPlayX + kPlayWidth - kBrickWidth - 8.0f, x + 12.0f);
        brick.direction = (static_cast<int>(x + y) % 2 == 0) ? 1 : -1;
        brick.speed = (type == BrickType::Moving) ? 80.0f : 96.0f;
        brick.time = (x + y) * 0.01f;
    }
    return brick;
}

// 统计当前场上存活的砖块数量。
int aliveBricks(const GameState& game) {
    return static_cast<int>(std::count_if(game.bricks.begin(), game.bricks.end(), [](const Brick& brick) {
        return brick.alive;
    }));
}

// 根据最后触球玩家为其加分。
void addScore(GameState& game, int points, int player) {
    if (player == 1) {
        game.p1Score += points;
    } else if (player == 2) {
        game.p2Score += points;
    }
}

// 掉球罚分，只会应用一次。
void applyDropPenalty(GameState& game, int player) {
    if (game.penaltyApplied) {
        return;
    }
    game.lostByPlayer = player;
    if (game.lostByPlayer == 1) {
        game.p1Score -= 10;
    } else if (game.lostByPlayer == 2) {
        game.p2Score -= 10;
    }
    game.penaltyApplied = true;
}

// 变向砖块被击中时，重新设置小球的水平方向，保持总速度不变。
void setSplitDirection(Ball& ball) {
    const float speed = std::max(180.0f, std::sqrt(ball.vx * ball.vx + ball.vy * ball.vy));
    const float xFactor = randFloat(-0.85f, 0.85f);
    ball.vx = xFactor * speed;
    ball.vy = std::sqrt(std::max(0.0f, speed * speed - ball.vx * ball.vx));
}

// 更新移动砖块位置，支持匀速和变速两种移动逻辑。
void updateMovingBricks(GameState& game, float dt) {
    for (Brick& brick : game.bricks) {
        if (!brick.alive || (brick.type != BrickType::Moving && brick.type != BrickType::Accelerating)) {
            continue;
        }
        brick.time += dt;
        float currentSpeed = brick.speed;
        if (brick.type == BrickType::Accelerating) {
            currentSpeed *= 0.55f + 0.9f * ((std::sin(brick.time * 3.0f) + 1.0f) / 2.0f);
        }
        brick.x += brick.direction * currentSpeed * dt;
        if (brick.x <= brick.minX) {
            brick.x = brick.minX;
            brick.direction = 1;
        } else if (brick.x >= brick.maxX) {
            brick.x = brick.maxX;
            brick.direction = -1;
        }
    }
}

// 挡板反弹函数，计算反弹角度并记录最后触球玩家。
void bounceFromPaddle(Ball& ball, const Paddle& paddle, int direction, int player) {
    const float center = paddle.x + kPaddleWidth / 2.0f;
    const float offset = std::clamp((ball.x - center) / (kPaddleWidth / 2.0f), -1.0f, 1.0f);
    const float speed = std::sqrt(ball.vx * ball.vx + ball.vy * ball.vy) + 10.0f;
    ball.vx = offset * speed;
    ball.vy = direction * std::max(150.0f, speed);
    ball.y = paddle.y + (direction < 0 ? -ball.radius : kPaddleHeight + ball.radius);
    ball.lastTouchedPlayer = player;
}

// 处理小球与砖块碰撞，按砖块类型执行不同效果并记录得分。
void hitBrick(GameState& game, Brick& brick, Ball& ball, const AudioManager& audio) {
    audio.playBrickHit();
    if (brick.type == BrickType::Split) {
        brick.alive = false;
        addScore(game, 5, ball.lastTouchedPlayer);
        setSplitDirection(ball);
        return;
    }

    ball.vy *= -1.0f;
    if (brick.type == BrickType::Moving) {
        brick.alive = false;
        addScore(game, 2, ball.lastTouchedPlayer);
        return;
    }
    if (brick.type == BrickType::Accelerating) {
        brick.alive = false;
        addScore(game, 3, ball.lastTouchedPlayer);
        return;
    }
    if (brick.type == BrickType::Tough) {
        brick.health -= 1;
        if (brick.health <= 0) {
            brick.alive = false;
            addScore(game, 1, ball.lastTouchedPlayer);
        }
        return;
    }

    brick.alive = false;
    addScore(game, 1, ball.lastTouchedPlayer);
}

// 生成一组粒子，用于胜利烟花特效。
void spawnFirework(Fireworks& fireworks) {
    const Vector2 center {randFloat(120.0f, kScreenWidth - 120.0f), randFloat(60.0f, 280.0f)};
    const int particleCount = 34;
    const Color palette[] = {
        {255, 101, 101, 255},
        {255, 204, 92, 255},
        {104, 220, 155, 255},
        {89, 190, 255, 255},
        {204, 132, 255, 255},
    };
    for (int i = 0; i < particleCount; ++i) {
        const float angle = static_cast<float>((2.0 * kPi * i) / particleCount);
        const float speed = randFloat(80.0f, 190.0f);
        fireworks.particles.push_back({center, {std::cos(angle) * speed, std::sin(angle) * speed}, 0.0f, randFloat(0.8f, 1.45f), palette[randInt(0, 4)]});
    }
}

// 重新设置烟花下次生成的随机时间。
void resetFireworkTimer(Fireworks& fireworks) {
    fireworks.spawnTimer = randFloat(0.32f, 0.9f);
}

// 更新烟花粒子状态并移除过期粒子。
void updateFireworks(GameState& game, float dt) {
    game.fireworks.spawnTimer -= dt;
    if (game.fireworks.spawnTimer <= 0.0f) {
        spawnFirework(game.fireworks);
        resetFireworkTimer(game.fireworks);
    }
    for (Particle& particle : game.fireworks.particles) {
        particle.age += dt;
        particle.position.x += particle.velocity.x * dt;
        particle.position.y += particle.velocity.y * dt;
        particle.velocity.y += 90.0f * dt;
    }
    game.fireworks.particles.erase(
        std::remove_if(game.fireworks.particles.begin(), game.fireworks.particles.end(), [](const Particle& particle) {
            return particle.age >= particle.lifetime;
        }),
        game.fireworks.particles.end());
}

// 绘制烟花粒子效果。
void drawFireworks(const Fireworks& fireworks) {
    for (const Particle& particle : fireworks.particles) {
        const float progress = particle.age / particle.lifetime;
        const float alpha = std::max(0.0f, 1.0f - progress);
        const float radius = std::max(1.0f, 6.0f * alpha);
        Color color = particle.color;
        color.a = static_cast<unsigned char>(255.0f * alpha);
        DrawCircleV(particle.position, radius, color);
    }
}

void drawMenu(Font font, PlayMode mode) {
    ClearBackground({20, 23, 31, 255});
    drawCenteredText(font, "胡闹砖块", 86, 58, {248, 238, 211, 255});
    drawCenteredText(font, "请选择难度", 194, 30, {160, 220, 205, 255});
    drawCenteredText(font, "1  简单", 252, 30, WHITE);
    drawCenteredText(font, "2  中等", 302, 30, WHITE);
    drawCenteredText(font, "3  困难", 352, 30, WHITE);
    drawCenteredText(font, "按 1 / 2 / 3 选择难度", 444, 24, {210, 210, 210, 255});
    drawCenteredText(font, "按 回车 默认中等，按 Q 退出", 482, 24, {210, 210, 210, 255});
#ifdef USE_ENET
    drawCenteredText(font, "按 L 本地双人，H 主机，C 客户端", 528, 24, {210, 210, 210, 255});
#else
    drawCenteredText(font, "本地模式可用；启用 USE_ENET 后可选择局域网模式", 528, 24, {210, 210, 210, 255});
#endif
    drawText(font, "当前模式：" + modeName(mode), 48, 580, 24, WHITE);
}

void drawGuide(Font font) {
    ClearBackground({20, 23, 31, 255});
    drawText(font, "← 返回", 28, 24, 24, {248, 238, 211, 255});
    drawCenteredText(font, "玩家指引", 96, 44, {248, 238, 211, 255});
    drawText(font, "1. P1（左方挡板）", 292, 204, 30, WHITE);
    drawText(font, "控制：← / →", 334, 250, 28, {160, 220, 205, 255});
    drawText(font, "2. P2（右方挡板）", 292, 324, 30, WHITE);
    drawText(font, "控制：A / D", 334, 370, 28, {160, 220, 205, 255});
    drawCenteredText(font, "按 回车 下一步，按 B 返回主菜单", 510, 24, {210, 210, 210, 255});
}

void drawBrickGuide(Font font) {
    ClearBackground({20, 23, 31, 255});
    drawText(font, "← 返回", 28, 24, 24, {248, 238, 211, 255});
    drawCenteredText(font, "砖块说明", 70, 42, {248, 238, 211, 255});
    DrawRectangle(118, 134, 58, 24, kNormalBrickColor);
    drawText(font, "普通砖块：一击破坏", 198, 128, 23, WHITE);
    drawText(font, "分值：1分", 722, 128, 23, {248, 238, 211, 255});

    DrawRectangle(118, 190, 58, 24, kSplitBrickColor);
    drawText(font, "变向砖块：击碎后小球随机改变方向，但大方向向下", 198, 184, 23, WHITE);
    drawText(font, "分值：5分", 722, 184, 23, {248, 238, 211, 255});

    DrawRectangle(118, 246, 18, 24, kToughBrickHealth3Color);
    DrawRectangle(140, 246, 18, 24, kToughBrickHealth2Color);
    DrawRectangle(162, 246, 18, 24, kToughBrickHealth1Color);
    drawText(font, "三击砖块：第3次才得分", 198, 240, 23, WHITE);
    drawText(font, "分值：1分", 722, 240, 23, {248, 238, 211, 255});

    DrawRectangle(118, 302, 58, 24, kMovingBrickColor);
    drawText(font, "匀速砖块：左右匀速移动", 198, 296, 23, WHITE);
    drawText(font, "分值：2分", 722, 296, 23, {248, 238, 211, 255});

    DrawRectangle(118, 358, 58, 24, kAcceleratingBrickColor);
    drawText(font, "变速砖块：左右变速移动", 198, 352, 23, WHITE);
    drawText(font, "分值：3分", 722, 352, 23, {248, 238, 211, 255});

    drawText(font, "计分规则：", 118, 432, 25, {160, 220, 205, 255});
    drawText(font, "最后碰球的玩家获得击碎砖块的分数", 118, 470, 22, WHITE);
    drawText(font, "P1 左方挡板玩家，P2 右方挡板玩家", 118, 502, 22, WHITE);
    drawText(font, "掉球玩家扣10分", 118, 534, 22, WHITE);

    drawCenteredText(font, "按 回车 开始游戏，按 B 返回", 594, 22, {210, 210, 210, 255});
}

// 绘制游戏进行中的界面，包括砖块、挡板、所有小球以及本局随机种子。
void drawPlaying(Font font, const GameState& game) {
    ClearBackground({18, 21, 29, 255});
    drawText(font, "剩余砖块：" + std::to_string(aliveBricks(game)), 48, 26, 24, WHITE);
    drawText(font, "P1 分数：" + std::to_string(game.p1Score), 244, 26, 24, {248, 238, 211, 255});
    drawText(font, "P2 分数：" + std::to_string(game.p2Score), 430, 26, 24, {248, 238, 211, 255});
    drawText(font, "P1 ←/→    P2 A/D    ESC 菜单", 610, 26, 22, {200, 205, 215, 255});

    DrawRectangleLines(kPlayX, kPlayY, kPlayWidth, kPlayHeight, {92, 105, 125, 255});
    for (const Brick& brick : game.bricks) {
        if (brick.alive) {
            DrawRectangleRounded({brick.x, brick.y, kBrickWidth, kBrickHeight}, 0.18f, 6, brickColor(brick));
        }
    }

    DrawRectangleRounded({game.p2.x, game.p2.y, kPaddleWidth, kPaddleHeight}, 0.4f, 8, {248, 196, 92, 255});
    DrawRectangleRounded({game.p1.x, game.p1.y, kPaddleWidth, kPaddleHeight}, 0.4f, 8, {110, 216, 184, 255});
    drawText(font, "P2", game.p2.x - 42.0f, game.p2.y - 10.0f, 22, {248, 196, 92, 255});
    drawText(font, "P1", game.p1.x - 42.0f, game.p1.y - 10.0f, 22, {110, 216, 184, 255});
    DrawCircleV({game.ball.x, game.ball.y}, game.ball.radius, {248, 238, 211, 255});
    for (const Ball& b : game.extraBalls) {
        DrawCircleV({b.x, b.y}, b.radius, {248, 238, 211, 255});
    }
    // 显示本局种子号（屏幕下方中间）
    drawCenteredText(font, std::string("Seed: ") + std::to_string(game.seed), kScreenHeight - 28, 18, {200, 200, 200, 255});
}

void drawResult(Font font, const GameState& game) {
    ClearBackground({20, 23, 31, 255});
    if (game.won) {
        drawFireworks(game.fireworks);
    }

    std::string winner = "平局";
    if (game.p1Score > game.p2Score) {
        winner = "P1";
    } else if (game.p2Score > game.p1Score) {
        winner = "P2";
    }

    std::string lostBy = "无";
    if (game.lostByPlayer == 1) {
        lostBy = "P1";
    } else if (game.lostByPlayer == 2) {
        lostBy = "P2";
    }

    drawCenteredText(font, game.won ? "胜利！" : "游戏结束", 106, 54, {248, 238, 211, 255});
    drawText(font, "P1 分数：" + std::to_string(game.p1Score), 350, 218, 30, WHITE);
    drawText(font, "P2 分数：" + std::to_string(game.p2Score), 350, 268, 30, WHITE);
    drawText(font, "获胜者：" + winner, 350, 318, 30, {160, 220, 205, 255});
    if (!game.won) {
        drawText(font, "导致掉球：" + lostBy, 350, 368, 30, {238, 196, 80, 255});
    }
    drawCenteredText(font, "按 R 返回主菜单", 500, 24, {210, 210, 210, 255});
    drawCenteredText(font, "按 ESC 退出游戏", 536, 24, {210, 210, 210, 255});
}

bool backClicked() {
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), {18, 18, 118, 42});
}

} // namespace

void GameApp::resetScores() {
    game_.p1Score = 0;
    game_.p2Score = 0;
}

// 重置所有游戏数据并生成新关卡。
// 其中包括随机种子、砖块布局模板以及额外小球计时器。
void GameApp::resetGame() {
    // 两个板都在底部，左右分开
float leftPaddleX = kPlayX + 20.0f;
float rightPaddleX = kPlayX + kPlayWidth - kPaddleWidth - 20.0f;
float paddleY = kPlayY + kPlayHeight - 28.0f;

game_.p1 = {leftPaddleX, paddleY};   // P1 左板
game_.p2 = {rightPaddleX, paddleY};  // P2 右板
    game_.ball = initialBall(game_.difficulty);
    game_.extraBalls.clear();
    game_.spawnTimer = 15.0f;
    // seed RNG for this run and store seed for display
    game_.seed = std::random_device{}();
    rng().seed(game_.seed);
    game_.won = false;
    game_.lostByPlayer = 0;
    game_.penaltyApplied = false;
    game_.fireworks = {};
    game_.bricks.clear();

    const float gapX = 14.0f;
    const float gapY = 14.0f;
    const float totalWidth = kBrickCols * kBrickWidth + (kBrickCols - 1) * gapX;
    const float startX = kPlayX + (kPlayWidth - totalWidth) / 2.0f;
    const float startY = kPlayY + 78.0f;
    // 基于预设模板生成砖块布局：4 个基础形状之一。
    // 生成后再使用概率微调，使每次布局更加随机。
    std::vector<std::vector<bool>> presence(kBrickRows, std::vector<bool>(kBrickCols, false));
    int templ = randInt(0, 3);
    for (int row = 0; row < kBrickRows; ++row) {
        for (int col = 0; col < kBrickCols; ++col) {
            switch (templ) {
                case 0: // 全满砖墙
                    presence[row][col] = true;
                    break;
                case 1: // 中间空心：第5-8列(1-based) -> idx 4..7
                    if (col < 4 || col > 7) presence[row][col] = true;
                    break;
                case 2: { // 金字塔形
                    // rows: 0->4, 1->6, 2->8, 3->10
                    int counts[4] = {4, 6, 8, 10};
                    int n = counts[row];
                    int start = (kBrickCols - n) / 2;
                    if (col >= start && col < start + n) presence[row][col] = true;
                    break;
                }
                case 3: // 两条线：第1行和第3行有砖 (1-based rows 1 and 3 -> idx 0 and 2)
                    if (row == 0 || row == 2) presence[row][col] = true;
                    break;
            }
        }
    }

    for (int row = 0; row < kBrickRows; ++row) {
        for (int col = 0; col < kBrickCols; ++col) {
            if (!presence[row][col]) continue;
            // 25% 概率消失，形成洞和稀疏布局。
            if (randFloat(0.0f, 1.0f) < 0.25f) continue;
            // 决定砖块类型，先按默认概率生成，再做 15% 类型转换。
            BrickType type = BrickType::Normal;
            int health = 1;
            // 默认类型概率分布，用于产生多样玩法。
            if (randFloat(0.0f, 1.0f) < 0.08f) {
                type = BrickType::Accelerating;
            } else if (randFloat(0.0f, 1.0f) < 0.12f) {
                type = BrickType::Moving;
            } else if (randFloat(0.0f, 1.0f) < 0.10f) {
                type = BrickType::Split;
            } else if (randFloat(0.0f, 1.0f) < 0.10f) {
                type = BrickType::Tough;
                health = 3;
            }
            // 15% 概率改变类型（覆盖当前 type）
            if (randFloat(0.0f, 1.0f) < 0.15f) {
                int t = randInt(0, 4);
                switch (t) {
                    case 0: type = BrickType::Normal; health = 1; break;
                    case 1: type = BrickType::Split; health = 1; break;
                    case 2: type = BrickType::Tough; health = 3; break;
                    case 3: type = BrickType::Moving; health = 1; break;
                    case 4: type = BrickType::Accelerating; health = 1; break;
                }
            }
            game_.bricks.push_back(makeBrick(startX + col * (kBrickWidth + gapX), startY + row * (kBrickHeight + gapY), type, health));
        }
    }

#ifdef USE_ENET
    // 初始化/重置网络连接（重置旧连接并根据选择启动主机或客户端）
    netStop();
    if (game_.mode == PlayMode::LanHost) {
        if (!netStartHost()) {
            TraceLog(LOG_ERROR, "ENet: failed to start host");
        }
    } else if (game_.mode == PlayMode::LanClient) {
        // 默认连接到 localhost，可在后续 UI 中添加输入框修改
        if (!netStartClient("127.0.0.1")) {
            TraceLog(LOG_ERROR, "ENet: failed to start client");
        }
    }
#endif

}

// 游戏进行中的主要更新逻辑：处理挡板输入、移动砖块、更新所有小球并判断掉球。
void GameApp::updatePlaying(float dt) {
    const float paddleSpeed = 460.0f;
    if (controlP1Locally(game_.mode)) {
        if (IsKeyDown(KEY_LEFT)) {
            game_.p1.x -= paddleSpeed * dt;
        }
        if (IsKeyDown(KEY_RIGHT)) {
            game_.p1.x += paddleSpeed * dt;
        }
    }
    if (controlP2Locally(game_.mode)) {
        if (IsKeyDown(KEY_A)) {
            game_.p2.x -= paddleSpeed * dt;
        }
        if (IsKeyDown(KEY_D)) {
            game_.p2.x += paddleSpeed * dt;
        }
    }
    game_.p1.x = std::clamp(game_.p1.x, static_cast<float>(kPlayX), static_cast<float>(kPlayX + kPlayWidth - kPaddleWidth));
    game_.p2.x = std::clamp(game_.p2.x, static_cast<float>(kPlayX), static_cast<float>(kPlayX + kPlayWidth - kPaddleWidth));

    updateMovingBricks(game_, dt);

    // 额外小球生成逻辑：每 15 秒加入一个新球，增加游戏难度。
    game_.spawnTimer -= dt;
    if (game_.spawnTimer <= 0.0f) {
        game_.extraBalls.push_back(initialBall(game_.difficulty));
        game_.spawnTimer = 15.0f;
    }

    Rectangle p1Rect {game_.p1.x, game_.p1.y, kPaddleWidth, kPaddleHeight};
    Rectangle p2Rect {game_.p2.x, game_.p2.y, kPaddleWidth, kPaddleHeight};

    // 统一处理单个小球的移动、边界反弹、挡板反弹与砖块碰撞。
    auto processBall = [&](Ball& ball) {
        ball.x += ball.vx * dt;
        ball.y += ball.vy * dt;

        if (ball.x - ball.radius <= kPlayX) {
            ball.x = kPlayX + ball.radius;
            ball.vx = std::abs(ball.vx);
        }
        if (ball.x + ball.radius >= kPlayX + kPlayWidth) {
            ball.x = kPlayX + kPlayWidth - ball.radius;
            ball.vx = -std::abs(ball.vx);
        }
        if (ball.y - ball.radius <= kPlayY) {
            ball.y = kPlayY + ball.radius;
            ball.vy = std::abs(ball.vy);
        }

        if (CheckCollisionCircleRec({ball.x, ball.y}, ball.radius, p1Rect)) {
            bounceFromPaddle(ball, game_.p1, -1, 1);
            audioManager_.playPaddleHit();
        }
        if (CheckCollisionCircleRec({ball.x, ball.y}, ball.radius, p2Rect)) {
            bounceFromPaddle(ball, game_.p2, -1, 2);
            audioManager_.playPaddleHit();
        }

        for (Brick& brick : game_.bricks) {
            if (!brick.alive) continue;
            Rectangle brickRect {brick.x, brick.y, kBrickWidth, kBrickHeight};
            if (CheckCollisionCircleRec({ball.x, ball.y}, ball.radius, brickRect)) {
                hitBrick(game_, brick, ball, audioManager_);
                break;
            }
        }
    };

    // primary ball
    processBall(game_.ball);
    // extra balls
    for (Ball& b : game_.extraBalls) {
        processBall(b);
    }

    if (aliveBricks(game_) == 0) {
        game_.won = true;
        game_.screen = Screen::Result;
        audioManager_.playWin();
        return;
    }

    // 掉球判定仅在底边界发生，上边界已经由反弹处理。
    auto checkDrop = [&](const Ball& ball) -> bool {
        if (ball.y - ball.radius > kPlayY + kPlayHeight) {
            applyDropPenalty(game_, ball.lastTouchedPlayer);
            game_.won = false;
            game_.screen = Screen::Result;
            audioManager_.playBallLost();
            return true;
        }
        return false;
    };

    if (checkDrop(game_.ball)) return;
    for (const Ball& b : game_.extraBalls) {
        if (checkDrop(b)) return;
    }
}

void GameApp::updateScreen(float dt) {
    if (game_.screen == Screen::Menu) {
        if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1)) {
            resetScores();
            game_.difficulty = Difficulty::Easy;
            game_.screen = Screen::Guide;
        } else if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2) || IsKeyPressed(KEY_ENTER)) {
            resetScores();
            game_.difficulty = Difficulty::Normal;
            game_.screen = Screen::Guide;
        } else if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3)) {
            resetScores();
            game_.difficulty = Difficulty::Hard;
            game_.screen = Screen::Guide;
        } else if (IsKeyPressed(KEY_L)) {
            game_.mode = PlayMode::Local;
        } else if (IsKeyPressed(KEY_H)) {
#ifdef USE_ENET
            game_.mode = PlayMode::LanHost;
#endif
        } else if (IsKeyPressed(KEY_C)) {
#ifdef USE_ENET
            game_.mode = PlayMode::LanClient;
#endif
        } else if (IsKeyPressed(KEY_Q)) {
            CloseWindow();
        }
        return;
    }

    if (game_.screen == Screen::Guide) {
        if (IsKeyPressed(KEY_B) || backClicked()) {
            game_.screen = Screen::Menu;
        } else if (IsKeyPressed(KEY_ENTER)) {
            game_.screen = Screen::BrickGuide;
        }
        return;
    }

    if (game_.screen == Screen::BrickGuide) {
        if (IsKeyPressed(KEY_B) || backClicked()) {
            game_.screen = Screen::Guide;
        } else if (IsKeyPressed(KEY_ENTER)) {
            resetGame();
            game_.screen = Screen::Game;
        }
        return;
    }

    if (game_.screen == Screen::Game) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            game_.screen = Screen::Menu;
        } else {
            updatePlaying(dt);
        }
        return;
    }

    if (game_.screen == Screen::Result) {
        if (game_.won) {
            updateFireworks(game_, dt);
        }
        if (IsKeyPressed(KEY_R)) {
            resetScores();
            game_.screen = Screen::Menu;
        } else if (IsKeyPressed(KEY_ESCAPE)) {
            CloseWindow();
        }
    }
}

void GameApp::drawScreen() const {
    const Font font = fontManager_.get();
    BeginDrawing();
    if (game_.screen == Screen::Menu) {
        drawMenu(font, game_.mode);
    } else if (game_.screen == Screen::Guide) {
        drawGuide(font);
    } else if (game_.screen == Screen::BrickGuide) {
        drawBrickGuide(font);
    } else if (game_.screen == Screen::Game) {
        drawPlaying(font, game_);
    } else {
        drawResult(font, game_);
    }
    EndDrawing();
}

int GameApp::run() {
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(kScreenWidth, kScreenHeight, "胡闹砖块");
    SetExitKey(KEY_NULL);
    InitAudioDevice();
#ifdef USE_ENET
    if (enet_initialize() != 0) {
        CloseAudioDevice();
        CloseWindow();
        return 1;
    }
#endif

    if (!fontManager_.load()) {
        CloseAudioDevice();
        CloseWindow();
        return 1;
    }
    audioManager_.load();

    resetGame();
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        const float dt = GetFrameTime();
#ifdef USE_ENET
        // 处理 ENet 事件（连接/接收/断开）
        if (netHost || netClientHost) {
            ENetEvent event;
            ENetHost* serviceHost = netHost ? netHost : netClientHost;
            while (enet_host_service(serviceHost, &event, 0) > 0) {
                if (event.type == ENET_EVENT_TYPE_CONNECT) {
                    netPeer = event.peer;
                    netConnected = true;
                    TraceLog(LOG_INFO, "ENet: peer connected");
                } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                    uint8_t msgType = static_cast<uint8_t>(event.packet->data[0]);
                    if (netHost) {
                        // 服务器端接收客户端输入（type 2）
                        if (msgType == 2 && event.packet->dataLength >= 1 + sizeof(float)) {
                            float p2x;
                            memcpy(&p2x, event.packet->data + 1, sizeof(float));
                            game_.p2.x = p2x;
                        }
                    } else {
                        // 客户端接收服务器全量状态（type 1）
                        if (msgType == 1 && event.packet->dataLength >= 1 + sizeof(float)*6 + sizeof(int)*2) {
                            size_t off = 1;
                            float p1x, p2x, ballx, bally, ballvx, ballvy;
                            int p1s, p2s;
                            memcpy(&p1x, event.packet->data + off, sizeof(float)); off += sizeof(float);
                            memcpy(&p2x, event.packet->data + off, sizeof(float)); off += sizeof(float);
                            memcpy(&ballx, event.packet->data + off, sizeof(float)); off += sizeof(float);
                            memcpy(&bally, event.packet->data + off, sizeof(float)); off += sizeof(float);
                            memcpy(&ballvx, event.packet->data + off, sizeof(float)); off += sizeof(float);
                            memcpy(&ballvy, event.packet->data + off, sizeof(float)); off += sizeof(float);
                            memcpy(&p1s, event.packet->data + off, sizeof(int)); off += sizeof(int);
                            memcpy(&p2s, event.packet->data + off, sizeof(int));
                            game_.p1.x = p1x;
                            game_.p2.x = p2x;
                            game_.ball.x = ballx;
                            game_.ball.y = bally;
                            game_.ball.vx = ballvx;
                            game_.ball.vy = ballvy;
                            game_.p1Score = p1s;
                            game_.p2Score = p2s;
                        }
                    }
                    enet_packet_destroy(event.packet);
                } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
                    netConnected = false;
                    event.peer->data = NULL;
                }
            }
        }

        // 周期性发送：服务器发送全量状态，客户端发送本地输入（挡板位置）
        netSendAccum += dt;
        if (netSendAccum >= kNetSendInterval) {
            netSendAccum = 0.0f;
            if (netHost && netPeer) {
                std::vector<uint8_t> buf(1 + sizeof(float)*6 + sizeof(int)*2);
                buf[0] = 1; // 全量状态
                size_t off = 1;
                memcpy(buf.data() + off, &game_.p1.x, sizeof(float)); off += sizeof(float);
                memcpy(buf.data() + off, &game_.p2.x, sizeof(float)); off += sizeof(float);
                memcpy(buf.data() + off, &game_.ball.x, sizeof(float)); off += sizeof(float);
                memcpy(buf.data() + off, &game_.ball.y, sizeof(float)); off += sizeof(float);
                memcpy(buf.data() + off, &game_.ball.vx, sizeof(float)); off += sizeof(float);
                memcpy(buf.data() + off, &game_.ball.vy, sizeof(float)); off += sizeof(float);
                memcpy(buf.data() + off, &game_.p1Score, sizeof(int)); off += sizeof(int);
                memcpy(buf.data() + off, &game_.p2Score, sizeof(int));
                ENetPacket* packet = enet_packet_create(buf.data(), buf.size(), ENET_PACKET_FLAG_RELIABLE);
                enet_peer_send(netPeer, 0, packet);
                enet_host_flush(netHost);
            } else if (netClientHost && netPeer) {
                std::vector<uint8_t> buf(1 + sizeof(float));
                buf[0] = 2; // 输入（挡板位置）
                memcpy(buf.data() + 1, &game_.p2.x, sizeof(float));
                ENetPacket* packet = enet_packet_create(buf.data(), buf.size(), ENET_PACKET_FLAG_UNSEQUENCED);
                enet_peer_send(netPeer, 0, packet);
                enet_host_flush(netClientHost);
            }
        }
#endif

        updateScreen(dt);
        if (WindowShouldClose()) {
            break;
        }
        drawScreen();
    }

    audioManager_.unload();
    fontManager_.unload();
#ifdef USE_ENET
    enet_deinitialize();
#endif
    CloseAudioDevice();
    CloseWindow();
    return 0;
}

} // namespace brick
