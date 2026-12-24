// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>
#include <string>

namespace mizer {
struct Idle {
    std::string image;
    double minSeconds = 3, maxSeconds = 7, duration = .12;
    bool enabled = true;
    int chance = 100; // Шанс запуска после истечения интервала (0–100%).
};
struct Level {
    int db = -60;
    std::string image;
    std::vector<Idle> idle;
    bool ownIdle=false; // Для субмодели: пустой собственный список отключает IDLE.
    bool randomIdle=false; // Один общий таймер на список.
    double groupMin=3,groupMax=7;
};
struct Effects {
    bool breath = false, shake = false;
    double breathPercent = 1.5, breathPeriod = 4, shakePixels = 2, shakeHz = 8;
    int shakeMode = 2; // 0 постоянно, 1 речь, 2 пропорционально громкости
    int breathMode = 0;
};
constexpr int minCanvasSize=16, maxCanvasSize=4096;
struct VoiceProfile {
    std::vector<Level> levels{{}};
    double smooth = .05, release = .15, hysteresis = 2;
    Effects effects;
};
// Бит означает явно заданное значение, включая 0 и false.
enum Override : uint32_t {
    Smooth=1u<<0, Release=1u<<1, Hysteresis=1u<<2,
    Breath=1u<<3, BreathPercent=1u<<4, BreathPeriod=1u<<5, BreathMode=1u<<6,
    Shake=1u<<7, ShakePixels=1u<<8, ShakeHz=1u<<9, ShakeMode=1u<<10,
    VoiceMask=Smooth|Release|Hysteresis, BreathMask=Breath|BreathPercent|BreathPeriod|BreathMode,
    ShakeMask=Shake|ShakePixels|ShakeHz|ShakeMode, AllOverrides=VoiceMask|BreathMask|ShakeMask
};
struct Submodel : VoiceProfile {
    std::string id, name;
    bool inheritMarkers=true;
    uint32_t overrides=0;
    // Миграция прежней статической эмоции; новые PNG имеют приоритет.
    std::string defaultImage;
};
struct Model : VoiceProfile {
    std::string id, name, audioUuid;
    int width=512, height=512;
    std::vector<Submodel> submodels;
};
// Строим эффективный профиль только при смене состояния/редактировании, не на каждом кадре.
VoiceProfile resolveProfile(const Model &m,const std::string &id);
void syncMarkers(const Model &m,Submodel &sub);
// Возвращает новый индекс метки или -1, если значение недопустимо/занято.
int moveMarker(Model &m,Submodel *sub,size_t index,int db);
std::vector<std::string> imageFiles(const Model &m);
class Selection {
public:
    std::string active()const{return held.empty()?selected:held.back();}
    void toggle(const std::string &id);
    void hold(const std::string &id,bool pressed);
    void clear(){selected.clear();held.clear();}
    void validate(const Model &m);
private:
    std::string selected;
    std::vector<std::string> held;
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
    void reset(const VoiceProfile &m);
    Frame step(const VoiceProfile &m, double db, double dt);
private:
    double interval(double min,double max);
    bool roll(int chance);
    void enter(const VoiceProfile &m, size_t level);
    std::mt19937 rng;
    std::vector<double> timers;
    std::vector<size_t> candidates;
    double groupLeft=0;
    size_t active = 0;
    int idleIndex = -1;
    double idleLeft = 0, lowerFor = 0, filtered = -60, clock = 0;
};
}
