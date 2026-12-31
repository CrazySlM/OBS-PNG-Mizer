// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "music.hpp"
#include <atomic>

namespace mizer {
// Timestamped phase in beats, integer = main rhythmic peak. A snapshot
// extrapolates between audio packets; the audio thread never locks rendering.
struct RhythmFrame {
    uint64_t stamp=0;
    double phase=0,rate=0; // beats, beats/ns
    float mix=0;
    bool locked=false;
    double phaseAt(uint64_t now)const{
        const double dt=now>=stamp?double(now-stamp):-double(stamp-now);
        return phase+dt*rate;
    }
    float blendAt(uint64_t now)const{
        if(!stamp)return 0;
        const double ms=now>stamp?double(now-stamp)/musicMs:0.;
        // If packets cease entirely, do not continue a free-running dance.
        const double beforeLoss=std::min(ms,180.);
        const double blended=std::clamp(double(mix)+(locked?beforeLoss/350.:-beforeLoss/250.),0.,1.);
        return float(blended*std::clamp(1.-std::max(0.,ms-180.)/250.,0.,1.));
    }
};
// All fields atomic, with a coherent, bounded seqlock read. The render thread
// retains its last coherent state if a write happens at the same instant.
class RhythmMailbox {
public:
    void publish(const RhythmFrame &f){
        sequence.fetch_add(1);stamp.store(f.stamp);phase.store(f.phase);rate.store(f.rate);mix.store(f.mix);locked.store(f.locked);sequence.fetch_add(1);
    }
    bool read(RhythmFrame &out)const{
        for(int i=0;i<3;++i){const auto before=sequence.load();if(before&1)continue;
            RhythmFrame f{stamp.load(),phase.load(),rate.load(),mix.load(),locked.load()};
            if(sequence.load()==before){out=f;return true;}
        }return false;
    }
private:
    std::atomic<uint64_t> sequence{0},stamp{0};
    std::atomic<double> phase{0},rate{0};
    std::atomic<float> mix{0};
    std::atomic<bool> locked{false};
};
struct RhythmFit {
    unsigned period=0; // ms
    uint64_t anchor=0; // a beat near the first observation
    float score=0,reference=0;
    double bpm()const{return period?60000./period:0.;}
};
// Audio thread only. Fixed-size 15s history of salient transients, not PCM.
// Short and long weighted phase-grid fits distinguish prominent beats from
// subdivisions. The live phase is continuous: corrections change velocity,
// never reposition an in-progress swing.
class MainRhythm {
public:
    void reset(){*this=MainRhythm{};}
    RhythmFrame frame()const{return live;}
    double bpm()const{return live.locked&&period?60000./period:0.;}
    RhythmFit shortFit()const{return recent;}
    RhythmFit longFit()const{return longTerm;}
    void update(uint64_t now,uint64_t onset,float power){
        if(live.stamp&&now<live.stamp)return;
        live.phase=live.phaseAt(now);live.mix=live.blendAt(now);live.stamp=now;
        if(onset&&onset<=now&&std::isfinite(power)&&power>0){
            record(onset,power);
            if(live.locked&&power>=reference*.22f){
                const double atHit=live.phaseAt(onset),error=atHit-std::round(atHit);
                if(std::abs(error)<=.20){
                    lastConfirmed=onset;
                    // A gentle PLL: phase error changes angular velocity only.
                    correction=std::clamp(-error*.60,-.12,.12);
                }
            }
        }
        if(!lastEstimate||now-lastEstimate>=500*musicMs){
            lastEstimate=now;
            recent=fit(now,5000);
            // The long history is a stability check, not a phase servo.
            // Recompute it less often to keep audio callback cost bounded.
            if(!lastLongEstimate||now-lastLongEstimate>=2000*musicMs){lastLongEstimate=now;longTerm=fit(now,15000,9000);}
            if(recent.period){
                if(!live.locked){
                    // A scan across many possible periods inevitably finds
                    // chance alignments in random transients. Require stable
                    // period AND phase across successive windows, with fresh
                    // evidence before the first lock.
                    if(candidate.period&&std::abs(double(recent.period)-candidate.period)<=candidate.period*.035&&
                       samePhase(recent,candidate)&&recent.score>=.76f){++candidateCount;}
                    else{candidate=recent;candidateSince=now;candidateCount=1;}
                    if(candidateCount>=4&&now-candidateSince>=1500*musicMs&&
                       size&&hits[size-1].time>candidateSince)acquire(now,recent);
                }else if(near(recent.period,period)){
                    period=.82*period+.18*recent.period;
                    reference=.8f*reference+.2f*recent.reference;
                    lastSupported=now;
                    // Reconcile phase against the entire short window too,
                    // not just the latest onset, so a phase-shifted transition
                    // can converge even if its first hits are off the old grid.
                    const double target=double(now-recent.anchor)/(recent.period*double(musicMs));
                    const double error=live.phase-target-std::round(live.phase-target);
                    correction=std::clamp(-error*.60,-.12,.12);
                    changeCount=0;
                }else{
                    if(near(recent.period,changePeriod))++changeCount;
                    else{changePeriod=recent.period;changeCount=1;}
                    const bool confirmedLong=longTerm.period&&near(longTerm.period,period);
                    // A long-term lock can survive fills/short tempo illusions,
                    // but a genuine sustained change still takes over.
                    const unsigned required=confirmedLong?5u:3u;
                    // A half/double harmonic of an established tempo needs
                    // very strong *filled* grid evidence, not merely a short
                    // fill that remains in the trailing five-second window.
                    const bool harmonic=near(recent.period*2.,period)||near(recent.period,period*2.);
                    const float requiredScore=confirmedLong&&harmonic?.94f:.72f;
                    if(changeCount>=required&&recent.score>=requiredScore){acquire(now,recent);changeCount=0;}
                }
            }else{changeCount=0;candidate={};candidateCount=0;}
        }
        const auto supportTimeout=(longTerm.period&&near(longTerm.period,period)?6500:4000)*musicMs;
        if(live.locked&&(now>lastConfirmed+uint64_t(std::clamp(period*2.15,700.,2200.)*musicMs)||now-lastSupported>supportTimeout)){
            live.locked=false;changeCount=0;correction=0;candidate={};candidateCount=0;
            // Drop history on real silence, otherwise retain recent onsets
            // so a different sustained tempo can be acquired quickly.
            if(!size||now>hits[size-1].time+1500*musicMs){size=0;recent={};longTerm={};}
        }
        if(live.locked){
            // Do not keep correcting from a stale or missing beat.
            if(now>lastConfirmed+uint64_t(period*1.2*musicMs))correction*=.95;
            live.rate=(1.+correction)/(period*musicMs);
        }else if(live.mix<=0)live.rate=0;
    }
private:
    struct Hit{uint64_t time=0;float power=0;};
    std::array<Hit,256> hits{};
    size_t size=0;
    RhythmFrame live{};
    RhythmFit recent{},longTerm{},candidate{};
    double period=0,correction=0,changePeriod=0;
    float reference=0;
    uint64_t lastEstimate=0,lastLongEstimate=0,lastConfirmed=0,lastSupported=0,candidateSince=0;
    unsigned changeCount=0,candidateCount=0;
    static bool near(double a,double b){return b>0&&std::abs(a-b)<=b*.07;}
    static bool samePhase(const RhythmFit &a,const RhythmFit &b){
        const double t=double(int64_t(a.anchor)-int64_t(b.anchor))/(b.period*double(musicMs));
        return std::abs(t-std::round(t))<.15;
    }
    void record(uint64_t time,float power){
        if(size&&time<=hits[size-1].time)return;
        // Merge very close transients from different frequency bands;
        // keep the more salient time rather than shifting a strong beat.
        if(size&&time-hits[size-1].time<60*musicMs){if(power>hits[size-1].power)hits[size-1]={time,power};return;}
        size_t drop=0;
        while(drop<size&&time-hits[drop].time>15000*musicMs)++drop;
        if(size-drop==hits.size())++drop;
        if(drop){for(size_t i=drop;i<size;++i)hits[i-drop]=hits[i];size-=drop;}
        hits[size++]={time,power};
    }
    void acquire(uint64_t now,const RhythmFit &f){
        uint64_t confirmed=0;
        for(size_t i=size;i>0;--i){const auto &h=hits[i-1];const double phase=double(int64_t(h.time)-int64_t(f.anchor))/(f.period*double(musicMs));
            if(h.power>=f.reference*.22f&&std::abs(phase-std::round(phase))<=.20){confirmed=h.time;break;}}
        if(!confirmed||now-confirmed>uint64_t(f.period*1.25*musicMs))return;
        if(!live.locked&&live.mix<=.001f){
            live.phase=double(now-f.anchor)/(f.period*double(musicMs));
            correction=0;
        }else{
            // Keep the current position through a tempo change; phase-lock
            // gently instead of jumping to an arbitrary left/right side.
            const double expected=double(now-f.anchor)/(f.period*double(musicMs));
            const double error=live.phase-expected-std::round(live.phase-expected);
            correction=std::clamp(-error*.6,-.12,.12);
        }
        period=f.period;reference=f.reference;live.locked=true;lastConfirmed=confirmed;lastSupported=now;
        changeCount=0;candidate={};candidateCount=0;
    }
    RhythmFit fit(uint64_t now,unsigned windowMs,unsigned minSpan=3000)const{
        size_t first=0;
        while(first<size&&now-hits[first].time>windowMs*musicMs)++first;
        if(size-first<4||hits[size-1].time-hits[first].time<minSpan*musicMs||now-hits[size-1].time>1250*musicMs)return {};
        std::array<float,256> amp{};std::array<unsigned,256> time{};
        const size_t n=size-first;const uint64_t base=hits[first].time;
        for(size_t i=0;i<n;++i){amp[i]=hits[first+i].power;time[i]=unsigned((hits[first+i].time-base+musicMs/2)/musicMs);}
        auto sorted=amp;std::nth_element(sorted.begin(),sorted.begin()+n*9/10,sorted.begin()+n);
        const float ref=std::max(.000001f,sorted[n*9/10]);
        float total=0,strongTotal=0;for(size_t i=0;i<n;++i){amp[i]=std::min(1.5f,amp[i]/ref);total+=amp[i];if(amp[i]>=.65f)strongTotal+=amp[i];}
        RhythmFit best{};
        const auto evaluate=[&](unsigned p){
            constexpr int bins=24;std::array<float,bins> phaseHist{};
            for(size_t i=0;i<n;++i)phaseHist[(time[i]%p)*bins/p]+=amp[i];
            const unsigned tol=std::clamp(p/9,32u,90u);
            const int spread=std::max(1,int((tol*bins+p/2)/p));
            int bestBin=0;float cluster=-1;
            for(int j=0;j<bins;++j){float w=0;for(int k=-spread;k<=spread;++k)w+=phaseHist[(j+k+bins)%bins];
                if(w>cluster){cluster=w;bestBin=j;}}
            // Weighted phase refinement within the dominant cluster.
            const int center=(2*bestBin+1)*int(p)/(2*bins);
            double residual=0,weight=0;
            const auto wrap=[&](int t){const int periodMs=int(p);t%=periodMs;if(t>periodMs/2)t-=periodMs;if(t<-periodMs/2)t+=periodMs;return t;};
            for(size_t i=0;i<n;++i){const int d=wrap(int(time[i])-center);if(std::abs(d)<=int(tol)+int(p)/bins){residual+=d*amp[i];weight+=amp[i];}}
            if(weight<=0)return;
            const int phase=center+int(std::lround(residual/weight));
            std::array<float,64> occupied{};int lo=64,hi=-1;unsigned slotCount=0;float aligned=0,strongAligned=0,error=0;
            for(size_t i=0;i<n;++i){const int d=wrap(int(time[i])-phase);if(std::abs(d)>int(tol))continue;
                const int slot=(int(time[i])-phase-d)/int(p)+2;
                if(slot<0||slot>=int(occupied.size()))continue;
                if(!occupied[slot])++slotCount;
                occupied[slot]=std::max(occupied[slot],std::min(1.f,amp[i]));lo=std::min(lo,slot);hi=std::max(hi,slot);
                aligned+=amp[i];error+=amp[i]*float(std::abs(d))/tol;
                if(amp[i]>=.65f)strongAligned+=amp[i];
            }
            if(slotCount<4||hi<lo||aligned/total<.52f||strongAligned<strongTotal*.85f)return;
            float covered=0;unsigned strongSlots=0;for(int i=lo;i<=hi;++i){covered+=occupied[i];if(occupied[i]>=.65f)++strongSlots;}
            const float coverage=covered/(hi-lo+1);
            if(coverage<.62f||strongSlots<3||error/aligned>.46f)return;
            // Double-time grids have many empty/weak slots; half-time grids
            // discard strong off-grid beats. Both lose against a full grid.
            const float prior=p>=350&&p<=850?.018f:0.f;
            const float score=.56f*aligned/total+.44f*coverage-.08f*error/aligned+prior;
            if(score>best.score){best={p,uint64_t(int64_t(base)+int64_t(phase)*int64_t(musicMs)),score,ref};}
        };
        for(unsigned p=250;p<=1250;p+=5)evaluate(p);
        if(best.period){const unsigned coarse=best.period;for(unsigned p=std::max(250u,coarse-4);p<=std::min(1250u,coarse+4);++p)evaluate(p);}
        if(best.score<.72f)return {};
        return best;
    }
};

inline float gridWave(const RhythmFrame &f,uint64_t now,MusicDirection direction,int smoothing){
    constexpr double pi=3.14159265358979323846;
    const double s=std::clamp(smoothing,0,100)/100.;
    double phase=std::fmod(f.phaseAt(now),2.);if(phase<0)phase+=2.;
    if(direction==MusicDirection::Alternate){
        const double triangle=phase<=1.?-1.+2.*phase:3.-2.*phase;
        return float((1.-s)*triangle-s*std::cos(pi*phase));
    }
    phase=std::fmod(phase,1.);
    const double triangle=std::abs(2.*phase-1.);
    const double v=(1.-s)*triangle+s*(.5+.5*std::cos(2.*pi*phase));
    return float(direction==MusicDirection::Left?-v:v);
}
}
