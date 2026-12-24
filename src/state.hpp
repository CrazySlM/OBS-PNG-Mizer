// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>
#include <string>

namespace mizer {
constexpr size_t maxAnimationFrames=180;
constexpr double minFrameSeconds=.04,maxFrameSeconds=60;
constexpr uint64_t maxAnimationBytes=256ULL*1024*1024;
struct AnimationFrame {
    std::string image;
    double seconds=.12;
};
using Animation=std::vector<AnimationFrame>;
double animationDuration(const Animation &clip);
struct Idle {
    std::string image;
    double minSeconds = 3, maxSeconds = 7, duration = .12;
    bool enabled = true;
    int chance = 100; // Шанс запуска после истечения интервала (0–100%).
    bool independent=false; // По умолчанию входит в общий случайный таймер.
    std::string name{}; // Непустое имя делает IDLE доступным в доке.
    Animation animation{};
};
struct Level {
    int db = -60;
    std::string image;
    std::vector<Idle> idle;
    bool ownIdle=false; // Для субмодели: пустой собственный список отключает IDLE.
    double groupMin=3,groupMax=7;
    Animation animation{};
};
struct Effects {
    bool breath = true, shake = true;
    double breathPercent = 1.5, breathPeriod = 4, shakePixels = 2, shakeHz = 8;
    int shakeMode = 2; // 0 постоянно, 1 речь, 2 пропорционально громкости
    int breathMode = 2;
    double breathAngle=0; // Опциональное раскачивание в градусах.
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
    Shake=1u<<7, ShakePixels=1u<<8, ShakeHz=1u<<9, ShakeMode=1u<<10, BreathAngle=1u<<11,
    VoiceMask=Smooth|Release|Hysteresis, BreathMask=Breath|BreathPercent|BreathPeriod|BreathMode|BreathAngle,
    ShakeMask=Shake|ShakePixels|ShakeHz|ShakeMode, AllOverrides=VoiceMask|BreathMask|ShakeMask
};
struct Submodel : VoiceProfile {
    std::string id, name;
    bool inheritMarkers=true;
    uint32_t overrides=0;
    // Миграция прежней статической эмоции; новые PNG имеют приоритет.
    std::string defaultImage;
};
// Слой использует тот же холст и общую матрицу движения, что и аватар.
struct Layer {
    std::string id,name,image;
    Animation animation;
    double x=0,y=0,scale=1,angle=0;
    bool behind=false,enabled=false;
};
struct Model : VoiceProfile {
    std::string id, name, audioUuid;
    int width=512, height=512;
    std::vector<Submodel> submodels;
    std::vector<Layer> layers;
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
    double scale = 1, dx = 0, dy = 0, db = -60, angle=0;
    size_t level = 0;
};

// Курсор кадра: только переход между кадрами, без повторного поиска/декодирования.
struct Playback {size_t index=0;double passed=0;void reset(){index=0;passed=0;}
    const std::string &advance(const Animation &clip,const std::string &fallback,double dt,bool loop);};
// Каждая видимая накладка имеет свой курсор; скрытые не обновляются.
class LayerPlayer {
public:
    struct Item {size_t index; Playback playback; std::string image;};
    void bind(const Model &old,const Model &model);
    void toggle(const Model &m,const std::string &id);
    void hold(const Model &m,const std::string &id,bool pressed);
    void step(const Model &m,double dt);
    const std::vector<Item>& visible() const{return items;}
private:
    std::vector<std::string> selected,held;
    std::vector<Item> items;
    void rebuild(const Model &m);
};
// Независимый от OBS автомат состояний. Время задаётся извне для тестов.
class State {
public:
    explicit State(unsigned seed = std::random_device{}()) : rng(seed) {}
    void reset(const VoiceProfile &m);
    Frame step(const VoiceProfile &m, double db, double dt);
    bool triggerIdle(const VoiceProfile &m,size_t level,size_t index);
private:
    double interval(double min,double max);
    bool roll(int chance);
    void enter(const VoiceProfile &m, size_t level);
    std::mt19937 rng;
    struct TimedIdle {size_t index;double left;};
    std::vector<TimedIdle> timers;
    Playback basePlayback,idlePlayback;
    void startIdle(const VoiceProfile &m,size_t level,size_t index,bool manual);
    void finishIdle(const VoiceProfile &m);
    bool manual=false,idleStarted=false;
    size_t idleLevel=0;
    std::vector<size_t> candidates;
    double groupLeft=0;
    size_t active = 0;
    int idleIndex = -1;
    double idleLeft = 0, lowerFor = 0, filtered = -60, clock = 0;
};
}
