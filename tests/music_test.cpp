// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/rhythm.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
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
// A complete timestamped simulation, including random input jitter, packet
// cadence and rendered phase continuity. No actual music is required.
struct GridHit {unsigned time;float power;};
static double phaseError(const MainRhythm &g,uint64_t t){
    const double phase=g.frame().phaseAt(t);
    return std::abs(phase-std::round(phase))*60000./g.bpm();
}
static void simulate(MainRhythm &g,const std::vector<GridHit>&hits,unsigned endMs){
    size_t i=0;
    for(unsigned t=1000;t<=endMs;t+=10){
        const uint64_t now=t*musicMs;
        const auto old=g.frame();
        uint64_t onset=0;float power=0;
        if(i<hits.size()&&hits[i].time<=t){onset=hits[i].time*musicMs;power=hits[i++].power;}
        g.update(now,onset,power);
        const auto f=g.frame();
        if(old.locked&&f.locked)assert(std::abs(f.phase-old.phaseAt(now))<.000001);
        for(auto direction:{MusicDirection::Left,MusicDirection::Right,MusicDirection::Alternate}){
            const auto v=gridWave(f,now,direction,65);
            assert(std::isfinite(v)&&std::abs(v)<=1.00001f);
        }
    }
    assert(i==hits.size());
}
static void rhythmTests(){
    for(unsigned period:{260u,333u,500u,667u,1000u,1200u}){
        MainRhythm g;std::vector<GridHit> hits;
        for(unsigned i=0;i<30;++i)hits.push_back({unsigned(1040+i*period+int(i%5)*6-12),.5f});
        const unsigned end=hits.back().time+100;
        simulate(g,hits,end);
        std::cout<<"grid expected "<<60000./period<<" BPM, measured "<<g.bpm()<<", short score "<<g.shortFit().score<<", long score "<<g.longFit().score<<" phase error "<<phaseError(g,hits.back().time*musicMs)<<" ms\n";
        assert(std::abs(g.bpm()-60000./period)<4.);
        assert(phaseError(g,hits.back().time*musicMs)<65.);
        for(unsigned t=end+10;t<=end+4000;t+=10)g.update(t*musicMs,0,0);
        assert(!g.frame().locked&&g.frame().blendAt((end+4000)*musicMs)==0.f);
    }
    {
        MainRhythm g;std::vector<GridHit> hits;
        // Four subdivisions, all picked up by the detector, but the kick
        // dominates. Offbeats cannot trigger an extra animation under lock.
        for(unsigned i=0;i<42;++i){const unsigned t=1040+i*500;
            if(i!=24&&i!=25)hits.push_back({t,.65f});
            hits.push_back({t+125,.07f});hits.push_back({t+250,.24f});hits.push_back({t+375,.08f});
        }
        simulate(g,hits,hits.back().time+20);
        std::cout<<"subdivisions: "<<g.bpm()<<" BPM score "<<g.shortFit().score<<"\n";
        assert(std::abs(g.bpm()-120.)<3.);
        assert(phaseError(g,(1040+41*500)*musicMs)<65.);
    }
    {
        // Long-term lock survives a loud 1.5 s double-time drum fill, then
        // resumes the same 120 BPM without introducing additional cycles.
        MainRhythm g;unsigned t=1000;bool preserved=true;
        for(;t<=22500;t+=10){
            const bool main=(t-1000)%500==0;
            const bool fill=t>=16000&&t<17500&&(t-1000)%250==0;
            g.update(t*musicMs,(main||fill)?t*musicMs:0,main?.6f:fill?.6f:0.f);
            if(t>=15000&&t<=21000)preserved=preserved&&g.frame().locked&&std::abs(g.bpm()-120.)<5.;
        }
        assert(preserved);
        std::cout<<"drum fill: main tempo retained\\n";
    }
    {
        MainRhythm g;std::vector<GridHit> hits;
        unsigned t=1040;
        for(unsigned i=0;i<28;++i){hits.push_back({t,.5f});t+=500;}
        for(unsigned i=0;i<30;++i){hits.push_back({t,.5f});t+=333;}
        simulate(g,hits,hits.back().time+100);
        std::cout<<"tempo change: "<<g.bpm()<<" BPM\n";
        assert(std::abs(g.bpm()-180.)<4.);
    }
    {
        // A genuine sustained double-time change must still be possible.
        MainRhythm g;std::vector<GridHit> hits;unsigned t=1040;
        for(unsigned i=0;i<32;++i){hits.push_back({t,.55f});t+=500;}
        for(unsigned i=0;i<44;++i){hits.push_back({t,.55f});t+=250;}
        simulate(g,hits,hits.back().time+100);
        assert(std::abs(g.bpm()-240.)<4.);
    }
    {
        MainRhythm g;std::vector<GridHit> hits;unsigned t=1040;
        for(unsigned gap:{170u,870u,220u,1140u,190u,710u,310u,1130u,420u,820u,180u,930u,370u,1070u,260u,790u}){hits.push_back({t,.5f});t+=gap;}
        simulate(g,hits,hits.back().time+100);
        std::cout<<"irregular: "<<g.bpm()<<" BPM\n";
        assert(!g.frame().locked);
        g.reset();assert(!g.frame().locked&&g.frame().mix==0);
    }
    {
        // Deterministic random interval stress (not an assertion that all
        // such sequences are mathematically rhythm-free). Chance fits must
        // remain very infrequent instead of driving motion for long periods.
        unsigned lockedTicks=0,totalTicks=0;
        for(unsigned seed=0;seed<100;++seed){
            MainRhythm g;std::mt19937 rng(seed);unsigned next=1000;
            for(unsigned t=1000;t<=21000;t+=20){unsigned onset=0;
                if(t>=next){onset=next;next+=170+rng()%931;}
                g.update(t*musicMs,onset*musicMs,onset?.5f:0.f);
                lockedTicks+=g.frame().locked;++totalTicks;
            }
        }
        std::cout<<"random intervals: "<<100.*lockedTicks/totalTicks<<"% of tick time locked\n";
        assert(lockedTicks*100<totalTicks*2); // <2% transient false-lock exposure
    }
    // End-to-end synthetic PCM: bass drum, high hats, a midrange offbeat and
    // low sustained noise/tone. Separate band cooldowns prevent hats from
    // masking the main kick. Mono and opposite-polarity stereo are tested.
    for(unsigned rate:{44100u,48000u})for(double bpm:{90.,120.,180.})for(bool layered:{false,true}){
        BeatDetector d;d.reset(rate);MainRhythm g;
        const unsigned block=rate/100;
        std::vector<float> l(block),r(block);
        for(unsigned n=0;n<2000;++n){
            for(unsigned j=0;j<block;++j){
                const double t=double(n*block+j)/rate,period=60./bpm,phase=std::fmod(t,period);
                const double amp=phase<.12?.65*std::exp(-phase*24):0.;
                double v=amp*std::sin(2*pi*90.*t);
                if(layered){
                    const double hat=std::fmod(t,period/4),snare=std::fmod(t+period/2,period);
                    v+=(hat<.035?.48*std::exp(-hat*90)*std::sin(2*pi*7000*t):0.)
                        +(snare<.07?.3*std::exp(-snare*45)*std::sin(2*pi*900*t):0.)+.025*std::sin(2*pi*440*t);
                }
                l[j]=float(v);r[j]=-l[j];
            }
            const auto now=(1000ULL+(n+1)*10)*musicMs;
            d.process(l.data(),layered?r.data():nullptr,block,50);
            const uint64_t onset=d.gridPeakPower()>0?now-d.framesAfterGridBeat(block)*1000000000ULL/rate:0;
            g.update(now,onset,d.gridPeakPower());
        }
        const uint64_t kick=uint64_t((1000.+std::floor(19.99*bpm/60.)*60000./bpm+20.)*musicMs);
        std::cout<<"PCM "<<rate<<" Hz "<<bpm<<" BPM, layered="<<layered<<": "<<g.bpm()<<", phase error "<<phaseError(g,kick)<<" ms\n";
        assert(std::abs(g.bpm()-bpm)<4.);
        assert(phaseError(g,kick)<80.);
    }
    RhythmFrame f{1000*musicMs,0,1./(500*musicMs),1.f,true};
    for(int smooth:{0,65,100}){
        assert(std::abs(gridWave(f,1000*musicMs,MusicDirection::Alternate,smooth)+1)<.00001);
        assert(std::abs(gridWave(f,1250*musicMs,MusicDirection::Alternate,smooth))<.00001);
        assert(std::abs(gridWave(f,1500*musicMs,MusicDirection::Alternate,smooth)-1)<.00001);
        assert(std::abs(gridWave(f,1000*musicMs,MusicDirection::Right,smooth)-1)<.00001);
        assert(std::abs(gridWave(f,1250*musicMs,MusicDirection::Left,smooth))<.00001);
    }
    assert(f.blendAt(1500*musicMs)==0.f); // lost audio packets
    RhythmMailbox mailbox;mailbox.publish(f);RhythmFrame read;assert(mailbox.read(read)&&read.phase==f.phase&&read.locked);
    mailbox.publish({});assert(mailbox.read(read)&&read.stamp==0&&!read.locked);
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
