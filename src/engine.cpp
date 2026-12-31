// SPDX-License-Identifier: GPL-2.0-or-later
#include "engine.hpp"
#include <QImageReader>
#include "canvas.hpp"
#include <util/platform.h>
#include <chrono>
#include <tuple>
#include <QPainter>
namespace mizer {
static std::string objectKey(const Overlay &v){
    return v.opacity==100?v.image:v.image+"#"+std::to_string(v.opacity);
}
static std::map<std::string,Overlay> overlays(const Model &m,const std::optional<std::string> &active={}){
    std::map<std::string,Overlay> result;
    auto collect=[&](const VoiceProfile &p){
        for(const auto &l:p.levels)for(const auto &i:l.idle)for(const auto &f:i.animation)
            for(const auto &v:f.objects)if(v.opacity!=100)result.emplace(objectKey(v),v);
    };
    if(active)collect(resolveProfile(m,*active));else{collect(m);for(const auto &sub:m.submodels)collect(sub);}
    return result;
}
Engine::Engine(){
    meter=obs_volmeter_create(OBS_FADER_LOG);
    if(meter) obs_volmeter_add_callback(meter,volume,this);
    state.reset(profile);
}
Engine::~Engine(){
    // Сначала останавливаем аудио и декодирование, затем освобождаем GPU.
    detachMusic();
    if(meter){obs_volmeter_remove_callback(meter,volume,this);obs_volmeter_detach_source(meter);obs_volmeter_destroy(meter);}
    if(audio)obs_weak_source_release(audio);
    if(worker.valid())worker.wait();
    obs_enter_graphics();
    if(gpuTimer)gs_timer_destroy(gpuTimer);
    if(gpuRange)gs_timer_range_destroy(gpuRange);
    clearTextures(textures);clearTextures(staging);warm.clear();obs_leave_graphics();
}
void Engine::volume(void *p,const float*,const float *values,const float*){
    auto &self=*static_cast<Engine*>(p);
    if(!self.previewOpen.load(std::memory_order_relaxed)&&self.visible.load(std::memory_order_relaxed)<=0) return;
    // Колбэк аудиопотока не блокируется: передаём только пик и время.
    float max=-60;
    for(int i=0;i<MAX_AUDIO_CHANNELS;++i)if(std::isfinite(values[i]))max=std::max(max,values[i]);
    self.peak.store(max,std::memory_order_relaxed);
    self.lastAudio.store(os_gettime_ns(),std::memory_order_release);
}
void Engine::attach(const std::string &uuid){
    if(!meter||(uuid.empty()&&!audio&&audioId.empty()))return;
    obs_source_t *existing=audio?obs_weak_source_get_source(audio):nullptr;
    if(existing && audioId==uuid){obs_source_release(existing);return;}
    if(existing)obs_source_release(existing);
    obs_volmeter_detach_source(meter);
    if(audio){obs_weak_source_release(audio);audio=nullptr;}
    audioId=uuid; lastAudio.store(0); peak.store(-60);
    if(uuid.empty())return;
    auto *source=obs_get_source_by_uuid(uuid.c_str());
    if(source){
        if((obs_source_get_output_flags(source)&OBS_SOURCE_AUDIO)&&obs_volmeter_attach_source(meter,source))audio=obs_source_get_weak_source(source);
        obs_source_release(source);
    }
}
void Engine::reconnectAudio(){
    std::string uuid;
    {std::lock_guard guard(mutex);uuid=requested.model.audioUuid;}
    if(visible.load()<=0&&!previewOpen.load())uuid.clear();
    attach(uuid);
}
void Engine::detachMusic(){
    musicActive.store(false,std::memory_order_release);
    if(musicSource){
        obs_source_remove_audio_capture_callback(musicSource,musicAudio,this);
        obs_source_release(musicSource);musicSource=nullptr;
        resetMusicTracking();
    }
    musicId.clear();
}
void Engine::resetMusicTracking(){
    musicDetector.reset(musicSampleRate);musicRhythm.reset();lastMusicPacket=0;
    musicGrid.publish({});
    lastBeat.store(0,std::memory_order_release);previousBeat.store(0,std::memory_order_relaxed);
    lastSwayLeft.store(0,std::memory_order_relaxed);previousSwayLeft.store(0,std::memory_order_relaxed);
    lastSwayRight.store(0,std::memory_order_relaxed);previousSwayRight.store(0,std::memory_order_relaxed);nextSwayRight=false;
}
void Engine::configureMusic(const MusicSettings &settings){
    musicStrength.store(std::clamp(settings.strength,0,15),std::memory_order_relaxed);
    musicSensitivity.store(std::clamp(settings.sensitivity,0,100),std::memory_order_relaxed);
    musicSmoothing.store(std::clamp(settings.smoothing,0,100),std::memory_order_relaxed);
    const auto mode=musicMotion(int(settings.motion));
    musicMode.store(int(mode),std::memory_order_relaxed);
    musicSide.store(int(musicDirection(int(settings.direction))),std::memory_order_relaxed);
    musicAngle.store(std::clamp(settings.angle,0,15),std::memory_order_relaxed);
    musicPivotX.store(std::clamp(settings.pivotX,0,100),std::memory_order_relaxed);
    musicPivotY.store(std::clamp(settings.pivotY,0,100),std::memory_order_relaxed);
    const bool shown=visible.load(std::memory_order_relaxed)>0;
    const bool hasStrength=mode==MusicMotion::Sway?settings.angle>0:settings.strength>0;
    const bool enabled=settings.enabled&&hasStrength&&shown&&!settings.source.empty();
    if(enabled&&musicSource&&musicId==settings.source&&!obs_source_removed(musicSource)&&obs_source_active(musicSource))return;
    detachMusic();
    if(!enabled)return;
    auto *source=obs_get_source_by_uuid(settings.source.c_str());
    if(!source)return;
    // A source removed from its last scene becomes inactive even when it
    // is still referenced. Never retain an inactive source or its device.
    if(obs_source_removed(source)||!obs_source_active(source)||!(obs_source_get_output_flags(source)&OBS_SOURCE_AUDIO)){
        obs_source_release(source);return;
    }
    struct obs_audio_info info{};
    if(!obs_get_audio_info(&info)){obs_source_release(source);return;}
    musicChannels=get_audio_channels(info.speakers);
    musicSampleRate=std::max(8000u,info.samples_per_sec);musicMuted=false;
    resetMusicTracking();
    musicSource=source;musicId=settings.source;
    musicActive.store(true,std::memory_order_release);
    obs_source_add_audio_capture_callback(source,musicAudio,this);
}
void Engine::musicAudio(void *p,obs_source_t*,const struct audio_data *data,bool muted){
    auto &self=*static_cast<Engine*>(p);
    if(!self.musicActive.load(std::memory_order_acquire)||self.visible.load(std::memory_order_relaxed)<=0)return;
    if(muted){if(!self.musicMuted)self.resetMusicTracking();self.musicMuted=true;return;}
    self.musicMuted=false;
    if(!data||!data->data[0])return;
    const auto now=os_gettime_ns();
    if(self.lastMusicPacket&&now-self.lastMusicPacket>500000000ULL)self.resetMusicTracking();
    self.lastMusicPacket=now;
    const auto *left=reinterpret_cast<const float*>(data->data[0]);
    const auto *right=self.musicChannels>1?reinterpret_cast<const float*>(data->data[1]):nullptr;
    const bool hit=self.musicDetector.process(left,right,data->frames,self.musicSensitivity.load(std::memory_order_relaxed));
    uint64_t onset=0;const float salience=self.musicDetector.gridPeakPower();
    if(salience>0){
        const auto age=uint64_t(self.musicDetector.framesAfterGridBeat(data->frames))*1000000000ULL/self.musicSampleRate;
        onset=now>age?now-age:now;
    }
    self.musicRhythm.update(now,onset,salience);
    const auto grid=self.musicRhythm.frame();self.musicGrid.publish(grid);
    // Once locked, off-grid transients never launch separate motions.
    if(hit&&!grid.locked){
        const auto start=now;
        self.previousBeat.store(self.lastBeat.load(std::memory_order_relaxed),std::memory_order_relaxed);
        auto &side=self.nextSwayRight?self.lastSwayRight:self.lastSwayLeft;
        auto &older=self.nextSwayRight?self.previousSwayRight:self.previousSwayLeft;
        older.store(side.load(std::memory_order_relaxed),std::memory_order_relaxed);
        side.store(start,std::memory_order_relaxed);
        self.nextSwayRight=!self.nextSwayRight;
        self.lastBeat.store(start,std::memory_order_release);
    }
}
void Engine::refreshProfile(){
    profile=resolveProfile(current.model,selection.active());
    state.setVariationMode(current.model.variationMode);
    state.setVariationMs(current.model.variationMs);
    state.reset(profile);
    const auto stamp=lastAudio.load(std::memory_order_acquire),now=os_gettime_ns();
    const float db=stamp&&now>=stamp&&now-stamp<250000000ULL?peak.load():-60;
    frame=state.step(profile,testDb.load()>=-60?testDb.load():db,0);frame.emotionId=selection.active();updateLayerContext();
}
void Engine::updateLayerContext(){
    layerPlayer.updateContext(current.model,frame.emotionId,profile.levels[frame.level].db);
}
void Engine::applyAudioSettings(const Model &draft){
    bool reconnect=false;
    {
        std::lock_guard guard(mutex);
        if(requested.model.id!=draft.id)return;
        reconnect=requested.model.audioUuid!=draft.audioUuid;
        copyAudioSettings(requested.model,draft);
        if(copyAudioSettings(current.model,draft)){
            // Change the filter coefficients without resetting animation, emotion or idle.
            const auto id=selection.active();
            const auto &model=current.model;
            const auto it=std::find_if(model.submodels.begin(),model.submodels.end(),[&](const auto &s){return s.id==id;});
            profile.smooth=it!=model.submodels.end()&&(it->overrides&Smooth)?it->smooth:model.smooth;
            profile.release=it!=model.submodels.end()&&(it->overrides&Release)?it->release:model.release;
            profile.hysteresis=it!=model.submodels.end()&&(it->overrides&Hysteresis)?it->hysteresis:model.hysteresis;
        }
    }
    if(reconnect)reconnectAudio();
}
void Engine::applyRequest(Request request){
    copyAudioSettings(request.model,requested.model);
    const auto oldState=selection.active();
    if(request.selective){
        selection=request.nextSelection;layerPlayer=request.nextPlayer;
    }else{
        if(current.model.id!=request.model.id)selection.clear();
        layerPlayer.bind(current.model,request.model);
    }
    const bool reset=request.modelChanged||oldState!=selection.active()||current.model.id!=request.model.id;
    current=std::move(request);selection.validate(current.model);
    if(reset)refreshProfile();else updateLayerContext();
}
void Engine::prepareAssets(Request &r){
    r.reused.clear();
    if(r.selective){
        const auto id=r.nextSelection.active();
        const auto effective=resolveProfile(r.model,id);
        int db=-60;for(const auto &l:effective.levels)if(l.db<=frame.db)db=l.db;
        r.nextPlayer.updateContext(r.model,id,db);
        r.files=activeImageFiles(r.model,id,r.nextPlayer);r.overlayFiles=overlays(r.model,id);
    }else{
        const auto all=imageFiles(r.model);r.files=std::set<std::string>(all.begin(),all.end());r.overlayFiles=overlays(r.model);
    }
}
Engine::Request Engine::runtimeRequest(){
    Request r=requested;
    if(current.revision==requested.revision){r.nextSelection=selection;r.nextPlayer=layerPlayer;}
    r.modelChanged=requested.revision!=current.revision&&requested.modelChanged;r.selective=true;return r;
}
void Engine::queueRuntime(Request r){
    r.revision=++revision;prepareAssets(r);requested=std::move(r);
    // No context or texture upload is needed if the exact set is already active.
    if(!worker.valid()&&!uploading&&sameTextureOrigin(requested)&&requested.keys()==current.keys()&&textures.size()==current.keys().size()){
        applyRequest(requested);started=revision;
    }
}
bool Engine::sameTextureOrigin(const Request &r)const{
    return r.dir==current.dir&&r.model.width==current.model.width&&r.model.height==current.model.height&&r.selective==current.selective;
}
Engine::TextureKey Engine::keyFor(const Request &r,const std::string &name)const{
    return {r.dir,r.model.width,r.model.height,name};
}
const Engine::Texture *Engine::cachedTexture(const Request &request,const std::string &name)const{
    if(sameTextureOrigin(request))if(auto it=textures.find(name);it!=textures.end())return &it->second;
    if(request.selective)if(auto it=warm.find(keyFor(request,name));it!=warm.end())return &it->second.texture;
    return nullptr;
}
void Engine::finishTextures(const Request &request){
    // Graphics context is held. Active textures are never subject to the warm budget.
    constexpr size_t budget=64ULL*1024*1024;constexpr size_t limit=128;
    if(request.selective){
        for(auto &[name,t]:textures){
            auto key=keyFor(current,name);
            if(!current.selective||(sameTextureOrigin(request)&&staging.count(name)))continue;
            warm[key]={std::move(t),++cacheClock};
        }
        for(const auto &[name,t]:staging)warm.erase(keyFor(request,name));
        auto bytes=[](const Texture &t){return size_t(t.bounds.width())*t.bounds.height()*4;};
        size_t used=0;for(auto &[key,t]:warm)used+=bytes(t.texture);
        while(used>budget||warm.size()>limit){
            auto oldest=std::min_element(warm.begin(),warm.end(),[](auto &a,auto &b){return a.second.used<b.second.used;});
            if(oldest==warm.end())break;used-=bytes(oldest->second.texture);warm.erase(oldest);
        }
    }else warm.clear();
    clearTextures(textures);textures.swap(staging);
    size_t cpu=0,gpu=0;
    for(const auto &[name,t]:textures){cpu+=size_t(t.preview.sizeInBytes());gpu+=size_t(t.bounds.width())*t.bounds.height()*4;}
    for(const auto &[key,t]:warm)gpu+=size_t(t.texture.bounds.width())*t.texture.bounds.height()*4;
    textureBytes=gpu;previewBytes=cpu;
}
void Engine::triggerEmotion(const std::string &modelId,const std::string &id){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId)return;
    if(std::none_of(current.model.submodels.begin(),current.model.submodels.end(),[&](const auto &s){return s.id==id;}))return;
    if(!current.selective){selection.toggle(id);refreshProfile();}
    else{auto r=runtimeRequest();r.nextSelection.toggle(id);queueRuntime(std::move(r));}
}
void Engine::holdSubmodel(const std::string &modelId,const std::string &id,bool pressed){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId)return;
    if(std::none_of(current.model.submodels.begin(),current.model.submodels.end(),[&](const auto &s){return s.id==id;}))return;
    if(!current.selective){auto previous=selection.active();selection.hold(id,pressed);if(previous!=selection.active())refreshProfile();}
    else{auto r=runtimeRequest();r.nextSelection.hold(id,pressed);queueRuntime(std::move(r));}
}
std::set<std::string> Engine::outfit(){
    std::lock_guard guard(mutex);
    return layerPlayer.outfit(current.model);
}
void Engine::wear(const std::string &modelId,const std::set<std::string> &ids){
    std::lock_guard guard(mutex);
    if(current.model.id==modelId&&requested.model.id==modelId){
        if(!current.selective)layerPlayer.wear(current.model,ids);
        else{auto r=runtimeRequest();r.nextPlayer.wear(r.model,ids);queueRuntime(std::move(r));}
    }
}
void Engine::toggleLayer(const std::string &modelId,const std::string &id){
    std::lock_guard guard(mutex);
    if(current.model.id==modelId&&requested.model.id==modelId){
        if(!current.selective)layerPlayer.toggle(current.model,id);
        else{auto r=runtimeRequest();r.nextPlayer.toggle(r.model,id);queueRuntime(std::move(r));}
    }
}
void Engine::holdLayer(const std::string &modelId,const std::string &id,bool pressed){
    std::lock_guard guard(mutex);
    if(current.model.id==modelId&&(!pressed||requested.model.id==modelId)){
        if(!current.selective||requested.model.id!=modelId)layerPlayer.hold(current.model,id,pressed);
        else{auto r=runtimeRequest();r.nextPlayer.hold(r.model,id,pressed);queueRuntime(std::move(r));}
    }
}
std::set<std::string> Engine::activeLayers(){
    std::lock_guard guard(mutex);std::set<std::string> ids;
    if(current.model.id==requested.model.id)
        for(const auto &item:layerPlayer.visible())ids.insert(current.model.layers[item.index].id);
    return ids;
}
void Engine::clearEmotion(){
    std::lock_guard guard(mutex);
    if(!current.selective||current.model.id!=requested.model.id){selection.clear();refreshProfile();}
    else{auto r=runtimeRequest();r.nextSelection.clear();queueRuntime(std::move(r));}
}
bool Engine::playEvent(const std::string &modelId,const std::string &id,size_t j){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId)return false;
    if(!current.selective)return layerPlayer.playEvent(current.model,id,j);
    auto r=runtimeRequest();if(!r.nextPlayer.playEvent(r.model,id,j))return false;
    queueRuntime(std::move(r));return true;
}
void Engine::triggerIdle(const std::string &modelId,const std::string &emotionId,int db,size_t index,const std::string &name,bool previewTest){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId||selection.active()!=emotionId)return;
    const auto it=std::find_if(profile.levels.begin(),profile.levels.end(),[db](const Level &l){return l.db==db;});
    if(it==profile.levels.end()||index>=it->idle.size()||it->idle[index].name!=name)return;
    if(state.triggerIdle(profile,size_t(it-profile.levels.begin()),index,previewTest)){
        frame=state.step(profile,frame.db,0);frame.emotionId=selection.active();
    }
}
void Engine::resetPreviewTests(){
    std::lock_guard guard(mutex);
    if(current.model.id!=requested.model.id||current.model.id.empty())return;
    selection.clear();layerPlayer.bind(Model{},current.model);refreshProfile();
}
void Engine::releasePreviewTextures(){
    if(testDb.load()<-60||visible.load()>0||previewOpen.load())return;
    obs_enter_graphics();
    {
        std::lock_guard guard(mutex);
        if(!requested.selective&&(!textures.empty()||!staging.empty()||uploading||started==revision)){
            // Invalidate in-flight upload/decode without waiting on the UI thread.
            requested.revision=++revision;
            clearTextures(textures);clearTextures(staging);warm.clear();uploading.reset();
            textureBytes=0;previewBytes=0;
        }
    }
    obs_leave_graphics();
}
void Engine::setModel(Model model, QString dir){
    {
        std::lock_guard guard(mutex);
        Request r{std::move(model),std::move(dir),++revision};
        r.selective=testDb.load()<-60;
        if(r.selective){
            const auto &prior=requested.revision==current.revision?current.model:requested.model;
            r.nextSelection=requested.revision==current.revision?selection:requested.nextSelection;
            r.nextPlayer=requested.revision==current.revision?layerPlayer:requested.nextPlayer;
            if(prior.id!=r.model.id)r.nextSelection.clear();
            r.nextSelection.validate(r.model);r.nextPlayer.bind(prior,r.model);
        }
        prepareAssets(r);requested=std::move(r);
        // Same texture set: placement and audio edits remain instantaneous.
        if(!worker.valid()&&!uploading&&sameTextureOrigin(requested)&&requested.keys()==current.keys()&&textures.size()==current.keys().size()){
            applyRequest(requested);started=revision;
        }
    }
    reconnectAudio();
}
Engine::Decoded Engine::decode(Request request){
    Decoded out;out.request=std::move(request);
    const int width=out.request.model.width,height=out.request.model.height;
    // Coalesce simultaneous decodes without retaining a permanent CPU copy.
    using Key=std::tuple<QString,int,int>;
    static std::mutex cacheLock;
    static std::map<Key,std::weak_ptr<Bitmap>> cache;
    {
        std::lock_guard guard(cacheLock);
        for(auto it=cache.begin();it!=cache.end();){
            if(it->second.expired())it=cache.erase(it);else ++it;
        }
    }
    std::set<std::string> read=out.request.files;
    for(const auto &name:out.request.reused)read.erase(name);
    for(const auto &[key,v]:out.request.overlayFiles)if(!out.request.reused.count(key))read.insert(v.image);
    for(const auto &name:read){
        const auto path=out.request.dir+"/"+QString::fromStdString(name);
        std::shared_ptr<Bitmap> bitmap;
        {
            std::lock_guard guard(cacheLock);
            auto &slot=cache[Key{path,width,height}];
            bitmap=slot.lock();
            if(!bitmap){bitmap=std::make_shared<Bitmap>();slot=bitmap;}
        }
        std::call_once(bitmap->ready,[&]{
            QImageReader reader(path,"png");
            bitmap->image=fitCanvas(reader.read(),width,height);
            bitmap->bounds=textureBounds(bitmap->image);
            bitmap->cropped=bitmap->bounds==bitmap->image.rect()?bitmap->image:bitmap->image.copy(bitmap->bounds);
        });
        if(bitmap->image.isNull()){blog(LOG_WARNING,"[OBS-PNG-Mizer] Invalid PNG: %s",name.c_str());continue;}
        out.images.emplace(name,std::move(bitmap));
    }
    for(const auto &[key,v]:out.request.overlayFiles){
        if(out.request.reused.count(key))continue;
        auto it=out.images.find(v.image);if(it==out.images.end())continue;
        QImage img(width,height,it->second->image.format());img.fill(Qt::transparent);
        QPainter painter(&img);painter.setOpacity(v.opacity/100.);painter.drawImage(0,0,it->second->image);painter.end();
        auto bitmap=std::make_shared<Bitmap>();bitmap->image=std::move(img);bitmap->bounds=it->second->bounds;bitmap->cropped=bitmap->image.copy(bitmap->bounds);out.images.emplace(key,std::move(bitmap));
    }
    for(const auto &name:out.request.reused)out.images.erase(name);
    return out;
}
void Engine::clearTextures(std::map<std::string,Texture>& map){

    map.clear();
}
void Engine::startDecode(){
    if(worker.valid()||uploading||started==revision)return;
    started=revision;loadStarted=os_gettime_ns();
    auto request=requested;
    for(const auto &name:request.keys())if(cachedTexture(request,name))request.reused.insert(name);
    try{worker=std::async(std::launch::async,&Engine::decode,std::move(request));}
    catch(const std::exception &e){blog(LOG_ERROR,"[OBS-PNG-Mizer] Cannot start decoder: %s",e.what());}
}
void Engine::processLoad(){
    if(worker.valid()&&worker.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        try{auto decoded=worker.get();if(decoded.request.revision==revision)uploading=std::make_unique<Decoded>(std::move(decoded));}
        catch(const std::exception &e){blog(LOG_ERROR,"[OBS-PNG-Mizer] Decode failed: %s",e.what());}
    }
    if(uploading&&uploading->request.revision!=revision){clearTextures(staging);uploading.reset();}
    if(uploading){
        for(const auto &name:uploading->request.reused)if(!staging.count(name))
            if(const auto *t=cachedTexture(uploading->request,name))staging.emplace(name,*t);
        // Ограничиваем загрузку четырьмя текстурами и ориентиром 4 MiB за кадр; старый набор остаётся до полной замены.
        size_t bytesUploaded=0;
        for(int n=0;n<4&&!uploading->images.empty()&&(n==0||bytesUploaded<4*1024*1024);++n){
            auto it=uploading->images.begin();const auto &img=it->second->cropped;if(img.isNull()){uploading->images.erase(it);continue;}
            bytesUploaded+=size_t(img.sizeInBytes());
            const uint8_t *pixels=img.constBits();
            // Only touched inside the OBS graphics context. Weak entries never pin VRAM.
            using Key=std::tuple<QString,std::string,int,int>;
            static std::map<Key,std::weak_ptr<gs_texture_t>> cache;
            if(staging.empty())for(auto k=cache.begin();k!=cache.end();){
                if(k->second.expired())k=cache.erase(k);else ++k;
            }
            auto &slot=cache[Key{uploading->request.dir,it->first,uploading->request.model.width,uploading->request.model.height}];
            auto gpu=slot.lock();
            if(!gpu){
                if(auto *raw=gs_texture_create(uint32_t(img.width()),uint32_t(img.height()),GS_RGBA,1,&pixels,0)){
                    gpu.reset(raw,gs_texture_destroy);slot=gpu;
                }
            }
            if(gpu)staging.emplace(it->first,Texture{gpu,testDb.load()>=-60?it->second->image.scaled(512,512,Qt::KeepAspectRatio,Qt::FastTransformation):QImage{},it->second->bounds});
            else blog(LOG_WARNING,"[OBS-PNG-Mizer] Texture allocation failed");
            uploading->images.erase(it);
        }
        if(uploading->images.empty()){
            // On a manual transition keep the old frame if any required image failed.
            if(uploading->request.selective&&!uploading->request.modelChanged&&staging.size()!=uploading->request.keys().size()&&!current.model.id.empty()){
                blog(LOG_WARNING,"[OBS-PNG-Mizer] Texture set incomplete; retaining current configuration");
                clearTextures(staging);requested=current;requested.revision=revision;current.revision=revision;uploading.reset();return;
            }
            finishTextures(uploading->request);loadMs=(os_gettime_ns()-loadStarted)/1000000;
            applyRequest(std::move(uploading->request));uploading.reset();
            // Размер OBS публикуем только после полной загрузки, вместе с новым набором текстур.
            dimensions.store((uint64_t(current.model.width)<<32)|uint64_t(current.model.height),std::memory_order_release);

        }
    }
    startDecode();
}
void Engine::tick(float seconds){
    if(!previewOpen.load()&&visible.load()<=0){
        signalDb=-60;
        if(testDb.load()>=-60){
            std::lock_guard guard(mutex);
            if(worker.valid()&&worker.wait_for(std::chrono::seconds(0))==std::future_status::ready)
                try{worker.get();}catch(const std::exception &){}
        }
        return;
    }
    bool gpuWork=false;
    {
        std::lock_guard guard(mutex);
        startDecode();
        gpuWork=uploading || (worker.valid() && worker.wait_for(std::chrono::seconds(0))==std::future_status::ready);
    }
    // Графический контекст нужен только при загрузке, а не при каждом тике.
    // При загрузке сохраняем порядок захвата graphics -> mutex, как в render.
    if(gpuWork){
        obs_enter_graphics();
        {std::lock_guard guard(mutex);processLoad();}
        obs_leave_graphics();
    }
    std::lock_guard guard(mutex);
    if(!paused.load()&&(visible.load()>0||previewOpen.load())){
        elapsed+=seconds;
        if(elapsed>=1./30.){
            const uint64_t stamp=lastAudio.load(std::memory_order_acquire);
            const uint64_t now=os_gettime_ns();
            const float db=stamp&&now>=stamp&&now-stamp<250000000ULL?peak.load():-60;
            signalDb=int(db);const int test=testDb.load();frame=state.step(profile,test>=-60?test:db,elapsed);frame.emotionId=selection.active();updateLayerContext();layerPlayer.step(current.model,elapsed);elapsed=0;
            if(monitoring.load())stepUs=(os_gettime_ns()-now)/1000;
        }
    }else elapsed=0;
}
void Engine::render(gs_effect_t *effect){
    std::lock_guard guard(mutex);
    auto it=textures.find(frame.image);
    if(it==textures.end())it=textures.find(profile.levels.front().image);
    if(!effect||(it==textures.end()&&layerPlayer.visible().empty()&&frame.objects.empty()))return;
    // Request one GPU sample each second. Read it on a later frame.
    const auto begin=monitoring.load()?os_gettime_ns():0;
    bool sample=false;
    if(begin&&begin-sampledAt>=1000000000ULL){
        if(!gpuTimer)gpuTimer=gs_timer_create();
        if(!gpuRange)gpuRange=gs_timer_range_create();
        if(pendingSample){
            uint64_t ticks=0,frequency=0;bool disjoint=true;
            if(gs_timer_range_get_data(gpuRange,&disjoint,&frequency)&&!disjoint&&frequency&&gs_timer_get_data(gpuTimer,&ticks))
                gpuNs=uint64_t(double(ticks)*1e9/double(frequency));
            else gpuNs=0;
            pendingSample=false;
        }
        sampledAt=begin;
        if(gpuTimer&&gpuRange){gs_timer_range_begin(gpuRange);gs_timer_begin(gpuTimer);sample=true;}
    }
    // PNG с premultiplied alpha: та же схема смешивания, что у штатного источника изображений OBS.
    const bool srgb=gs_framebuffer_srgb_enabled();
    gs_enable_framebuffer_srgb(true);gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
    gs_matrix_push();
    const float w=float(current.model.width),h=float(current.model.height);
    // Shared outer transform includes base, all layers and IDLE overlays,
    // irrespective of their independent breathing/shake/sway flags.
    auto beat=lastBeat.load(std::memory_order_acquire);
    if(musicActive.load(std::memory_order_acquire))musicGrid.read(renderedGrid);else renderedGrid={};
    const auto now=(beat||renderedGrid.stamp)?os_gettime_ns():0;
    const float gridMix=renderedGrid.blendAt(now);
    if(beat||gridMix>0){
        const int smoothing=musicSmoothing.load(std::memory_order_relaxed);
        const auto previous=previousBeat.load(std::memory_order_relaxed);
        if(musicMotion(musicMode.load(std::memory_order_relaxed))==MusicMotion::Sway){
            const auto direction=musicDirection(musicSide.load(std::memory_order_relaxed));
            const SwayBeats sides{lastSwayLeft.load(std::memory_order_relaxed),previousSwayLeft.load(std::memory_order_relaxed),
                lastSwayRight.load(std::memory_order_relaxed),previousSwayRight.load(std::memory_order_relaxed)};
            const int amplitude=musicAngle.load(std::memory_order_relaxed);
            const float reaction=musicSwayAngle(direction,beat,previous,sides,now,amplitude,smoothing);
            const float angle=gridMix>0?reaction*(1.f-gridMix)+amplitude*gridMix*gridWave(renderedGrid,now,direction,smoothing):reaction;
            if(angle!=0.f){
                const auto pivot=musicPivot(w,h,musicPivotX.load(std::memory_order_relaxed),musicPivotY.load(std::memory_order_relaxed));
                gs_matrix_translate3f(pivot.x,pivot.y,0);
                gs_matrix_rotaa4f(0,0,1,float(angle*3.141592653589793/180));
                gs_matrix_translate3f(-pivot.x,-pivot.y,0);
            }
        }else{
            const int strength=musicStrength.load(std::memory_order_relaxed);
            const float reactive=std::max(musicScale(beat,now,strength,smoothing),musicScale(previous,now,strength,smoothing));
            const float pulse=gridMix>0?1.f+(reactive-1.f)*(1.f-gridMix)+strength*.01f*gridMix*gridWave(renderedGrid,now,MusicDirection::Right,smoothing):reactive;
            if(pulse!=1.f){
                gs_matrix_translate3f(w/2,h,0);
                gs_matrix_scale3f(pulse,pulse,1);
                gs_matrix_translate3f(-w/2,-h,0);
            }
        }
        // Longest music envelope is 425 ms (sway, maximum smoothing).
        if(now>=beat&&now-beat>450000000ULL)lastBeat.compare_exchange_strong(beat,0,std::memory_order_relaxed);
    }
    auto motion=[&](bool shake,bool breath,bool sway){
        gs_matrix_translate3f(float(w/2+(shake?frame.dx:0)),float(h+(shake?frame.dy:0)),0);
        if(sway&&frame.angle!=0)gs_matrix_rotaa4f(0,0,1,float(frame.angle*3.141592653589793/180));
        if(breath)gs_matrix_scale3f(float(frame.scale),float(frame.scale),1);
    };
    auto draw=[&](const Texture &t){
        if(!t.gpu)return;
        gs_effect_set_texture_srgb(gs_effect_get_param_by_name(effect,"image"),t.gpu.get());
        gs_matrix_push();gs_matrix_translate3f(float(t.bounds.x()),float(t.bounds.y()),0);
        gs_draw_sprite(t.gpu.get(),0,uint32_t(t.bounds.width()),uint32_t(t.bounds.height()));
        gs_matrix_pop();
    };
    // Все слои используют одну фазу движения и собственный набор преобразований.
    auto layers=[&](bool behind){
        for(const auto &item:layerPlayer.visible()){
            const auto &l=current.model.layers[item.index];if(l.behind!=behind)continue;
            const auto t=textures.find(item.image);if(t==textures.end())continue;
            gs_matrix_push();
            motion(l.followShake,l.followBreath,l.followSway);
            auto p=layerPlayer.world(current.model,item);
            gs_matrix_translate3f(float(p.x),float(p.y),0);
            if(p.angle!=0)gs_matrix_rotaa4f(0,0,1,float(p.angle*3.141592653589793/180));
            if(p.scale!=1)gs_matrix_scale3f(float(p.scale),float(p.scale),1);
            gs_matrix_translate3f(-w/2,-h,0);draw(t->second);gs_matrix_pop();
        }
    };
    layers(true);
    if(it!=textures.end()){
        gs_matrix_push();motion(true,true,true);gs_matrix_translate3f(-w/2,-h,0);draw(it->second);gs_matrix_pop();
    }
    layers(false);
    for(const auto &v:frame.objects){
        auto t=textures.find(objectKey(v));if(t==textures.end())continue;
        gs_matrix_push();motion(true,true,true);
        gs_matrix_translate3f(float(v.x),float(v.y),0);
        gs_matrix_rotaa4f(0,0,1,float(v.angle*3.141592653589793/180));
        gs_matrix_scale3f(float(v.scale),float(v.scale),1);
        gs_matrix_translate3f(-w/2,-h,0);draw(t->second);gs_matrix_pop();
    }
    gs_matrix_pop();gs_blend_state_pop();gs_enable_framebuffer_srgb(srgb);
    if(sample){gs_timer_end(gpuTimer);gs_timer_range_end(gpuRange);pendingSample=true;}
    if(begin)renderUs=(os_gettime_ns()-begin)/1000;
}
std::string Engine::activeEmotion(){
    std::lock_guard<std::mutex> lock(mutex);
    return selection.active();
}
Engine::Preview Engine::preview(const std::string &solo){
    std::lock_guard guard(mutex);
    auto it=textures.find(frame.image);
    if(it==textures.end())it=textures.find(profile.levels.front().image);
    Preview result{it==textures.end()?QImage{}:it->second.preview,frame,textures.size(),worker.valid()||uploading||started!=revision,current.model.width,current.model.height,{}};
    for(const auto &item:layerPlayer.visible()){
        const auto t=textures.find(item.image);if(t==textures.end())continue;
        const auto &l=current.model.layers[item.index];auto p=layerPlayer.world(current.model,item);
        result.layers.push_back({t->second.preview,p.x,p.y,p.scale,p.angle,l.behind,l.followShake,l.followBreath,l.followSway,l.id});
    }
    // A hidden item can be inspected without touching live visibility or trigger state.
    if(!solo.empty()&&std::none_of(result.layers.begin(),result.layers.end(),[&](auto &l){return l.id==solo;})){
        const auto &layers=current.model.layers;
        auto it=std::find_if(layers.begin(),layers.end(),[&](auto &l){return l.id==solo;});
        if(it!=layers.end()){
            auto t=textures.find(it->image);
            if(t!=textures.end()){
                auto p=layerPlayer.world(current.model,{size_t(it-layers.begin()),{},it->image});
                result.layers.push_back({t->second.preview,p.x,p.y,p.scale,p.angle,it->behind,false,false,false,it->id});
            }
        }
    }
    for(const auto &v:frame.objects){
        auto t=textures.find(objectKey(v));if(t!=textures.end())
            result.layers.push_back({t->second.preview,v.x,v.y,v.scale,v.angle,false,true,true,true});
    }
    return result;
}
}


