// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
#include <string>

namespace mizer {
struct Idle {
    std::string image;
    double minSeconds = 3, maxSeconds = 7, duration = .12;
    bool enabled = true;
};
struct Level {
    int db = -60;
    std::string image;
    std::vector<Idle> idle;
};
struct Emotion {
    std::string id, name, image;
    double duration = 0; // 0 — до повторного нажатия
};
struct Effects {
    bool breath = false, shake = false;
    double breathPercent = 1.5, breathPeriod = 4, shakePixels = 2, shakeHz = 8;
    int shakeMode = 2; // 0 постоянно, 1 речь, 2 пропорционально громкости
    int breathMode = 0;
};
constexpr int minCanvasSize=16, maxCanvasSize=4096;
struct Model {
    std::string id, name, audioUuid;
    std::vector<Level> levels{{}};
    int width=512, height=512;
    double smooth = .05, release = .15, hysteresis = 2;
    Effects effects;
    std::vector<Emotion> emotions;
};
struct Frame {
    std::string image, emotionId;
    double scale = 1, dx = 0, dy = 0, db = -60;
    size_t level = 0;
};

// Независимый от OBS автомат состояний. Время задаётся извне для тестов.
class State {
public:
    explicit State(unsigned seed = std::random_device{}()) : rng(seed) {}
    void reset(const Model &m);
    Frame step(const Model &m, double db, double dt);
    void trigger(const Model &m, const std::string &id);
    void clearEmotion();
private:
    double interval(const Idle &i);
    void enter(const Model &m, size_t level);
    std::mt19937 rng;
    std::vector<double> timers;
    size_t active = 0;
    int idleIndex = -1;
    std::string emotion;
    double emotionLeft = 0;
    double idleLeft = 0, lowerFor = 0, filtered = -60, clock = 0;
};
}
