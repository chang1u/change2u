#pragma once

namespace brick {

struct Ball {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float radius = 8.0f;
    int lastTouchedPlayer = 0;
};

} // namespace brick
