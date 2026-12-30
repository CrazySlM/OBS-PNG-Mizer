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
        peakPower=0;beatFrame=0;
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
                beat=true;cooldown=8;peakPower=e;beatFrame=i+1;
            }
            baseline+=0.085f*(e-baseline);
            previous=e;
        }
        return beat;
    }
    float lastPeakPower()const{return peakPower;}
    // Number of samples after the detected onset, for packet timestamp correction.
    size_t framesAfterBeat(size_t frames)const{return beatFrame?frames-beatFrame:0;}
private:
    unsigned rate=48000,window=960,count=0,cooldown=0;
    float lowAlpha=0.0207f,highAlpha=0.00327f;
    float low[2]{},dc[2]{},energy=0,baseline=0,previous=0;
    float peakPower=0;
    size_t beatFrame=0;
};

inline constexpr uint64_t musicMs=1000000ULL;
inline constexpr unsigned musicAttackMs(MusicMotion motion){return motion==MusicMotion::Sway?60u:22u;}
struct RhythmEstimate {
    uint64_t period=0; // ns, zero until the rolling window agrees on a tempo
    float meanPeakPower=0;
    double bpm()const{return period?60000000000./double(period):0.;}
};

// Audio-thread-only clock. Store just five seconds of onset times and energies,
// not audio buffers. Candidates are actual intervals; a skipped beat may be
// twice the period, but cannot establish a faster tempo on its own.
class RhythmSync {
public:
    void reset(){*this=RhythmSync{};}
    RhythmEstimate estimate()const{return stats;}

    // Return a motion-envelope start, or zero. One prediction is allowed per
    // confirmed onset. No free-running metronome during silence or lost audio.
    uint64_t update(uint64_t now,uint64_t onset,float power,unsigned attackMs){
        if(onset&&onset<=now&&(!size||onset>hits[size-1].time)){
            const bool confirmedPrediction=lastPredictedPeak&&distance(onset,lastPredictedPeak)<=
                std::clamp(lastPredictedPeriod/5,70*musicMs,120*musicMs);
            if(size&&onset-hits[size-1].time>2500*musicMs){size=0;stats={};}
            observe(onset,power);
            // An extremely weak outlier can still react immediately, but should
            // not seed anticipatory motion on its own.
            pendingPeak=stats.period&&power>=stats.meanPeakPower*.10f?onset+stats.period:0;
            if(!confirmedPrediction&&(!lastStart||now>lastStart+100*musicMs)){
                lastPredictedPeak=0;lastStart=now;
                return now;
            }
        }
        if(size&&now>hits[size-1].time+std::max(1500*musicMs,stats.period*2)){
            size=0;stats={};pendingPeak=0;lastPredictedPeak=0;
        }
        if(!pendingPeak)return 0;
        const uint64_t attack=std::min(attackMs,100u)*musicMs;
        const auto start=pendingPeak-attack;
        // Publish a start at most 20 ms early so the rendering clock can reach
        // the intended peak independently of packet/frame cadence. Never
        // backdate an envelope, which would produce a visible position jump.
        if(now+20*musicMs<start)return 0;
        const auto peak=pendingPeak;pendingPeak=0;
        if(now>peak|| (lastStart&&start<=lastStart+100*musicMs))return 0;
        lastPredictedPeak=peak;lastPredictedPeriod=stats.period;
        lastStart=std::max(now,start);
        return lastStart;
    }
private:
    struct Hit{uint64_t time=0;float power=0;};
    std::array<Hit,34> hits{};
    size_t size=0;
    RhythmEstimate stats{};
    uint64_t pendingPeak=0,lastPredictedPeak=0,lastPredictedPeriod=0,lastStart=0;
    static uint64_t distance(uint64_t a,uint64_t b){return a>b?a-b:b-a;}
    void observe(uint64_t onset,float power){
        size_t drop=0;
        while(drop<size&&onset-hits[drop].time>5000*musicMs)++drop;
        if(size-drop==hits.size())++drop;
        if(drop){for(size_t i=drop;i<size;++i)hits[i-drop]=hits[i];size-=drop;}
        hits[size++]={onset,std::isfinite(power)?std::max(0.f,power):0.f};
        stats={};
        double mean=0;for(size_t i=0;i<size;++i)mean+=hits[i].power;
        stats.meanPeakPower=float(mean/size);
        if(size<4||onset-hits[0].time<3000*musicMs)return;
        // Supported tempo range: 48–240 BPM. Robust arithmetic mean of
        // matched intervals, with stricter evidence in the latest three gaps.
        double best=-1.;
        for(size_t c=1;c<size;++c){
            const auto candidate=hits[c].time-hits[c-1].time;
            if(candidate<250*musicMs||candidate>1250*musicMs)continue;
            const auto tolerance=std::clamp(candidate/8,45*musicMs,100*musicMs);
            size_t matched=0,direct=0,recent=0,weight=0;
            double sum=0.,error=0.;bool newest=false;
            for(size_t i=1;i<size;++i){
                const auto gap=hits[i].time-hits[i-1].time;
                const unsigned multiple=gap>candidate+candidate/2?2u:1u;
                const auto delta=distance(gap,candidate*multiple);
                if(delta>tolerance*multiple)continue;
                ++matched;if(multiple==1)++direct;
                if(i+3>=size)++recent;
                if(i+1==size)newest=true;
                const unsigned w=multiple==1?2u:1u;
                sum+=double(gap)/multiple*w;weight+=w;
                error+=double(delta)/double(tolerance*multiple);
            }
            if(direct<3||matched*4<(size-1)*3||recent<2||!newest)continue;
            const double score=2.*matched+direct-error/std::max<size_t>(1,matched);
            if(score>best){best=score;stats.period=std::clamp(uint64_t(sum/weight+.5),250*musicMs,1250*musicMs);}
        }
    }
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
