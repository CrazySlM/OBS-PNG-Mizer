// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "state.hpp"
#include <obs-module.h>
#include <QImage>
#include <QString>
#include <atomic>
#include <future>
#include <mutex>
#include <map>
#include <set>

namespace mizer {
class Engine {
public:
    struct PreviewLayer { QImage image; double x,y,scale,angle; bool behind,shake,breath,sway; };
    struct Preview { QImage image; Frame frame; size_t textures=0; bool loading=false; int width=512,height=512; std::vector<PreviewLayer> layers; };
    Engine();
    ~Engine();
    void setModel(Model model, QString imagesDir);
    void applyAudioSettings(const Model &draft); // Live audio-only, rolled back on discard.
    void setOnEntry(bool on);
    void setVariationMs(int ms);
    void triggerEmotion(const std::string &modelId,const std::string &emotionId);
    void holdSubmodel(const std::string &modelId,const std::string &id,bool pressed);
    void clearEmotion();
    void toggleLayer(const std::string &modelId,const std::string &id);
    void holdLayer(const std::string &modelId,const std::string &id,bool pressed);
    std::set<std::string> activeLayers();
    void triggerIdle(const std::string &modelId,const std::string &emotionId,int db,size_t index,const std::string &name);
    void reconnectAudio(); // GUI thread
    void tick(float seconds);
    void render(gs_effect_t *effect);
    Preview preview();
    std::string activeEmotion();
    uint32_t width() const { return uint32_t(dimensions.load(std::memory_order_relaxed)>>32); }
    uint32_t height() const { return uint32_t(dimensions.load(std::memory_order_relaxed)); }
    std::atomic<int> visible{0};
    std::atomic<bool> previewOpen{false};
private:
    struct Request { Model model; QString dir; unsigned revision=0; };
    struct Decoded { Request request; std::map<std::string,QImage> images; };
    struct Texture { gs_texture_t *gpu=nullptr; QImage preview; };
    static Decoded decode(Request request);
    static void volume(void*,const float*,const float*,const float*);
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
    Selection selection;
    LayerPlayer layerPlayer;
    VoiceProfile profile;
    State state;
    int globalMs=defaultVariationMs;
    bool globalEntry=false;
    void configureVariations();
    Frame frame;
    double elapsed=0;
    obs_volmeter_t *meter=nullptr;
    obs_weak_source_t *audio=nullptr;
    std::string audioId;
    std::atomic<uint64_t> dimensions{(uint64_t(512)<<32)|512};
    std::atomic<float> peak{-60};
    std::atomic<uint64_t> lastAudio{0};
};
}
