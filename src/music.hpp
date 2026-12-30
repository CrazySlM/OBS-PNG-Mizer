// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace mizer {
enum class MusicMotion : int { Pulse=0, Sway=1 };
enum class MusicDirection : int { Left=0, Right=1, Alternate=2 };
inline MusicMotion musicMotion(int value){return value==int(MusicMotion::Sway)?MusicMotion::Sway:MusicMotion::Pulse;}
inline MusicDirection musicDirection(int value){
    return value==int(MusicDirection::Left)?MusicDirection::Left:
           value==int(MusicDirection::Right)?MusicDirection::Right:MusicDirection::Alternate;
}
// Settings belong to an OBS source, not a model package.
struct MusicSettings {
    bool enabled=false;
    std::string source;
    int strength=3, sensitivity=50, smoothing=65;
    MusicMotion motion=MusicMotion::Pulse;
    MusicDirection direction=MusicDirection::Alternate;
    int angle=3, pivotX=50, pivotY=100;
};

// Lightweight onset detector: two first channels, two one-pole filters,
// energy in 20 ms windows, adaptive threshold and refractory period.
// Only the audio callback uses/mutates this state while attached.
class BeatDetector {
public:
    void reset(unsigned sampleRate){
        *this=BeatDetector{};
        rate=std::max(8000u,sampleRate);
        window=std::max(1u,rate/50);
        lowAlpha=1.f-std::exp(-6.28318530718f*160.f/rate);
        highAlpha=1.f-std::exp(-6.28318530718f*25.f/rate);
    }
    bool process(const float *left,const float *right,size_t frames,int sensitivity){
        if(!left)return false;
        const float ratio=3.0f-1.2f*std::clamp(sensitivity,0,100)/100.f;
        constexpr float floor=0.000025f;
        bool beat=false;
        for(size_t i=0;i<frames;++i){
            auto sample=[&](float v,int channel){
                if(!std::isfinite(v))v=0;
                v=std::clamp(v,-4.f,4.f);
                low[channel]+=lowAlpha*(v-low[channel]);
                dc[channel]+=highAlpha*(v-dc[channel]);
                const float bass=low[channel]-dc[channel];
                return bass*bass+0.06f*v*v;
            };
            const float a=sample(left[i],0);
            const float b=right?sample(right[i],1):a;
            energy+=(a+b)*0.5f;
            if(++count<window)continue;
            const float e=energy/count;
            count=0;energy=0;
            if(cooldown) --cooldown;
            // Do not retrigger on a sustained loud sound. A fresh rise is
            // needed relative to both the slowly adapting floor and last window.
            if(!cooldown&&e>std::max(floor,baseline*ratio)&&e>previous*1.25f+floor*0.1f){
                beat=true;cooldown=8;
            }
            baseline+=0.085f*(e-baseline);
            previous=e;
        }
        return beat;
    }
private:
    unsigned rate=48000,window=960,count=0,cooldown=0;
    float lowAlpha=0.0207f,highAlpha=0.00327f;
    float low[2]{},dc[2]{},energy=0,baseline=0,previous=0;
};

// Time-based envelope. Zero timestamp means no beat. Sway has a gentler
// attack than scale pulse; both return to rest without an FPS dependency.
inline double musicEnvelope(uint64_t beat,uint64_t now,int smoothing,double attack){
    if(!beat||now<beat)return 0.;
    const double ms=double(now-beat)/1000000.;
    const double release=105.+2.6*std::clamp(smoothing,0,100);
    if(ms>=attack+release)return 0.;
    const double t=ms<attack?ms/attack:1.-(ms-attack)/release;
    return t*t*(3.-2.*t);
}
inline float musicScale(uint64_t beat,uint64_t now,int strength,int smoothing){
    return float(1.+std::clamp(strength,0,15)/100.*musicEnvelope(beat,now,smoothing,22.));
}
// Positive Z rotation moves the top of the model to the viewer's right
// (screen coordinates, default pivot at the bottom centre). Opposite envelopes
// cancel smoothly on rapid alternating beats rather than snapping sides.
struct MusicPivot {float x=0,y=0;};
inline MusicPivot musicPivot(float width,float height,int xPercent,int yPercent){
    return {width*std::clamp(xPercent,0,100)/100.f,height*std::clamp(yPercent,0,100)/100.f};
}
struct SwayBeats {uint64_t left=0,previousLeft=0,right=0,previousRight=0;};
inline float musicSwayAngle(MusicDirection direction,uint64_t beat,uint64_t previous,
                            SwayBeats sides,uint64_t now,int angle,int smoothing){
    const auto env=[&](uint64_t t){return musicEnvelope(t,now,smoothing,60.);};
    const double amplitude=std::clamp(angle,0,15);
    if(direction==MusicDirection::Alternate){
        // A side can retrigger before its previous envelope has fully decayed.
        const double left=std::max(env(sides.left),env(sides.previousLeft));
        const double right=std::max(env(sides.right),env(sides.previousRight));
        return float(amplitude*(right-left));
    }
    const double magnitude=amplitude*std::max(env(beat),env(previous));
    return float(direction==MusicDirection::Left?-magnitude:magnitude);
}
}
