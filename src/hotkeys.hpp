// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "engine.hpp"
#include <obs-frontend-api.h>
#include <memory>
#include <map>
namespace mizer {
// OBS сам отображает и сохраняет сочетания клавиш в профиле.
// UUID модели и эмоции остаются стабильными при переименовании.
class Hotkeys {
public:
    explicit Hotkeys(Engine &engine);
    ~Hotkeys();
    void sync(const std::vector<Model>& models);
private:
    struct Binding {
        Engine *engine=nullptr;
        std::string modelId, emotionId, name, description;
        bool hold=false,layer=false;
        obs_hotkey_id key=OBS_INVALID_HOTKEY_ID;
    };
    static void pressed(void*,obs_hotkey_id,obs_hotkey_t*,bool);
    static void frontendEvent(enum obs_frontend_event,void*);
    static void load(Binding&);
    void add(std::string name, std::string desc,std::string modelId,std::string emotionId,bool hold=false,bool layer=false);
    Engine &engine;
    std::map<std::string,std::unique_ptr<Binding>> bindings;
};
}
