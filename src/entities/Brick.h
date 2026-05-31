#pragma once

namespace brick {

enum class BrickType {
    Normal,
    Split,
    Tough,
    Moving,
    Accelerating,
};

struct Brick {
    float x = 0.0f;
    float y = 0.0f;
    BrickType type = BrickType::Normal;
    int health = 1;
    bool alive = true;
    float minX = 0.0f;
    float maxX = 0.0f;
    int direction = 1;
    float speed = 0.0f;
    float time = 0.0f;
};

} // namespace brick
