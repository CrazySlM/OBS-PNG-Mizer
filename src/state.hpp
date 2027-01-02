// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <map>
#include <optional>
#include <set>
#include <vector>
#include <string>

namespace mizer {
constexpr size_t maxAnimationFrames=180;
constexpr double minFrameSeconds=.04,maxFrameSeconds=60;
constexpr uint64_t maxAnimationBytes=256ULL*1024*1024;
struct Overlay {
    std::string image;
    double x=0,y=0,scale=1,angle=0;
    int opacity=100;
};
struct Pose { double x=0,y=0,scale=1,angle=0; };
struct AnimationFrame {
    std::string image;
    double seconds=.12;
    std::vector<Overlay> objects{};
    Pose offset{};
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
    bool automatic=true,button=true,interrupt=true,keepBase=false;
};
struct Level {
    int db = -60;
    std::string image;
    std::vector<Idle> idle;
    bool ownIdle=false; // Для субмодели: пустой собственный список отключает IDLE.
    double groupMin=3,groupMax=7;
    Animation animation{};
    std::vector<std::string> variations{}; // Additional distinct PNGs; primary image/clip is variant 0.
    std::string label{};
};
constexpr size_t maxVoiceVariations=32; // Includes the primary image/clip.
constexpr int minVariationMs=40,maxVariationMs=5000,defaultVariationMs=1000,defaultVariationMode=2;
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
enum class LayerTrigger { Manual, Emotion, Volume, Both };
struct LayerIdle : Idle { bool reveal=false,keep=true; };
struct LayerContext {
    std::optional<Pose> allPose;
    std::map<int,Pose> poses;
    std::optional<bool> allVisible;
    std::map<int,bool> visibility;
};
struct Layer {
    bool part=false,exclusive=false,locked=false,followHidden=false;
    std::string group;
    std::map<std::string,Pose> anchors; // Local offsets keyed by active variant ID.

    std::string parent;
    double pivotX=0,pivotY=0; // Relative to bottom centre, in canvas pixels
    bool restricted=false,followShake=true,followBreath=true,followSway=true;
    std::set<int> markers;
    std::map<int,Pose> poses;
    std::map<std::string,LayerContext> contexts; // Empty key = base visibility.
    std::vector<LayerIdle> events;
    bool allows(int db)const{return !restricted||markers.count(db);}
    Pose pose(int db)const{
        auto it=poses.find(db);
        return it==poses.end()?Pose{x,y,scale,angle}:it->second;
    }
    std::string id,name,image;
    Animation animation;
    double x=0,y=0,scale=1,angle=0;
    bool behind=false,enabled=false;
    bool quickAccess=false; // Explicit standalone control in quick actions, not a visibility setting.
    LayerTrigger trigger=LayerTrigger::Manual;
    std::string emotionId; // Empty = base model.
    int minDb=-60,maxDb=0; // Inclusive active threshold (not raw microphone peak).
};
Pose compose(Pose parent,Pose local);
Pose around(Pose pose,double x,double y);
struct Model : VoiceProfile {
    int variationMode=defaultVariationMode,variationMs=defaultVariationMs; // 0 timer, 1 entry, 2 both

    std::string id, name, audioUuid;
    int width=512, height=512;
    std::vector<Submodel> submodels;
    std::vector<Layer> layers;
    std::map<std::string,std::set<std::string>> looks;
};
// Строим эффективный профиль только при смене состояния/редактировании, не на каждом кадре.
VoiceProfile resolveProfile(const Model &m,const std::string &id);
Pose layerPose(const Model &,const Layer &,const std::string &state,int db);
std::optional<bool> layerVisibility(const Model &,const Layer &,const std::string &state,int db);
void setLayerPose(Layer &,const std::string &state,std::optional<int> db,Pose);
void resetLayerPose(Layer &,const std::string &state,std::optional<int> db);
void setLayerVisibility(Layer &,const std::string &state,std::optional<int> db,bool);
void resetLayerVisibility(Layer &,const std::string &state,std::optional<int> db);
bool hasLayerPose(const Layer &,const std::string &state,std::optional<int> db);
void remapLayerContext(Layer &,const std::string &state,int from,int to,bool swap=false);
void eraseLayerContextMarker(Layer &,const std::string &state,int db);

void syncMarkers(const Model &m,Submodel &sub);
// Возвращает новый индекс метки или -1, если значение недопустимо/занято.
int moveMarker(Model &m,Submodel *sub,size_t index,int db);
std::vector<std::string> imageFiles(const Model &m);
// Copy only live audio controls, never unsaved sprites, thresholds or effects.
bool copyAudioSettings(Model &target,const Model &source);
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
    std::vector<Overlay> objects;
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
    std::set<std::string> outfit(const Model &)const;
    bool playEvent(const Model &,const std::string &,size_t);
    void wear(const Model &,const std::set<std::string>&);
    Pose world(const Model &,const Item &) const;
    void bind(const Model &old,const Model &model);
    void toggle(const Model &m,const std::string &id);
    void hold(const Model &m,const std::string &id,bool pressed);
    void updateContext(const Model &m,const std::string &emotion,int db);
    void step(const Model &m,double dt);
    const std::vector<Item>& visible() const{return items;}
private:
    std::vector<std::string> selected,held;
    std::vector<Item> items;
    std::map<std::string,std::string> choices;
    std::map<size_t,Item> hidden;

    struct Track {
        std::vector<double> waits;
        size_t next=0;
        int playing=-1;
        double left=0;
        Playback clip;
        std::string image;
    };
    std::map<size_t,Track> tracks;
    std::mt19937 random{std::random_device{}()};
    double delay(const LayerIdle &e);
    void initTrack(Track &t,const Layer &l);

    std::map<std::string,bool> automatic,overrides,contextVisible;
    std::string activeEmotion;
    int activeDb=-60;
    bool automaticFor(const Model &m,const Layer &l) const;
    bool isVisible(const Layer &l) const;
    void rebuild(const Model &m);
};
// Textures reachable without changing outfit/state; voice changes and automatic
// reveal events must never require decoding on the render thread.
std::set<std::string> activeImageFiles(const Model &,const std::string &state,const LayerPlayer &);
// Независимый от OBS автомат состояний. Время задаётся извне для тестов.
class State {
public:
    explicit State(unsigned seed = std::random_device{}()) : rng(seed) {}
    void reset(const VoiceProfile &m);
    Frame step(const VoiceProfile &m, double db, double dt);
    bool triggerIdle(const VoiceProfile &m,size_t level,size_t index,bool previewTest=false);
    void setVariationMode(int mode){variationMode=mode;}
    void setVariationMs(int ms){variationSeconds=std::clamp(ms,minVariationMs,maxVariationMs)/1000.;}
private:
    double interval(double min,double max);
    bool roll(int chance);
    void enter(const VoiceProfile &m, size_t level);
    std::mt19937 rng;
    struct TimedIdle {size_t index;double left;};
    std::vector<TimedIdle> timers;
    Playback basePlayback,idlePlayback;
    std::array<std::vector<uint8_t>,61> bags;
    std::array<uint8_t,61> lastVariant{}; // One index per marker (-60..0 dB).
    int variationMode=defaultVariationMode;
    double variationElapsed=0,variationSeconds=defaultVariationMs/1000.;
    void chooseVariation(const Level &l);
    const Level &baseLevel(const VoiceProfile &m) const;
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


