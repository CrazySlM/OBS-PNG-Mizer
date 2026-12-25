// SPDX-License-Identifier: GPL-2.0-or-later
#include "engine.hpp"
#include <QImageReader>
#include "canvas.hpp"
#include <util/platform.h>
#include <chrono>
namespace mizer {
Engine::Engine(){
    meter=obs_volmeter_create(OBS_FADER_LOG);
    if(meter) obs_volmeter_add_callback(meter,volume,this);
    state.reset(profile);
}
Engine::~Engine(){
    // Сначала останавливаем аудио и декодирование, затем освобождаем GPU.
    if(meter){obs_volmeter_remove_callback(meter,volume,this);obs_volmeter_detach_source(meter);obs_volmeter_destroy(meter);}
    if(audio)obs_weak_source_release(audio);
    if(worker.valid())worker.wait();
    obs_enter_graphics();clearTextures(textures);clearTextures(staging);obs_leave_graphics();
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
    if(!meter)return;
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
void Engine::refreshProfile(){
    profile=resolveProfile(current.model,selection.active());
    configureVariations();
    state.reset(profile);
    const auto stamp=lastAudio.load(std::memory_order_acquire),now=os_gettime_ns();
    const float db=stamp&&now>=stamp&&now-stamp<250000000ULL?peak.load():-60;
    frame=state.step(profile,db,0);frame.emotionId=selection.active();updateLayerContext();
}
void Engine::updateLayerContext(){
    layerPlayer.updateContext(current.model,frame.emotionId,profile.levels[frame.level].db);
}
void Engine::configureVariations(){
    const auto &m=current.model;
    state.setOnEntry(m.variationMode<0?globalEntry:m.variationMode==1);
    state.setVariationMs(m.variationMs?m.variationMs:globalMs);
}
void Engine::setOnEntry(bool on){
    std::lock_guard guard(mutex);globalEntry=on;configureVariations();
}
void Engine::setVariationMs(int ms){
    std::lock_guard guard(mutex);globalMs=ms;configureVariations();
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
    // A decode may have started before a live audio edit. Keep the newest controls.
    copyAudioSettings(request.model,requested.model);
    if(current.model.id!=request.model.id)selection.clear();
    layerPlayer.bind(current.model,request.model);
    current=std::move(request);selection.validate(current.model);refreshProfile();
}
void Engine::triggerEmotion(const std::string &modelId,const std::string &id){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId)return;
    if(std::none_of(current.model.submodels.begin(),current.model.submodels.end(),[&](const auto &s){return s.id==id;}))return;
    selection.toggle(id);refreshProfile();
}
void Engine::holdSubmodel(const std::string &modelId,const std::string &id,bool pressed){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId)return;
    if(std::none_of(current.model.submodels.begin(),current.model.submodels.end(),[&](const auto &s){return s.id==id;}))return;
    auto previous=selection.active();selection.hold(id,pressed);if(previous!=selection.active())refreshProfile();
}
void Engine::toggleLayer(const std::string &modelId,const std::string &id){
    std::lock_guard guard(mutex);
    if(current.model.id==modelId&&requested.model.id==modelId)layerPlayer.toggle(current.model,id);
}
void Engine::holdLayer(const std::string &modelId,const std::string &id,bool pressed){
    std::lock_guard guard(mutex);
    if(current.model.id==modelId&&(!pressed||requested.model.id==modelId))layerPlayer.hold(current.model,id,pressed);
}
std::set<std::string> Engine::activeLayers(){
    std::lock_guard guard(mutex);std::set<std::string> ids;
    if(current.model.id==requested.model.id)
        for(const auto &item:layerPlayer.visible())ids.insert(current.model.layers[item.index].id);
    return ids;
}
void Engine::clearEmotion(){std::lock_guard guard(mutex);selection.clear();refreshProfile();}
void Engine::triggerIdle(const std::string &modelId,const std::string &emotionId,int db,size_t index,const std::string &name){
    std::lock_guard guard(mutex);
    if(current.model.id!=modelId||requested.model.id!=modelId||selection.active()!=emotionId)return;
    const auto it=std::find_if(profile.levels.begin(),profile.levels.end(),[db](const Level &l){return l.db==db;});
    if(it==profile.levels.end()||index>=it->idle.size()||it->idle[index].name!=name)return;
    if(state.triggerIdle(profile,size_t(it-profile.levels.begin()),index)){
        frame=state.step(profile,frame.db,0);frame.emotionId=selection.active();
    }
}
void Engine::setModel(Model model, QString dir){
    {
        std::lock_guard guard(mutex);
        requested={std::move(model),std::move(dir),++revision};
        // Изменение порогов и эффектов не требует повторной загрузки PNG.
        if(!worker.valid()&&!uploading&&requested.dir==current.dir&&requested.model.width==current.model.width&&requested.model.height==current.model.height&&imageFiles(requested.model)==imageFiles(current.model)){
            applyRequest(requested);started=revision;
        }
    }
    reconnectAudio();
}
Engine::Decoded Engine::decode(Request request){
    Decoded out;out.request=std::move(request);
    const int width=out.request.model.width,height=out.request.model.height;
    for(const auto &name:imageFiles(out.request.model)){
        QImageReader reader(out.request.dir+"/"+QString::fromStdString(name),"png");
        QImage img=reader.read();
        if(img.isNull()){blog(LOG_WARNING,"[OBS-PNG-Mizer] Invalid PNG: %s",name.c_str());continue;}
        auto converted=fitCanvas(img,width,height);
        if(converted.isNull()){blog(LOG_WARNING,"[OBS-PNG-Mizer] Canvas allocation failed");continue;}
        out.images.emplace(name,std::move(converted));
    }
    return out;
}
void Engine::clearTextures(std::map<std::string,Texture>& map){
    for(auto &[name,t]:map)if(t.gpu)gs_texture_destroy(t.gpu);
    map.clear();
}
void Engine::startDecode(){
    if(worker.valid()||uploading||started==revision)return;
    started=revision;
    try{worker=std::async(std::launch::async,&Engine::decode,requested);}
    catch(const std::exception &e){blog(LOG_ERROR,"[OBS-PNG-Mizer] Cannot start decoder: %s",e.what());}
}
void Engine::processLoad(){
    if(worker.valid()&&worker.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        try{auto decoded=worker.get();if(decoded.request.revision==revision)uploading=std::make_unique<Decoded>(std::move(decoded));}
        catch(const std::exception &e){blog(LOG_ERROR,"[OBS-PNG-Mizer] Decode failed: %s",e.what());}
    }
    if(uploading&&uploading->request.revision!=revision){clearTextures(staging);uploading.reset();}
    if(uploading){
        // Ограничиваем загрузку четырьмя текстурами и ориентиром 4 MiB за кадр; старый набор остаётся до полной замены.
        size_t bytesUploaded=0;
        for(int n=0;n<4&&!uploading->images.empty()&&(n==0||bytesUploaded<4*1024*1024);++n){
            auto it=uploading->images.begin();const auto &img=it->second;
            bytesUploaded+=size_t(img.sizeInBytes());
            const uint8_t *pixels=img.constBits();
            auto *gpu=gs_texture_create(uint32_t(img.width()),uint32_t(img.height()),GS_RGBA,1,&pixels,0);
            if(gpu)staging.emplace(it->first,Texture{gpu,img.scaled(256,256,Qt::KeepAspectRatio,Qt::FastTransformation)});
            else blog(LOG_WARNING,"[OBS-PNG-Mizer] Texture allocation failed");
            uploading->images.erase(it);
        }
        if(uploading->images.empty()){
            clearTextures(textures);textures.swap(staging);applyRequest(std::move(uploading->request));uploading.reset();
            // Размер OBS публикуем только после полной загрузки, вместе с новым набором текстур.
            dimensions.store((uint64_t(current.model.width)<<32)|uint64_t(current.model.height),std::memory_order_release);

        }
    }
    startDecode();
}
void Engine::tick(float seconds){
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
    if(visible.load()>0||previewOpen.load()){
        elapsed+=seconds;
        if(elapsed>=1./30.){
            const uint64_t stamp=lastAudio.load(std::memory_order_acquire);
            const uint64_t now=os_gettime_ns();
            const float db=stamp&&now>=stamp&&now-stamp<250000000ULL?peak.load():-60;
            frame=state.step(profile,db,elapsed);frame.emotionId=selection.active();updateLayerContext();layerPlayer.step(current.model,elapsed);elapsed=0;
        }
    }else elapsed=0;
}
void Engine::render(gs_effect_t *effect){
    std::lock_guard guard(mutex);
    auto it=textures.find(frame.image);
    if(it==textures.end())it=textures.find(profile.levels.front().image);
    if(!effect||(it==textures.end()&&layerPlayer.visible().empty()))return;
    // PNG с premultiplied alpha: та же схема смешивания, что у штатного источника изображений OBS.
    const bool srgb=gs_framebuffer_srgb_enabled();
    gs_enable_framebuffer_srgb(true);gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
    gs_matrix_push();
    const float w=float(current.model.width),h=float(current.model.height);
    auto motion=[&](bool shake,bool breath,bool sway){
        gs_matrix_translate3f(float(w/2+(shake?frame.dx:0)),float(h+(shake?frame.dy:0)),0);
        if(sway&&frame.angle!=0)gs_matrix_rotaa4f(0,0,1,float(frame.angle*3.141592653589793/180));
        if(breath)gs_matrix_scale3f(float(frame.scale),float(frame.scale),1);
    };
    auto draw=[&](const Texture &t){
        if(!t.gpu)return;
        gs_effect_set_texture_srgb(gs_effect_get_param_by_name(effect,"image"),t.gpu);
        gs_draw_sprite(t.gpu,0,uint32_t(w),uint32_t(h));
    };
    // Матрица дыхания/дрожания вычисляется один раз. Слои добавляют только свои смещения.
    auto layers=[&](bool behind){
        for(const auto &item:layerPlayer.visible()){
            const auto &l=current.model.layers[item.index];if(l.behind!=behind)continue;
            const auto t=textures.find(item.image);if(t==textures.end())continue;
            gs_matrix_push();
            motion(l.followShake,l.followBreath,l.followSway);
            auto p=l.pose(profile.levels[frame.level].db);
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
    gs_matrix_pop();gs_blend_state_pop();gs_enable_framebuffer_srgb(srgb);
}
std::string Engine::activeEmotion(){
    std::lock_guard<std::mutex> lock(mutex);
    return selection.active();
}
Engine::Preview Engine::preview(){
    std::lock_guard guard(mutex);
    auto it=textures.find(frame.image);
    if(it==textures.end())it=textures.find(profile.levels.front().image);
    Preview result{it==textures.end()?QImage{}:it->second.preview,frame,textures.size(),worker.valid()||uploading||started!=revision,current.model.width,current.model.height,{}};
    for(const auto &item:layerPlayer.visible()){
        const auto t=textures.find(item.image);if(t==textures.end())continue;
        const auto &l=current.model.layers[item.index];auto p=l.pose(profile.levels[frame.level].db);
        result.layers.push_back({t->second.preview,p.x,p.y,p.scale,p.angle,l.behind,l.followShake,l.followBreath,l.followSway});
    }
    return result;
}
}
