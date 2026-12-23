// SPDX-License-Identifier: GPL-2.0-or-later
#include "engine.hpp"
#include <QImageReader>
#include <QPainter>
#include <util/platform.h>
#include <chrono>
namespace mizer {
namespace {
std::set<std::string> files(const Model &m){
    std::set<std::string> out;
    for(const auto &l:m.levels){
        if(!l.image.empty())out.insert(l.image);
        for(const auto &i:l.idle)if(!i.image.empty())out.insert(i.image);
    }
    for(const auto &em:m.emotions)if(!em.image.empty())out.insert(em.image);
    return out;
}
}
Engine::Engine(){
    meter=obs_volmeter_create(OBS_FADER_LOG);
    if(meter) obs_volmeter_add_callback(meter,volume,this);
    state.reset(current.model);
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
        if(obs_volmeter_attach_source(meter,source))audio=obs_source_get_weak_source(source);
        obs_source_release(source);
    }
}
void Engine::reconnectAudio(){
    std::string uuid;
    {std::lock_guard guard(mutex);uuid=requested.model.audioUuid;}
    if(visible.load()<=0&&!previewOpen.load())uuid.clear();
    attach(uuid);
}
void Engine::triggerEmotion(const std::string &modelId,const std::string &emotionId){
    std::lock_guard guard(mutex);
    if(current.model.id==modelId && requested.model.id==modelId)state.trigger(current.model,emotionId);
}
void Engine::clearEmotion(){std::lock_guard guard(mutex);state.clearEmotion();}
void Engine::setModel(Model model, QString dir){
    {
        std::lock_guard guard(mutex);
        requested={std::move(model),std::move(dir),++revision};
        // Изменение порогов и эффектов не требует повторной загрузки PNG.
        if(!worker.valid()&&!uploading&&requested.dir==current.dir&&files(requested.model)==files(current.model)){
            current=requested;started=revision;state.reset(current.model);frame=state.step(current.model,-60,0);
        }
    }
    reconnectAudio();
}
Engine::Decoded Engine::decode(Request request){
    Decoded out;out.request=std::move(request);
    for(const auto &name:files(out.request.model)){
        QImageReader reader(out.request.dir+"/"+QString::fromStdString(name),"png");
        QImage img=reader.read();
        if(img.isNull()){blog(LOG_WARNING,"[OBS-PNG-Mizer] Invalid PNG: %s",name.c_str());continue;}
        // Единый холст 512x512 сохраняет положение и размер источника при смене модели.
        if(img.size()!=QSize(512,512)){
            QImage canvas(512,512,QImage::Format_RGBA8888_Premultiplied);canvas.fill(Qt::transparent);
            const auto scaled=img.scaled(512,512,Qt::KeepAspectRatio,Qt::SmoothTransformation);
            QPainter painter(&canvas);painter.drawImage((512-scaled.width())/2,512-scaled.height(),scaled);painter.end();
            img=std::move(canvas);
        }
        out.images.emplace(name,img.convertToFormat(QImage::Format_RGBA8888_Premultiplied));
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
    worker=std::async(std::launch::async,&Engine::decode,requested);
}
void Engine::processLoad(){
    if(worker.valid()&&worker.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        try{auto decoded=worker.get();if(decoded.request.revision==revision)uploading=std::make_unique<Decoded>(std::move(decoded));}
        catch(const std::exception &e){blog(LOG_ERROR,"[OBS-PNG-Mizer] Decode failed: %s",e.what());}
    }
    if(uploading&&uploading->request.revision!=revision){clearTextures(staging);uploading.reset();}
    if(uploading){
        // Ограничиваем загрузку четырьмя текстурами за кадр; старый набор остаётся до полной замены.
        for(int n=0;n<4&&!uploading->images.empty();++n){
            auto it=uploading->images.begin();const auto &img=it->second;
            const uint8_t *pixels=img.constBits();
            auto *gpu=gs_texture_create(512,512,GS_RGBA,1,&pixels,0);
            if(gpu)staging.emplace(it->first,Texture{gpu,img.scaled(256,256,Qt::KeepAspectRatio,Qt::FastTransformation)});
            else blog(LOG_WARNING,"[OBS-PNG-Mizer] Texture allocation failed");
            uploading->images.erase(it);
        }
        if(uploading->images.empty()){
            clearTextures(textures);textures.swap(staging);current=std::move(uploading->request);uploading.reset();
            state.reset(current.model);frame=state.step(current.model,-60,0);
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
            frame=state.step(current.model,db,elapsed);elapsed=0;
        }
    }else elapsed=0;
}
void Engine::render(gs_effect_t *effect){
    std::lock_guard guard(mutex);
    auto it=textures.find(frame.image);
    if(it==textures.end())it=textures.find(current.model.levels.front().image);
    if(it==textures.end()||!it->second.gpu||!effect)return;
    // PNG с premultiplied alpha: та же схема смешивания, что у штатного источника изображений OBS.
    const bool srgb=gs_framebuffer_srgb_enabled();
    gs_enable_framebuffer_srgb(true);gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
    gs_matrix_push();
    gs_matrix_translate3f(float(256+frame.dx),float(512+frame.dy),0);
    gs_matrix_scale3f(float(frame.scale),float(frame.scale),1);
    gs_matrix_translate3f(-256,-512,0);
    gs_effect_set_texture_srgb(gs_effect_get_param_by_name(effect,"image"),it->second.gpu);
    gs_draw_sprite(it->second.gpu,0,512,512);
    gs_matrix_pop();gs_blend_state_pop();gs_enable_framebuffer_srgb(srgb);
}
Engine::Preview Engine::preview(){
    std::lock_guard guard(mutex);
    auto it=textures.find(frame.image);
    if(it==textures.end())it=textures.find(current.model.levels.front().image);
    return {it==textures.end()?QImage{}:it->second.preview,frame,textures.size(),worker.valid()||uploading||started!=revision};
}
}
