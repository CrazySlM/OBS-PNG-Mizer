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
    std::cout<<"music tests passed\n";
}
