// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "state.hpp"
namespace mizer {
// Operate on a copy. The visitor can remap an asset or clear a missing reference.
template<class Visit> void rewriteAssets(Model &m,Visit visit){
    auto prune=[](auto &list,auto drop){
        list.erase(std::remove_if(list.begin(),list.end(),drop),list.end());
    };
    auto media=[&](auto &entry){
        auto &clip=entry.animation;
        const bool animated=!clip.empty();
        prune(clip,[&](AnimationFrame &f){
            if(!visit(f.image))return true;
            prune(f.objects,[&](Overlay &o){return !visit(o.image);});
            return false;
        });
        if(animated)entry.image=clip.empty()?std::string{}:clip.front().image;
        else if(!entry.image.empty()&&!visit(entry.image))entry.image.clear();
        return entry.image.empty();
    };
    auto profile=[&](VoiceProfile &p){
        for(auto &l:p.levels){
            media(l);
            prune(l.variations,[&](auto &f){return !visit(f);});
            if(l.image.empty()&&!l.variations.empty()){
                l.image=l.variations.front();l.variations.erase(l.variations.begin());
            }
            prune(l.idle,media);
        }
    };
    profile(m);
    for(auto &s:m.submodels){
        profile(s);
        if(!s.defaultImage.empty()&&!visit(s.defaultImage))s.defaultImage.clear();
    }
    std::set<std::string> removed;
    prune(m.layers,[&](Layer &l){
        prune(l.events,media);
        if(!media(l)||!l.events.empty())return false;
        removed.insert(l.id);return true;
    });
    for(auto &l:m.layers){
        if(removed.count(l.parent))l.parent.clear();
        for(auto &id:removed)l.anchors.erase(id);
    }
    for(auto &p:m.looks)for(auto &id:removed)p.second.erase(id);
}
}
