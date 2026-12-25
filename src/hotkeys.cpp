// SPDX-License-Identifier: GPL-2.0-or-later
#include "hotkeys.hpp"
#include "outputs.hpp"
#include "i18n.hpp"
#include <util/config-file.h>
#include <set>
namespace mizer {
Hotkeys::Hotkeys(Engine &e):engine(e){
    obs_frontend_add_event_callback(frontendEvent,this);
    add("obs_png_mizer.emotion.clear",T("PNG-Mizer: сброс эмоции","PNG-Mizer: reset emotion").toStdString(),"","");
}
Hotkeys::~Hotkeys(){
    obs_frontend_remove_event_callback(frontendEvent,this);
    for(auto &[_,b]:bindings)if(b->key!=OBS_INVALID_HOTKEY_ID)obs_hotkey_unregister(b->key);
}
void Hotkeys::pressed(void *p,obs_hotkey_id,obs_hotkey_t*,bool pressed){
    auto &b=*static_cast<Binding*>(p);
    // Вызов возможен из потока горячих клавиш. GUI здесь не трогаем.
    auto dispatch=[&](Engine *player){
    if(b.layer){if(b.hold)player->holdLayer(b.modelId,b.emotionId,pressed);else if(pressed)player->toggleLayer(b.modelId,b.emotionId);return;}
    if(b.hold)player->holdSubmodel(b.modelId,b.emotionId,pressed);
    else if(pressed){if(b.emotionId.empty())player->clearEmotion();else player->triggerEmotion(b.modelId,b.emotionId);}
    };
    dispatch(b.engine);
    // A key-up must reach the old target even if the dock selection changed while held.
    for(auto &t:outputs.snapshot(pressed||!b.hold))dispatch(t.player.get());
}
void Hotkeys::load(Binding &b){
    auto *profile=obs_frontend_get_profile_config();
    if(!profile||b.key==OBS_INVALID_HOTKEY_ID)return;
    const char *json=config_get_string(profile,"Hotkeys",b.name.c_str());
    obs_data_t *data=json?obs_data_create_from_json(json):nullptr;
    obs_data_array_t *array=data?obs_data_get_array(data,"bindings"):nullptr;
    if(!array)array=obs_data_array_create();
    obs_hotkey_load(b.key,array);obs_data_array_release(array);
    if(data)obs_data_release(data);
}
void Hotkeys::frontendEvent(enum obs_frontend_event event,void *p){
    if(event==OBS_FRONTEND_EVENT_PROFILE_CHANGED)
        for(auto &[_,b]:static_cast<Hotkeys*>(p)->bindings)load(*b);
}
void Hotkeys::add(std::string name,std::string desc,std::string modelId,std::string emotionId,bool hold,bool layer){
    auto b=std::make_unique<Binding>();
    b->hold=hold;b->layer=layer;b->engine=&engine;b->modelId=std::move(modelId);b->emotionId=std::move(emotionId);b->name=name;b->description=std::move(desc);
    b->key=obs_hotkey_register_frontend(b->name.c_str(),b->description.c_str(),pressed,b.get());
    if(b->key!=OBS_INVALID_HOTKEY_ID)load(*b);
    bindings.emplace(name,std::move(b));
}
void Hotkeys::sync(const std::vector<Model>& models){
    std::set<std::string> desired{"obs_png_mizer.emotion.clear"};
    for(const auto &m:models)for(const auto &e:m.submodels)for(bool hold:{false,true}){
        // Сохраняем старый идентификатор для переключения мигрированных эмоций.
        const std::string name="obs_png_mizer.emotion."+m.id+"."+e.id+(hold?".hold":"");
        const std::string desc="PNG-Mizer: "+m.name+" / "+e.name+(hold?T(" (удержание)"," (hold)").toStdString():T(" (переключение)"," (toggle)").toStdString());
        desired.insert(name);
        auto it=bindings.find(name);
        if(it==bindings.end())add(name,desc,m.id,e.id,hold);
        else if(it->second->description!=desc){it->second->description=desc;obs_hotkey_set_description(it->second->key,desc.c_str());}
    }
    for(const auto &m:models)for(const auto &l:m.layers)for(bool hold:{false,true}){
        const auto name="obs_png_mizer.layer."+m.id+"."+l.id+(hold?".hold":"");
        const auto desc="PNG-Mizer: "+m.name+" / "+T("Слой: ","Layer: ").toStdString()+l.name+(hold?T(" (удержание)"," (hold)").toStdString():T(" (переключение)"," (toggle)").toStdString());
        desired.insert(name);
        auto it=bindings.find(name);
        if(it==bindings.end())add(name,desc,m.id,l.id,hold,true);
        else if(it->second->description!=desc){it->second->description=desc;obs_hotkey_set_description(it->second->key,desc.c_str());}
    }
    for(auto it=bindings.begin();it!=bindings.end();){
        if(desired.count(it->first)){++it;continue;}
        if(it->second->key!=OBS_INVALID_HOTKEY_ID)obs_hotkey_unregister(it->second->key);
        it=bindings.erase(it);
    }
}
}

