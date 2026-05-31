#include "AudioManager.h"

namespace brick {

AudioManager::SafeSound AudioManager::loadSoundSafe(const char* path) {
    SafeSound safeSound;
    if (IsAudioDeviceReady() && FileExists(path)) {
        safeSound.sound = LoadSound(path);
        safeSound.loaded = true;
    }
    return safeSound;
}

void AudioManager::playSoundSafe(const SafeSound& sound) {
    if (sound.loaded) {
        PlaySound(sound.sound);
    }
}

void AudioManager::unloadSoundSafe(SafeSound& sound) {
    if (sound.loaded) {
        UnloadSound(sound.sound);
        sound.loaded = false;
    }
}

void AudioManager::load() {
    paddleHit_ = loadSoundSafe("assets/sounds/paddle_hit.wav");
    brickHit_ = loadSoundSafe("assets/sounds/brick_hit.wav");
    ballLost_ = loadSoundSafe("assets/sounds/ball_lost.wav");
    win_ = loadSoundSafe("assets/sounds/win.wav");
}

void AudioManager::unload() {
    unloadSoundSafe(paddleHit_);
    unloadSoundSafe(brickHit_);
    unloadSoundSafe(ballLost_);
    unloadSoundSafe(win_);
}

void AudioManager::playPaddleHit() const {
    playSoundSafe(paddleHit_);
}

void AudioManager::playBrickHit() const {
    playSoundSafe(brickHit_);
}

void AudioManager::playBallLost() const {
    playSoundSafe(ballLost_);
}

void AudioManager::playWin() const {
    playSoundSafe(win_);
}

} // namespace brick
