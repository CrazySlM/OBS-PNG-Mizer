// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "state.hpp"
#include "music.hpp"
#include "rhythm.hpp"
#include <obs-module.h>
#include <QImage>
#include <QString>
#include <atomic>
#include <future>
#include <mutex>
#include <map>
#include <set>
#include <tuple>

namespace mizer {
class Engine {
public:
    struct PreviewLayer { QImage image; double x,y,scale,angle; bool behind,shake,breath,sway; std::string id{}; };
    struct Preview { QImage image; Frame frame; size_t textures=0; bool loading=false; int width=512,height=512; std::vector<PreviewLayer> layers; };
    Engine();
    ~Engine();
    void setModel(Model model, QString imagesDir);
    void applyAudioSettings(const Model &draft); // Live audio-only, rolled back on discard.
    void triggerEmotion(const std::string &modelId,const std::string &emotionId);
    void holdSubmodel(const std::string &modelId,const std::string &id,bool pressed);
    void clearEmotion();
    std::set<std::string> outfit();
    void wear(const std::string &modelId,const std::set<std::string>&);
    void toggleLayer(const std::string &modelId,const std::string &id);
    void holdLayer(const std::string &modelId,const std::string &id,bool pressed);
    std::set<std::string> activeLayers();
    bool playEvent(const std::string&,const std::string&,size_t);
    void triggerIdle(const std::string &modelId,const std::string &emotionId,int db,size_t index,const std::string &name,bool previewTest=false);
    void resetPreviewTests();
    void releasePreviewTextures();
    void reconnectAudio(); // GUI thread
    void configureMusic(const MusicSettings &settings); // GUI thread
    void tick(float seconds);
    void render(gs_effect_t *effect);
    Preview preview(const std::string &solo={});
    std::string activeEmotion();
    uint32_t width() const { return uint32_t(dimensions.load(std::memory_order_relaxed)>>32); }
    uint32_t height() const { return uint32_t(dimensions.load(std::memory_order_relaxed)); }
    std::atomic<bool> paused{false};
    std::atomic<bool> monitoring{false};
    std::atomic<uint64_t> stepUs{0},loadMs{0},gpuNs{0},renderUs{0};
    std::atomic<size_t> previewBytes{0},textureBytes{0};
    uint64_t loadStarted=0;
    std::atomic<int> signalDb{-60};
    std::atomic<int> testDb{-61};
    std::atomic<int> visible{0};
    std::atomic<bool> previewOpen{false};
private:
    gs_timer_t *gpuTimer=nullptr;
    gs_timer_range_t *gpuRange=nullptr;
    uint64_t sampledAt=0;
    bool pendingSample=false;
    struct Request {
        Model model; QString dir; unsigned revision=0;
        bool selective=false,modelChanged=true;
        Selection nextSelection; LayerPlayer nextPlayer;
        std::set<std::string> files,reused;
        std::map<std::string,Overlay> overlayFiles;
        std::set<std::string> keys()const{
            auto result=files;for(const auto &v:overlayFiles)result.insert(v.first);return result;
        }
    };
    struct Bitmap { std::once_flag ready; QImage image,cropped; QRect bounds; };
    struct Decoded { Request request; std::map<std::string,std::shared_ptr<Bitmap>> images; };
    struct Texture { std::shared_ptr<gs_texture_t> gpu; QImage preview; QRect bounds; };
    static Decoded decode(Request request);
    static void volume(void*,const float*,const float*,const float*);
    static void musicAudio(void*,obs_source_t*,const struct audio_data*,bool);
    void detachMusic();
    void resetMusicTracking();
    void clearTextures(std::map<std::string,Texture>&);
    void startDecode();
    void processLoad();
    void attach(const std::string &uuid);
    std::mutex mutex;
    Request requested, current;
    unsigned revision=0, started=0;
    std::future<Decoded> worker;
    std::unique_ptr<Decoded> uploading;
    std::map<std::string,Texture> textures, staging;
    void refreshProfile();
    void updateLayerContext();
    void applyRequest(Request request);
    void prepareAssets(Request &request);
    Request runtimeRequest();
    void queueRuntime(Request request);
    using TextureKey=std::tuple<QString,int,int,std::string>;
    struct WarmTexture{Texture texture;uint64_t used=0;};
    std::map<TextureKey,WarmTexture> warm;
    uint64_t cacheClock=0;
    bool sameTextureOrigin(const Request &)const;
    TextureKey keyFor(const Request &,const std::string &)const;
    const Texture *cachedTexture(const Request &,const std::string &)const;
    void finishTextures(const Request &);

    Selection selection;
    LayerPlayer layerPlayer;
    VoiceProfile profile;
    State state;
    Frame frame;
    double elapsed=0;
    obs_volmeter_t *meter=nullptr;
    obs_weak_source_t *audio=nullptr;
    std::string audioId;
    std::atomic<uint64_t> dimensions{(uint64_t(512)<<32)|512};
    std::atomic<float> peak{-60};
    std::atomic<uint64_t> lastAudio{0};
    obs_source_t *musicSource=nullptr; // strong reference until callback removed
    std::string musicId;
    BeatDetector musicDetector;
    MainRhythm musicRhythm;
    RhythmMailbox musicGrid;
    RhythmFrame renderedGrid; // render thread, under Engine::mutex
    unsigned musicChannels=1,musicSampleRate=48000;
    bool musicMuted=false;
    uint64_t lastMusicPacket=0; // audio callback only
    std::atomic<bool> musicActive{false};
    std::atomic<int> musicStrength{3},musicSensitivity{50},musicSmoothing{65};
    std::atomic<int> musicMode{int(MusicMotion::Pulse)},musicSide{int(MusicDirection::Alternate)},musicAngle{3},musicPivotX{50},musicPivotY{100};
    std::atomic<uint64_t> lastBeat{0},previousBeat{0},lastSwayLeft{0},previousSwayLeft{0},lastSwayRight{0},previousSwayRight{0};
    bool nextSwayRight=false; // audio callback only, reset before attachment
};
}


