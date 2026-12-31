// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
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

// Two first channels, three weighted frequency bands and adaptive onsets.
// Keep the old mixed-energy detector for immediate reaction when no main
// tempo is known. Each grid band has its own cooldown: a hi-hat cannot
// block a bass drum arriving shortly afterwards.
class BeatDetector {
public:
    void reset(unsigned sampleRate){
        *this=BeatDetector{};
        rate=std::max(8000u,sampleRate);
        window=std::max(1u,rate/50);
        const auto alpha=[&](float hz){return 1.f-std::exp(-6.28318530718f*hz/rate);};
        lowAlpha=alpha(160.f);highAlpha=alpha(25.f);midAlpha=alpha(1300.f);
    }
    bool process(const float *left,const float *right,size_t frames,int sensitivity){
        peakPower=gridPower=0;beatFrame=gridFrame=0;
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
                mid[channel]+=midAlpha*(v-mid[channel]);
                const float bass=low[channel]-dc[channel],middle=mid[channel]-low[channel],treble=v-mid[channel];
                return std::array<float,4>{bass*bass,middle*middle,treble*treble,bass*bass+0.06f*v*v};
            };
            const auto a=sample(left[i],0),b=right?sample(right[i],1):a;
            for(size_t band=0;band<4;++band)energy[band]+=(a[band]+b[band])*.5f;
            if(++count<window)continue;
            const float e=energy[3]/count;
            if(cooldown)--cooldown;
            if(!cooldown&&e>std::max(floor,baseline*ratio)&&e>previous*1.25f+floor*0.1f){
                beat=true;cooldown=8;peakPower=e;beatFrame=i+1;
            }
            baseline+=0.085f*(e-baseline);previous=e;
            // Weight transient amplitude, not raw loudness. Bass is the
            // strongest cue, midrange supports snares, treble is a weak cue.
            constexpr float weights[]{1.f,.32f,.09f};
            float salience=0;
            for(size_t band=0;band<3;++band){
                const float value=energy[band]/count;
                if(bandCooldown[band])--bandCooldown[band];
                if(!bandCooldown[band]&&value>std::max(floor,bandBaseline[band]*ratio)&&value>bandPrevious[band]*1.3f+floor*.1f){
                    salience+=weights[band]*std::sqrt(value);
                    bandCooldown[band]=4;
                }
                bandBaseline[band]+=.085f*(value-bandBaseline[band]);bandPrevious[band]=value;
            }
            if(salience>gridPower){gridPower=salience;gridFrame=i+1;}
            count=0;energy={};
        }
        return beat;
    }
    float lastPeakPower()const{return peakPower;}
    float gridPeakPower()const{return gridPower;}
    size_t framesAfterBeat(size_t frames)const{return beatFrame?frames-beatFrame:0;}
    size_t framesAfterGridBeat(size_t frames)const{return gridFrame?frames-gridFrame:0;}
private:
    unsigned rate=48000,window=960,count=0,cooldown=0;
    float lowAlpha=.0207f,highAlpha=.00327f,midAlpha=.1565f;
    float low[2]{},dc[2]{},mid[2]{},baseline=0,previous=0;
    std::array<float,4> energy{};
    float bandBaseline[3]{},bandPrevious[3]{};
    unsigned bandCooldown[3]{};
    float peakPower=0,gridPower=0;
    size_t beatFrame=0,gridFrame=0;
};

inline constexpr uint64_t musicMs=1000000ULL;
inline constexpr unsigned musicAttackMs(MusicMotion motion){return motion==MusicMotion::Sway?60u:22u;}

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
    return float(1.+std::clamp(strength,0,15)/100.*musicEnvelope(beat,now,smoothing,musicAttackMs(MusicMotion::Pulse)));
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
    const auto env=[&](uint64_t t){return musicEnvelope(t,now,smoothing,musicAttackMs(MusicMotion::Sway));};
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
