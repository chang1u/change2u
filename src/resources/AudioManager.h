#pragma once

#include "raylib.h"

namespace brick {

class AudioManager {
public:
    void load();
    void unload();

    void playPaddleHit() const;
    void playBrickHit() const;
    void playBallLost() const;
    void playWin() const;

private:
    struct SafeSound {
        Sound sound {};
        bool loaded = false;
    };

    static SafeSound loadSoundSafe(const char* path);
    static void playSoundSafe(const SafeSound& sound);
    static void unloadSoundSafe(SafeSound& sound);

    SafeSound paddleHit_;
    SafeSound brickHit_;
    SafeSound ballLost_;
    SafeSound win_;
};

} // namespace brick
