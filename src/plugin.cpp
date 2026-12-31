// SPDX-License-Identifier: GPL-2.0-or-later
#include "outputs.hpp"
#include "window.hpp"
#include "i18n.hpp"
#include <obs-frontend-api.h>
#include <util/bmem.h>
#include <QAction>
#include <QMainWindow>
#include <QPointer>
#include <memory>

OBS_DECLARE_MODULE()
OBS_MODULE_AUTHOR("CrazySlM | Built with ChatGPT (OpenAI)")
namespace {
std::shared_ptr<mizer::Engine> engine;
QPointer<mizer::Window> window;
QPointer<QAction> action;
constexpr const char *dockId="obs-png-mizer-emotions";
bool dockRegistered=false;
using namespace mizer;
struct Instance {
    std::shared_ptr<Output> out=std::make_shared<Output>();
    std::shared_ptr<Engine> engine=out->player;
    bool shown=false;
};
void update(void *p,obs_data_t *data){
    auto &o=*static_cast<Instance*>(p)->out;
    std::string model=obs_data_get_string(data,"model"),audio=obs_data_get_string(data,"audio");
    std::lock_guard guard(outputs.lock);
    if(model.empty())model=outputs.legacyModel;
    if(o.model!=model||o.audio!=audio)o.pending=true;
    o.model=model;o.audio=audio;
    o.music={obs_data_get_bool(data,"music_enabled"),obs_data_get_string(data,"music_source"),
        int(obs_data_get_int(data,"music_strength")),int(obs_data_get_int(data,"music_sensitivity")),
        int(obs_data_get_int(data,"music_smoothing")),
        musicMotion(int(obs_data_get_int(data,"music_motion"))),
        musicDirection(int(obs_data_get_int(data,"music_direction"))),
        int(obs_data_get_int(data,"music_angle")),
        int(obs_data_get_int(data,"music_pivot_x")),
        int(obs_data_get_int(data,"music_pivot_y"))};
}
void *create(obs_data_t *data,obs_source_t *src){
    auto *s=new Instance;
    s->out->uuid=obs_source_get_uuid(src);
    s->out->name=QString::fromUtf8(obs_source_get_name(src));
    std::string model,audio;
    {std::lock_guard guard(outputs.lock);model=outputs.legacyModel;audio=outputs.legacyAudio;}
    if(!obs_data_has_user_value(data,"model"))obs_data_set_string(data,"model",model.c_str());
    if(!obs_data_has_user_value(data,"audio"))obs_data_set_string(data,"audio",audio.c_str());
    update(s,data);
    {std::lock_guard guard(outputs.lock);outputs.sources.push_back(s->out);}
    return s;
}
void defaults(obs_data_t *data){
    obs_data_set_default_bool(data,"music_enabled",false);
    obs_data_set_default_string(data,"music_source","");
    obs_data_set_default_int(data,"music_strength",3);
    obs_data_set_default_int(data,"music_sensitivity",50);
    obs_data_set_default_int(data,"music_smoothing",65);
    obs_data_set_default_int(data,"music_motion",int(MusicMotion::Pulse));
    obs_data_set_default_int(data,"music_direction",int(MusicDirection::Alternate));
    obs_data_set_default_int(data,"music_angle",3);
    obs_data_set_default_int(data,"music_pivot_x",50);
    obs_data_set_default_int(data,"music_pivot_y",100);
}
obs_properties_t *properties(void*){
    auto *props=obs_properties_create();
    auto *models=obs_properties_add_list(props,"model",T("Модель","Model").toUtf8().constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
    {std::lock_guard guard(outputs.lock);
     for(auto &[id,label]:outputs.library)obs_property_list_add_string(models,label.c_str(),id.c_str());}
    auto *audio=obs_properties_add_list(props,"audio",T("Источник голоса","Voice source").toUtf8().constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(audio,T("Без звука","None").toUtf8().constData(),"");
    auto *music=obs_properties_create();
    auto *musicSource=obs_properties_add_list(music,"music_source",T("Источник музыки","Music source").toUtf8().constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(musicSource,T("Без звука","None").toUtf8().constData(),"");
    auto *motion=obs_properties_add_list(music,"music_motion",T("Тип реакции","Motion type").toUtf8().constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(motion,T("Пульсация","Pulse").toUtf8().constData(),int(MusicMotion::Pulse));
    obs_property_list_add_int(motion,T("Покачивание","Sway").toUtf8().constData(),int(MusicMotion::Sway));
    obs_property_set_long_description(motion,T("Изменение масштаба или наклон всей модели в такт музыке.","Scale or tilt the entire model to the music.").toUtf8().constData());
    auto *strength=obs_properties_add_int_slider(music,"music_strength",T("Сила пульсации (%)","Pulse strength (%)").toUtf8().constData(),0,15,1);
    obs_property_set_long_description(strength,T("Максимальное увеличение масштаба всей модели.","Maximum scale increase of the entire model.").toUtf8().constData());
    auto *angle=obs_properties_add_int_slider(music,"music_angle",T("Угол покачивания (°)","Sway angle (°)").toUtf8().constData(),0,15,1);
    obs_property_set_long_description(angle,T("Максимальный наклон модели вокруг выбранной точки.","Maximum tilt around the selected pivot.").toUtf8().constData());
    auto *direction=obs_properties_add_list(music,"music_direction",T("Направление покачивания","Sway direction").toUtf8().constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(direction,T("Влево","Left").toUtf8().constData(),int(MusicDirection::Left));
    obs_property_list_add_int(direction,T("Вправо","Right").toUtf8().constData(),int(MusicDirection::Right));
    obs_property_list_add_int(direction,T("Поочерёдно","Alternate").toUtf8().constData(),int(MusicDirection::Alternate));
    obs_property_set_long_description(direction,T("Относительно зрителя. Поочерёдно: сторона меняется с каждым ударом.","From the viewer's perspective. Alternate switches sides on each detected beat.").toUtf8().constData());
    auto *pivotX=obs_properties_add_int_slider(music,"music_pivot_x",T("Точка наклона X (%)","Sway pivot X (%)").toUtf8().constData(),0,100,1);
    obs_property_set_long_description(pivotX,T("Координата по ширине холста: 0% слева, 50% по центру, 100% справа.","Canvas width: 0% left, 50% centre, 100% right.").toUtf8().constData());
    auto *pivotY=obs_properties_add_int_slider(music,"music_pivot_y",T("Точка наклона Y (%)","Sway pivot Y (%)").toUtf8().constData(),0,100,1);
    obs_property_set_long_description(pivotY,T("Координата по высоте холста: 0% сверху, 50% по центру, 100% снизу.","Canvas height: 0% top, 50% centre, 100% bottom.").toUtf8().constData());
    // OBS invokes the modified callback on initial property application and
    // when the user changes motion, without changing inactive values.
    obs_property_set_visible(angle,false);obs_property_set_visible(direction,false);
    obs_property_set_visible(pivotX,false);obs_property_set_visible(pivotY,false);
    obs_property_set_modified_callback(motion,[](obs_properties_t *p,obs_property_t*,obs_data_t *data){
        const bool sway=musicMotion(int(obs_data_get_int(data,"music_motion")))==MusicMotion::Sway;
        for(const auto *name:{"music_strength","music_angle","music_direction","music_pivot_x","music_pivot_y"})
            if(auto *field=obs_properties_get(p,name))obs_property_set_visible(field,std::string(name)=="music_strength"?!sway:sway);
        return true;
    });
    auto *sensitivity=obs_properties_add_int_slider(music,"music_sensitivity",T("Чувствительность к ритму (%)","Beat sensitivity (%)").toUtf8().constData(),0,100,1);
    obs_property_set_long_description(sensitivity,T("Выше — слабые удары обнаруживаются чаще.","Higher detects quieter onsets more often.").toUtf8().constData());
    auto *smoothing=obs_properties_add_int_slider(music,"music_smoothing",T("Плавность (%)","Smoothing (%)").toUtf8().constData(),0,100,1);
    obs_property_set_long_description(smoothing,T("Выше — мягче движение в устойчивом ритме и медленнее возврат при реакции на отдельный удар.","Higher gives smoother movement at a steady tempo and a slower return when reacting to individual beats.").toUtf8().constData());
    auto *group=obs_properties_add_group(props,"music_enabled",T("Реакция на музыку","React to music").toUtf8().constData(),OBS_GROUP_CHECKABLE,music);
    obs_property_set_long_description(group,T("Движение всей модели в такт отдельному источнику. Речь и эмоции не меняются.","Moves the entire model to a separate audio source. Speech and emotions are unchanged.").toUtf8().constData());
    struct List{obs_property_t *voice,*music;std::set<std::string> seen;};
    List list{audio,musicSource,{}};
    auto add=[](void *data,obs_source_t *source){
        auto &l=*static_cast<List*>(data);
        if(obs_source_get_output_flags(source)&OBS_SOURCE_AUDIO){
            auto id=obs_source_get_uuid(source);
            if(id&&l.seen.insert(id).second){
                obs_property_list_add_string(l.voice,obs_source_get_name(source),id);
                obs_property_list_add_string(l.music,obs_source_get_name(source),id);
            }
        }
        return true;
    };
    obs_enum_sources(add,&list);
    for(uint32_t i=0;i<MAX_CHANNELS;++i)if(auto *src=obs_get_output_source(i)){add(&list,src);obs_source_release(src);}
    return props;
}
void show(void*p){auto &s=*static_cast<Instance*>(p);if(!s.shown){s.shown=true;++s.engine->visible;}}
void hide(void*p){auto &s=*static_cast<Instance*>(p);if(s.shown){s.shown=false;--s.engine->visible;}}
void destroy(void*p){hide(p);
    auto *s=static_cast<Instance*>(p);
    {std::lock_guard guard(outputs.lock);auto &v=outputs.sources;v.erase(std::remove(v.begin(),v.end(),s->out),v.end());}
    delete s;}
void render(void*p,gs_effect_t*e){static_cast<Instance*>(p)->engine->render(e);}
uint32_t width(void*p){return static_cast<Instance*>(p)->engine->width();}
uint32_t height(void*p){return static_cast<Instance*>(p)->engine->height();}
const char *name(void*){return "OBS-PNG-Mizer";}
void tick(void*p,float dt){static_cast<mizer::Engine*>(p)->tick(dt);}
}
bool obs_module_load(){
    engine=std::make_shared<mizer::Engine>();
    obs_source_info info{};
    info.id="obs_png_mizer";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_SRGB;
    info.get_name=name;info.create=create;info.destroy=destroy;info.show=show;info.hide=hide;
    info.get_properties=properties;info.get_defaults=defaults;info.update=update;
    info.video_tick=[](void *p,float dt){static_cast<Instance*>(p)->engine->tick(dt);};
    info.get_width=width;info.get_height=height;info.video_render=render;
    obs_register_source(&info);obs_add_tick_callback(tick,engine.get());
    blog(LOG_INFO,"[OBS-PNG-Mizer] " MIZER_VERSION " loaded");
    return true;
}
void obs_module_post_load(){
    char *path=obs_module_config_path("");
    if(!path){blog(LOG_ERROR,"[OBS-PNG-Mizer] No configuration directory");return;}
    const QString root=QString::fromUtf8(path);bfree(path);
    auto *parent=static_cast<QMainWindow*>(obs_frontend_get_main_window());
    if(!parent){blog(LOG_WARNING,"[OBS-PNG-Mizer] OBS main window unavailable; editor and dock not initialized");return;}
    mizer::Store store(root);
    const auto language=store.language();
    mizer::configureLanguage(language,QString::fromUtf8(obs_get_locale()));
    store.saveLanguage(language);
    window=new mizer::Window(*engine,std::move(store),parent);
    window->setWindowFlags(Qt::Window|Qt::WindowTitleHint|Qt::WindowSystemMenuHint|Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint);
    // Редактор — обычное независимое окно, кнопки эмоций и IDLE остаются доком OBS.
    auto *emotionPanel=window->createEmotionDock();
    dockRegistered=obs_frontend_add_dock_by_id(dockId,mizer::T("PNG-Mizer: Быстрые действия","PNG-Mizer: Quick actions").toUtf8().constData(),emotionPanel);
    if(!dockRegistered){delete emotionPanel;blog(LOG_WARNING,"[OBS-PNG-Mizer] Emotion dock registration failed");}
    action=static_cast<QAction*>(obs_frontend_add_tools_menu_qaction("OBS-PNG-Mizer"));
    if(action)QObject::connect(action,&QAction::triggered,window.data(),[]{
        if(window){
            if(window->isMinimized())window->setWindowState(window->windowState()&~Qt::WindowMinimized);
            window->show();window->raise();window->activateWindow();
        }
    });
}
void obs_module_unload(){
    if(action)delete action.data();
    if(dockRegistered)obs_frontend_remove_dock(dockId);
    if(window)delete window.data();
    if(engine){obs_remove_tick_callback(tick,engine.get());engine.reset();}
}
const char *obs_module_description(){return "Lightweight PNGTuber renderer for OBS Studio";}

