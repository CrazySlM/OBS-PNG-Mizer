// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/music.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace mizer;
constexpr double pi=3.141592653589793;
static int detection(unsigned rate,double bpm,bool stereo,bool pulses,bool quiet=false,double frequency=90.,int sensitivity=50){
    BeatDetector d;d.reset(rate);
    const unsigned block=rate/100;
    std::vector<float> l(block),r(block);
    int beats=0;
    for(unsigned n=0;n<1000;++n){
        for(unsigned j=0;j<block;++j){
            double t=double(n*block+j)/rate;
            double phase=std::fmod(t,60./bpm);
            double amp=pulses?(phase<.12?.65*std::exp(-phase*24):0.):.10;
            if(quiet)amp*=.001;
            l[j]=float(amp*std::sin(2*pi*frequency*t));
            r[j]=-l[j]; // opposite polarity stereo must not cancel
        }
        beats+=d.process(l.data(),stereo?r.data():nullptr,block,sensitivity);
    }
    return beats;
}
// Test the same packet/clock interface used by Engine, separately from the
// raw onset detector. Irregular callback spacing and onset jitter exercise the
// lookahead, and missing beats must never turn it into a free-running clock.
static std::vector<uint64_t> clockEvents(RhythmSync &sync,const std::vector<uint64_t> &hits,uint64_t end,unsigned attack=60){
    std::vector<uint64_t> events;
    size_t i=0;
    uint64_t now=1000*musicMs;
    for(unsigned packet=0;now<=end;++packet,now+=(13+packet%12)*musicMs){
        uint64_t onset=0;
        if(i<hits.size()&&hits[i]<=now){onset=hits[i++];}
        const auto start=sync.update(now,onset,onset?.02f:0.f,attack);
        if(start)events.push_back(start);
    }
    assert(i==hits.size());
    return events;
}
static void rhythmTests(){
    for(unsigned attack:{22u,60u})for(unsigned periodMs:{260u,333u,500u,667u,1000u,1200u}){
        RhythmSync sync;
        std::vector<uint64_t> hits;
        for(unsigned i=0;i<20;++i){
            const int jitter=int(i%5)*6-12;
            hits.push_back((1000ULL+i*periodMs+int64_t(jitter)+20)*musicMs);
        }
        const auto events=clockEvents(sync,hits,hits.back()+100*musicMs,attack);
        assert(events.size()==hits.size()); // no duplicate motion on confirmation
        assert(std::abs(sync.estimate().bpm()-60000./periodMs)<3.);
        assert(std::abs(sync.estimate().meanPeakPower-.02f)<.00001f);
        for(size_t i=0;i<hits.size();++i){
            const auto peak=events[i]+attack*musicMs;
            const auto delta=peak>hits[i]?peak-hits[i]:hits[i]-peak;
            if(hits[i]-hits.front()>4500*musicMs)assert(delta<=65*musicMs);
        }
        // The last real beat can seed at most one upcoming event. No further
        // peaks after music stops, regardless of the previous confidence.
        unsigned tails=0;
        for(uint64_t t=hits.back()+120*musicMs;t<hits.back()+5000*musicMs;t+=20*musicMs)
            if(sync.update(t,0,0,attack))++tails;
        assert(tails<=1&&sync.estimate().period==0);
        std::cout<<"rhythm "<<60000./periodMs<<" BPM, attack "<<attack<<" ms: "<<events.size()<<" events\n";
    }
    {
        RhythmSync sync;
        std::vector<uint64_t> hits;
        for(unsigned i=0;i<24;++i)if(i!=12)hits.push_back((1020+i*500)*musicMs);
        const auto events=clockEvents(sync,hits,hits.back()+100*musicMs);
        assert(events.size()==24); // one predicted skipped beat, no double hits
        assert(std::abs(sync.estimate().bpm()-120.)<3.);
    }
    {
        RhythmSync sync;
        std::vector<uint64_t> hits;
        uint64_t t=1020*musicMs;
        for(unsigned i=0;i<12;++i){hits.push_back(t);t+=500*musicMs;}
        for(unsigned i=0;i<22;++i){hits.push_back(t);t+=333*musicMs;}
        const auto events=clockEvents(sync,hits,hits.back()+100*musicMs);
        assert(std::abs(sync.estimate().bpm()-180.)<3.);
        assert(events.size()>=hits.size()-2&&events.size()<=hits.size()+2);
        for(size_t i=1;i<events.size();++i)assert(events[i]>events[i-1]+100*musicMs);
    }
    {
        RhythmSync sync;
        std::vector<uint64_t> hits;
        uint64_t t=1020*musicMs;
        for(unsigned gap:{170u,870u,220u,1140u,190u,710u,310u,1130u,420u,820u,180u,930u,370u,1070u,260u,790u}){
            hits.push_back(t);t+=gap*musicMs;
        }
        const auto events=clockEvents(sync,hits,hits.back()+100*musicMs);
        assert(events.size()==hits.size()&&sync.estimate().period==0);
        sync.reset();assert(sync.estimate().period==0&&sync.update(t,0,0,60)==0);
    }
    // End-to-end synthetic PCM: regular bass transients with stereo polarity,
    // full-rate detector, 10 ms packets, and prediction before the next peak.
    for(unsigned rate:{44100u,48000u})for(double bpm:{90.,120.,180.}){
        BeatDetector d;d.reset(rate);RhythmSync sync;
        const unsigned block=rate/100;
        std::vector<float> l(block),r(block);
        unsigned events=0,actual=0;std::vector<uint64_t> starts,onsets;
        for(unsigned n=0;n<1500;++n){
            for(unsigned j=0;j<block;++j){
                const double t=double(n*block+j)/rate,phase=std::fmod(t,60./bpm);
                const double amp=phase<.12?.65*std::exp(-phase*24):0.;
                l[j]=float(amp*std::sin(2*pi*90.*t));r[j]=-l[j];
            }
            const auto now=(1000ULL+(n+1)*10)*musicMs;
            const bool hit=d.process(l.data(),r.data(),block,50);
            actual+=hit;
            const uint64_t onset=hit?now-d.framesAfterBeat(block)*1000000000ULL/rate:0;
            if(onset)onsets.push_back(onset);
            const auto start=sync.update(now,onset,d.lastPeakPower(),60);
            if(start){++events;starts.push_back(start);}
        }
        assert(std::abs(sync.estimate().bpm()-bpm)<3.);
        for(size_t i=1;i<starts.size();++i)assert(starts[i]>starts[i-1]+100*musicMs);
        assert(std::abs(int(events)-int(actual))<=1);
        // After the detector locks, measure envelope peaks relative to the
        // detected onsets. Old reactive sway peaks at least 60 ms late.
        double meanError=0.;size_t measured=0;
        for(const auto onset:onsets){
            if(onset<6000*musicMs)continue;
            uint64_t best=1000*musicMs;
            for(const auto start:starts){const auto peak=start+60*musicMs;best=std::min(best,peak>onset?peak-onset:onset-peak);}
            meanError+=double(best)/musicMs;++measured;
        }
        assert(measured&&meanError/measured<25.);
        std::cout<<"PCM "<<rate<<" Hz "<<bpm<<" BPM: "<<actual<<" detected, "<<events<<" motion peaks, mean alignment error "<<meanError/measured<<" ms\n";
    }
}
int main(){
    for(unsigned rate:{44100u,48000u}){
      for(double bpm:{90.,120.,180.}){
        const int expected=int(10*bpm/60);
        for(bool stereo:{false,true}){
            const int count=detection(rate,bpm,stereo,true);
            std::cout<<rate<<" Hz "<<bpm<<" BPM stereo="<<stereo<<": "<<count<<" beats\n";
            assert(std::abs(count-expected)<=2);
        }
      }
      assert(detection(rate,120.,false,false)<=1);
      assert(detection(rate,120.,false,false,false,30.,100)<=1);
      assert(detection(rate,120.,true,true,true)==0);
    }
    constexpr uint64_t stamp=1000000000;
    assert(musicScale(0,stamp,3,65)==1.f);
    assert(musicScale(stamp,stamp-1,3,65)==1.f);
    assert(musicScale(stamp,stamp+22000000,0,65)==1.f);
    assert(std::abs(musicScale(stamp,stamp+22000000,3,65)-1.03f)<.00001f);
    assert(musicScale(stamp,stamp+10000000,3,65)>1.f);
    assert(musicScale(stamp,stamp+100000000,3,65)<1.03f);
    assert(musicScale(stamp,stamp+100000000,3,100)>musicScale(stamp,stamp+100000000,3,0));
    assert(musicScale(stamp,stamp+500000000,15,100)==1.f);
    assert(musicScale(stamp,stamp+22000000,100,100)<=1.15001f);
    constexpr uint64_t ms=1000000ULL;
    using D=MusicDirection;
    const MusicSettings defaults;
    assert(defaults.motion==MusicMotion::Pulse&&defaults.direction==D::Alternate&&defaults.angle==3&&defaults.pivotX==50&&defaults.pivotY==100);
    assert(musicMotion(-9)==MusicMotion::Pulse&&musicDirection(99)==D::Alternate);
    const auto bottom=musicPivot(512,1024,50,100),centre=musicPivot(512,1024,50,50);
    assert(bottom.x==256.f&&bottom.y==1024.f&&centre.x==256.f&&centre.y==512.f);
    const auto clamped=musicPivot(512,1024,-10,120);
    assert(clamped.x==0.f&&clamped.y==1024.f);
    const auto neck=musicPivot(512,1024,40,25);
    assert(std::abs(neck.x-204.8f)<.001f&&neck.y==256.f);
    assert(musicSwayAngle(D::Left,stamp,0,{},stamp+60*ms,5,65)==-5.f);
    assert(musicSwayAngle(D::Right,stamp,0,{},stamp+60*ms,5,65)==5.f);
    assert(musicSwayAngle(D::Alternate,stamp,0,{stamp,0,0,0},stamp+60*ms,5,65)==-5.f);
    assert(musicSwayAngle(D::Alternate,stamp,0,{0,0,stamp,0},stamp+60*ms,5,65)==5.f);
    assert(musicSwayAngle(D::Left,stamp,0,{},stamp+60*ms,0,65)==0.f);
    assert(musicSwayAngle(D::Right,stamp,0,{},stamp+60*ms,99,65)==15.f);
    assert(musicSwayAngle(D::Left,stamp,0,{},stamp+450*ms,15,100)==0.f);
    assert(musicSwayAngle(D::Left,0,0,{},stamp,15,100)==0.f);

    // Independent envelopes must not jump at either a new opposite beat
    // or a fast same-side retrigger with the old envelope still active.
    const uint64_t second=stamp+160*ms,third=second+160*ms;
    SwayBeats sides{stamp,0,0,0};
    const auto leftBefore=musicSwayAngle(D::Alternate,stamp,0,sides,second,15,100);
    sides.right=second;
    assert(std::abs(musicSwayAngle(D::Alternate,second,stamp,sides,second,15,100)-leftBefore)<.00001f);
    assert(musicSwayAngle(D::Alternate,second,stamp,sides,second+60*ms,15,100)>0.f);
    const auto rightBefore=musicSwayAngle(D::Alternate,second,stamp,sides,third,15,100);
    sides.previousLeft=stamp;sides.left=third;
    assert(std::abs(musicSwayAngle(D::Alternate,third,second,sides,third,15,100)-rightBefore)<.00001f);
    assert(musicSwayAngle(D::Alternate,third,second,sides,third+60*ms,15,100)<0.f);
    for(uint64_t t=third;t<third+500*ms;t+=ms)
        assert(std::abs(musicSwayAngle(D::Alternate,third,second,sides,t,15,100))<=15.00001f);
    rhythmTests();
    std::cout<<"music tests passed\n";
}
