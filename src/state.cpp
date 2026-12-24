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
int moveMarker(Model &m,Submodel *sub,size_t index,int db){
    auto &levels=sub?sub->levels:m.levels;
    if(index==0||index>=levels.size()||db< -59||db>0)return -1;
    if(levels[index].db==db)return int(index);
    if(at(levels,db))return -1;
    if(sub)sub->inheritMarkers=false; // Первое изменение создаёт свой набор меток.
    const int previous=levels[index].db;
    // Перемещаем весь Level, включая PNG и таймеры. Ничего не меняем у соседей.
    levels[index].db=db;
    std::sort(levels.begin(),levels.end(),[](const Level &a,const Level &b){return a.db<b.db;});
    if(!sub)for(auto &child:m.submodels)if(child.inheritMarkers){
        for(auto &l:child.levels)if(l.db==previous)l.db=db;
        syncMarkers(m,child);
    }
    return int(std::find_if(levels.begin(),levels.end(),[db](const Level &l){return l.db==db;})-levels.begin());
}
VoiceProfile resolveProfile(const Model &m,const std::string &id){
    const auto it=std::find_if(m.submodels.begin(),m.submodels.end(),[&](const auto &s){return s.id==id;});
    if(it==m.submodels.end())return m;
    const auto &s=*it;
    VoiceProfile p=s;
    if(!(s.overrides&Smooth))p.smooth=m.smooth;
    if(!(s.overrides&Release))p.release=m.release;
    if(!(s.overrides&Hysteresis))p.hysteresis=m.hysteresis;
    if(!(s.overrides&Breath))p.effects.breath=m.effects.breath;
    if(!(s.overrides&BreathPercent))p.effects.breathPercent=m.effects.breathPercent;
    if(!(s.overrides&BreathPeriod))p.effects.breathPeriod=m.effects.breathPeriod;
    if(!(s.overrides&BreathMode))p.effects.breathMode=m.effects.breathMode;
    if(!(s.overrides&Shake))p.effects.shake=m.effects.shake;
    if(!(s.overrides&ShakePixels))p.effects.shakePixels=m.effects.shakePixels;
    if(!(s.overrides&ShakeHz))p.effects.shakeHz=m.effects.shakeHz;
    if(!(s.overrides&ShakeMode))p.effects.shakeMode=m.effects.shakeMode;
    if(s.inheritMarkers){p.levels=m.levels;for(auto &l:p.levels){int db=l.db;l=Level{};l.db=db;if(auto *own=at(s.levels,db))l=*own;}}
    for(auto &l:p.levels){
        const auto *parent=at(m.levels,l.db);
        if(!parent){for(const auto &candidate:m.levels)if(candidate.db<=l.db)parent=&candidate;}
        if(l.image.empty())l.image=!s.defaultImage.empty()?s.defaultImage:parent?parent->image:std::string{};
        // Не возвращаем обычное лицо при моргании мигрированной статической эмоции.
        if(!l.ownIdle&&s.defaultImage.empty()&&parent){
            l.idle=parent->idle;l.randomIdle=parent->randomIdle;l.groupMin=parent->groupMin;l.groupMax=parent->groupMax;
        }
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
double State::interval(double min,double max) {
    return min==max?min:std::uniform_real_distribution<double>(min,max)(rng);
}
bool State::roll(int chance){
    // 0 и 100 не требуют работы генератора. Промежуточные шансы проверяются только по таймеру.
    return chance>=100||(chance>0&&std::uniform_int_distribution<int>(1,100)(rng)<=chance);
}
void State::enter(const VoiceProfile &m, size_t level) {
    active = level; idleIndex = -1; idleLeft = 0; lowerFor = 0;
    timers.clear();candidates.clear();groupLeft=0;
    const auto &l=m.levels[level];
    if(l.randomIdle){
        for(size_t j=0;j<l.idle.size();++j){
            const auto &i=l.idle[j];if(i.enabled&&!i.image.empty()&&i.chance>0)candidates.push_back(j);
        }
        if(!candidates.empty())groupLeft=interval(l.groupMin,l.groupMax);
    }else{
        for(const auto &i:l.idle)timers.push_back(i.enabled&&!i.image.empty()&&i.chance>0?interval(i.minSeconds,i.maxSeconds):0);
    }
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
    if(level.randomIdle){
        // Общий таймер: O(1) на тик, случайный выбор только по истечении интервала.
        // Новый интервал отсчитываем после показа или неудачного броска.
        if(idleIndex>=0){
            if((idleLeft-=dt)<=0){idleIndex=-1;groupLeft=interval(level.groupMin,level.groupMax);}
        }else if(active==previous&&!candidates.empty()&&(groupLeft-=dt)<=0){
            const auto j=candidates.size()==1?candidates.front():candidates[std::uniform_int_distribution<size_t>(0,candidates.size()-1)(rng)];
            const auto &i=level.idle[j];
            if(roll(i.chance)){idleIndex=int(j);idleLeft=i.duration;}
            else groupLeft=interval(level.groupMin,level.groupMax);
        }
    }else{
        // Независимые таймеры идут параллельно. Просроченные ждут конца текущего IDLE.
        for (size_t j=0; j<timers.size(); ++j)
            if (active == previous && level.idle[j].enabled && level.idle[j].chance>0 && int(j)!=idleIndex) timers[j] -= dt;
        if (idleIndex >= 0 && (idleLeft -= dt) <= 0) {
            const auto &i=level.idle[size_t(idleIndex)];
            timers[size_t(idleIndex)] = interval(i.minSeconds,i.maxSeconds);
            idleIndex = -1;
        }
        if (idleIndex < 0) {
            for (size_t j=0; j<timers.size(); ++j) {
                const auto &i=level.idle[j];
                if (i.enabled && i.chance>0 && !i.image.empty() && timers[j]<=0) {
                    if(roll(i.chance)){idleIndex=int(j);idleLeft=i.duration;break;}
                    timers[j]=interval(i.minSeconds,i.maxSeconds);
                }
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
