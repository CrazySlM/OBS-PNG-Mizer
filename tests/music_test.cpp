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
    std::cout<<"music tests passed\n";
}
