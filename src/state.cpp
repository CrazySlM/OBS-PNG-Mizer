// SPDX-License-Identifier: GPL-2.0-or-later
#include "state.hpp"
namespace mizer {
double State::interval(const Idle &i) {
    return std::uniform_real_distribution<double>(i.minSeconds, i.maxSeconds)(rng);
}
void State::enter(const Model &m, size_t level) {
    active = level; idleIndex = -1; idleLeft = 0; lowerFor = 0;
    timers.clear();
    for (const auto &i : m.levels[level].idle) timers.push_back(interval(i));
}
void State::reset(const Model &m) {
    filtered = -60; clock = 0; clearEmotion();
    enter(m, 0);
}
void State::clearEmotion(){
    emotion.clear(); emotionLeft=0;
}
void State::trigger(const Model &m,const std::string &id){
    auto it=std::find_if(m.emotions.begin(),m.emotions.end(),[&](const auto &e){return e.id==id;});
    if(it==m.emotions.end()||it->image.empty())return;
    if(emotion==id && it->duration==0){clearEmotion();return;}
    emotion=id; emotionLeft=it->duration;
}
Frame State::step(const Model &m, double db, double dt) {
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
    // Эмоция перекрывает PNG голоса, но автомат продолжает следить за микрофоном.
    if(!emotion.empty()){
        auto it=std::find_if(m.emotions.begin(),m.emotions.end(),[&](const auto &e){return e.id==emotion;});
        if(it==m.emotions.end())clearEmotion();
        else if(it->duration>0 && (emotionLeft-=dt)<=0)clearEmotion();
        else {f.image=it->image;f.emotionId=emotion;}
    }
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
