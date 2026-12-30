// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "engine.hpp"
#include <memory>
namespace mizer {
struct Output {
    std::shared_ptr<Engine> player=std::make_shared<Engine>();
    std::string uuid,model,audio;
    QString name;
    bool pending=true;
    MusicSettings music;
};
struct Target {
    std::shared_ptr<Engine> player;
    std::string uuid,model,audio;
    QString name;
    MusicSettings music;
};
// Source callbacks never access Qt widgets. Snapshot under lock and call OBS after unlocking.
struct Outputs {
    std::mutex lock;
    std::vector<std::shared_ptr<Output>> sources;
    std::vector<std::pair<std::string,std::string>> library;
    std::string selected,legacyModel,legacyAudio;
    std::vector<Target> snapshot(bool targeted=false,bool pendingOnly=false){
        std::vector<Target> result;
        std::lock_guard guard(lock);
        for(auto &s:sources){
            if(targeted&&!selected.empty()&&selected!=s->uuid)continue;
            if(pendingOnly&&!s->pending)continue;
            if(pendingOnly)s->pending=false;
            result.push_back({s->player,s->uuid,s->model,s->audio,s->name,s->music});
        }
        return result;
    }
};
inline Outputs outputs;
}
