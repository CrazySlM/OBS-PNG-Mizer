// SPDX-License-Identifier: GPL-2.0-or-later
#include "engine.hpp"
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
struct Instance {
    std::shared_ptr<mizer::Engine> engine;
    bool shown=false;
};
void *create(obs_data_t*,obs_source_t*) { return new Instance{engine}; }
void show(void*p){auto &s=*static_cast<Instance*>(p);if(!s.shown){s.shown=true;++s.engine->visible;}}
void hide(void*p){auto &s=*static_cast<Instance*>(p);if(s.shown){s.shown=false;--s.engine->visible;}}
void destroy(void*p){hide(p);delete static_cast<Instance*>(p);}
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
    info.get_width=width;info.get_height=height;info.video_render=render;
    obs_register_source(&info);obs_add_tick_callback(tick,engine.get());
    blog(LOG_INFO,"[OBS-PNG-Mizer] 1.2.0 loaded");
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
