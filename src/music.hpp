// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace mizer {
// Settings belong to an OBS source, not a model package.
struct MusicSettings {
    bool enabled=false;
    std::string source;
    int strength=3, sensitivity=50, smoothing=65;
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

// A beat expands the whole source around its bottom-centre, then settles.
// Time-based rather than FPS-dependent. Zero timestamp means no beat.
inline float musicScale(uint64_t beat,uint64_t now,int strength,int smoothing){
    if(!beat||now<beat||strength<=0)return 1.f;
    const double ms=double(now-beat)/1000000.;
    const double attack=22.,release=105.+2.6*std::clamp(smoothing,0,100);
    if(ms>=attack+release)return 1.f;
    const double t=ms<attack?ms/attack:1.-(ms-attack)/release;
    const double eased=t*t*(3.-2.*t);
    return float(1.+std::clamp(strength,0,15)/100.*eased);
}
}
