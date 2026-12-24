// SPDX-License-Identifier: GPL-2.0-or-later
#include "state.hpp"
namespace mizer {
// Метки наследуются по значению dB, а не по индексу (индексы меняются при вставке).
static const Level *at(const std::vector<Level> &v,int db){
    const auto it=std::find_if(v.begin(),v.end(),[&](const auto &l){return l.db==db;});
    return it==v.end()?nullptr:&*it;
}
void syncMarkers(const Model &m,Submodel &sub){
    if(!sub.inheritMarkers)return;
    std::vector<Level> result;
    for(const auto &l:m.levels){
        if(const auto *own=at(sub.levels,l.db))result.push_back(*own);
        else {Level empty;empty.db=l.db;result.push_back(std::move(empty));}
    }
    sub.levels=std::move(result);
}
VoiceProfile resolveProfile(const Model &m,const std::string &id){
    const auto it=std::find_if(m.submodels.begin(),m.submodels.end(),[&](const auto &s){return s.id==id;});
    if(it==m.submodels.end())return m;
    const auto &s=*it;
    VoiceProfile p=s;
    if(s.inheritVoice){p.smooth=m.smooth;p.release=m.release;p.hysteresis=m.hysteresis;}
    if(s.inheritBreath){p.effects.breath=m.effects.breath;p.effects.breathPercent=m.effects.breathPercent;p.effects.breathPeriod=m.effects.breathPeriod;p.effects.breathMode=m.effects.breathMode;}
    if(s.inheritShake){p.effects.shake=m.effects.shake;p.effects.shakePixels=m.effects.shakePixels;p.effects.shakeHz=m.effects.shakeHz;p.effects.shakeMode=m.effects.shakeMode;}
    if(s.inheritMarkers){p.levels=m.levels;for(auto &l:p.levels){int db=l.db;l=Level{};l.db=db;if(auto *own=at(s.levels,db))l=*own;}}
    for(auto &l:p.levels){
        const auto *parent=at(m.levels,l.db);
        if(!parent){for(const auto &candidate:m.levels)if(candidate.db<=l.db)parent=&candidate;}
        if(l.image.empty())l.image=!s.defaultImage.empty()?s.defaultImage:parent?parent->image:std::string{};
        // Не возвращаем обычное лицо при моргании мигрированной статической эмоции.
        if(!l.ownIdle&&s.defaultImage.empty()&&parent)l.idle=parent->idle;
    }
    return p;
}
std::vector<std::string> imageFiles(const Model &m){
    std::vector<std::string> result;
    auto add=[&](const std::string &f){if(!f.empty())result.push_back(f);};
    auto scan=[&](const VoiceProfile &p){for(const auto &l:p.levels){add(l.image);for(const auto &i:l.idle)add(i.image);}};
    scan(m);for(const auto &s:m.submodels){scan(s);add(s.defaultImage);}
    std::sort(result.begin(),result.end());result.erase(std::unique(result.begin(),result.end()),result.end());return result;
}
void Selection::toggle(const std::string &id){selected=active()==id?std::string{}:id;held.clear();}
void Selection::hold(const std::string &id,bool pressed){
    auto it=std::find(held.begin(),held.end(),id);
    if(pressed){if(it==held.end())held.push_back(id);}
    else if(it!=held.end())held.erase(it);
}
void Selection::validate(const Model &m){
    auto missing=[&](const std::string &id){return !id.empty()&&std::none_of(m.submodels.begin(),m.submodels.end(),[&](const auto &s){return s.id==id;});};
    if(missing(selected))selected.clear();
    held.erase(std::remove_if(held.begin(),held.end(),missing),held.end());
}
double State::interval(const Idle &i) {
    return std::uniform_real_distribution<double>(i.minSeconds, i.maxSeconds)(rng);
}
void State::enter(const VoiceProfile &m, size_t level) {
    active = level; idleIndex = -1; idleLeft = 0; lowerFor = 0;
    timers.clear();
    for (const auto &i : m.levels[level].idle) timers.push_back(interval(i));
}
void State::reset(const VoiceProfile &m) {
    filtered = -60; clock = 0;
    enter(m, 0);
}
Frame State::step(const VoiceProfile &m, double db, double dt) {
    dt = std::clamp(dt, 0., .2);
    db = std::clamp(std::isfinite(db) ? db : -60., -60., 0.);
    // Быстрый подъём, сглаженный спад и задержка предотвращают дребезг.
    filtered = db >= filtered || m.smooth <= 0 ? db :
        filtered + (db - filtered) * (1 - std::exp(-dt / m.smooth));
    size_t target = 0;
    for (size_t j = 1; j < m.levels.size(); ++j)
        if (filtered >= m.levels[j].db) target = j;
    const size_t previous = active;
    if (target > active) enter(m, target);
    else if (target < active && (filtered <= m.levels[active].db - m.hysteresis || db <= -60.)) {
        lowerFor += dt;
        if (lowerFor >= m.release) enter(m, target);
    } else lowerFor = 0;
    const auto &level = m.levels[active];
    // Таймеры уровня идут параллельно. Просроченные ждут завершения текущего IDLE.
    for (size_t j=0; j<timers.size(); ++j)
        if (active == previous && level.idle[j].enabled && int(j)!=idleIndex) timers[j] -= dt;
    if (idleIndex >= 0 && (idleLeft -= dt) <= 0) {
        timers[size_t(idleIndex)] = interval(level.idle[size_t(idleIndex)]);
        idleIndex = -1;
    }
    if (idleIndex < 0) {
        for (size_t j=0; j<timers.size(); ++j) {
            const auto &i=level.idle[j];
            if (i.enabled && !i.image.empty() && timers[j]<=0) {
                idleIndex=int(j); idleLeft=i.duration; break;
            }
        }
    }
    Frame f;
    f.level=active; f.db=filtered;
    f.image=idleIndex>=0 ? level.idle[size_t(idleIndex)].image : level.image;
    if (f.image.empty()) f.image=m.levels.front().image;
    clock += dt;
    const auto &e=m.effects;
    constexpr double tau=6.283185307179586;
    auto gainFor=[&](int mode){
        return mode==0 ? 1. : mode==1 ? (active>0?1.:0.) :
            (active>0?std::clamp((filtered+60)/60,0.,1.):0.);
    };
    if(e.breath) f.scale=1+e.breathPercent*.01*gainFor(e.breathMode)*(.5-.5*std::cos(clock*tau/e.breathPeriod));
    if(e.shake) {
        double gain=gainFor(e.shakeMode);
        f.dx=e.shakePixels*gain*std::sin(clock*tau*e.shakeHz);
        f.dy=e.shakePixels*gain*std::sin(clock*tau*e.shakeHz*.73);
    }
    return f;
}
}
