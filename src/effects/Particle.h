#pragma once

#include "raylib.h"

#include <vector>

namespace brick {

struct Particle {
    Vector2 position {};
    Vector2 velocity {};
    float age = 0.0f;
    float lifetime = 1.0f;
    Color color = WHITE;
};

struct Fireworks {
    std::vector<Particle> particles;
    float spawnTimer = 0.0f;
};

} // namespace brick
