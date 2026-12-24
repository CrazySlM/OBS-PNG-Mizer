// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/state.hpp"
#include <cassert>
#include <iostream>
using namespace mizer;
int main(){
    Model m; m.smooth=0; m.levels={{-60,"base",{{"blink",.1,.1,.12,true}}},{-40,"talk",{}},{-15,"loud",{}}};
    m.levels[0].idle[0].independent=true;
    State s(42); s.reset(m);
    assert(s.step(m,-60,.05).image=="base");
    assert(s.step(m,-60,.06).image=="blink");
    assert(s.step(m,-10,.033).image=="loud");
    assert(s.step(m,-16,.2).image=="loud"); // гистерезис
    assert(s.step(m,-20,.05).image=="loud"); // задержка спада
    assert(s.step(m,-20,.11).image=="talk");
    assert(s.step(m,-60,.16).image=="base");
    assert(s.step(m,-60,.1).image=="blink");
    assert(s.step(m,-60,.13).image=="base");
    m.effects.breath=true; m.effects.shake=true; m.effects.shakeMode=2;
    s.reset(m); auto f=s.step(m,-10,.1);
    assert(f.scale>=1 && f.scale<=1.015 && std::abs(f.dx)<=2);
    Model edge; edge.levels={{-60,"base",{}},{-59,"voice",{}}}; edge.smooth=0;
    s.reset(edge); assert(s.step(edge,-55,.03).image=="voice");
    assert(s.step(edge,-60,.16).image=="base");
    Model many; many.smooth=0; many.levels={{-60,"rest",{{"a",.1,.1,.1,true},{"b",.1,.1,.1,true}}}};
    for(auto &i:many.levels[0].idle)i.independent=true;
    s.reset(many); assert(s.step(many,-60,.1).image=="a");
    assert(s.step(many,-60,.1).image=="b"); // просроченный IDLE не теряется
    Submodel angry;angry.id="rage";angry.levels={{-60,"rage_idle",{}},{-40,"rage_talk",{}}};
    angry.overrides=Shake;angry.effects.shake=false;m.submodels.push_back(angry);
    auto effective=resolveProfile(m,"rage");
    assert(effective.levels.size()==3&&effective.levels[2].image=="loud");
    assert(effective.effects.breath&&!effective.effects.shake);
    s.reset(effective);assert(s.step(effective,-35,.03).image=="rage_talk");
    Selection selection;selection.toggle("rage");selection.hold("other",true);
    assert(selection.active()=="other");selection.hold("other",false);assert(selection.active()=="rage");
    selection.toggle("rage");assert(selection.active().empty());
    selection.hold("rage",true);selection.hold("other",true);selection.hold("rage",false);
    assert(selection.active()=="other");selection.validate(m);assert(selection.active().empty());
    m.effects.breathMode=2;s.reset(m);
    assert(s.step(m,-60,.1).scale==1);
    assert(s.step(m,-10,.1).scale>1);
    Model order;order.levels={{-60,"quiet",{}},{-40,"talk",{{"blink"}}},{-20,"loud",{}}};
    Submodel variant;variant.id="v";variant.levels={{-60,"",{}},{-40,"variant_talk",{}}};
    syncMarkers(order,variant);order.submodels.push_back(variant);
    assert(moveMarker(order,nullptr,1,-10)==2);
    assert(order.levels[1].image=="loud"&&order.levels[2].image=="talk");
    assert(order.levels[2].idle[0].image=="blink");
    assert(resolveProfile(order,"v").levels[2].image=="variant_talk");
    assert(moveMarker(order,nullptr,2,-20)==-1); // collision
    assert(moveMarker(order,nullptr,0,-50)==-1); // base fixed
    assert(moveMarker(order,&order.submodels[0],2,-20)==-1); // invalid does not detach
    assert(order.submodels[0].inheritMarkers);
    assert(moveMarker(order,&order.submodels[0],2,-30)==1);
    assert(!order.submodels[0].inheritMarkers);
    assert(order.levels[2].db==-10&&order.submodels[0].levels[1].image=="variant_talk");
    // Только заданное поле перекрывает родителя; 0 и false — собственные значения.
    auto &emotion=m.submodels.front();
    emotion.overrides=Smooth|BreathPercent|Shake;
    emotion.smooth=0;emotion.effects.breathPercent=0;emotion.effects.shake=false;
    m.smooth=.7;m.release=.8;m.effects.breathPercent=4;m.effects.breathPeriod=6;m.effects.shake=true;
    effective=resolveProfile(m,"rage");
    assert(effective.smooth==0&&effective.release==.8&&effective.effects.breathPercent==0&&effective.effects.breathPeriod==6&&!effective.effects.shake);
    emotion.overrides&=~uint32_t(BreathPercent);
    m.effects.breathPercent=3;
    assert(resolveProfile(m,"rage").effects.breathPercent==3);

    Model odds;odds.smooth=0;odds.levels={{-60,"base",{{"never",.1,.1,.1,true,0},{"always",.1,.1,.1,true,100}}},{-20,"talk",{}}};
    for(auto &i:odds.levels[0].idle)i.independent=true;
    State r(123);r.reset(odds);assert(r.step(odds,-60,.1).image=="always");
    assert(r.step(odds,-10,.03).image=="talk");
    odds.levels[0].idle={{"half",.1,.1,.01,true,50}};
    odds.levels[0].idle[0].independent=true;
    r.reset(odds);int success=0,miss=0;
    for(int k=0;k<200;++k){if(r.step(odds,-60,.1).image=="half")++success;else ++miss;}
    assert(success>0&&miss>0);
    auto &group=odds.levels[0];group.groupMin=group.groupMax=.1;
    group.idle={{"first",60,60,.01,true,100},{"second",60,60,.01,true,100},{"never",60,60,.01,true,0},{"disabled",60,60,.01,false,100}};
    r.reset(odds);bool first=false,second=false;
    assert(r.step(odds,-60,.05).image=="base");
    for(int k=0;k<100;++k){auto f=r.step(odds,-60,.1);
        assert(f.image=="base"||f.image=="first"||f.image=="second");
        first|=f.image=="first";second|=f.image=="second";
    }
    assert(first&&second);
    group.idle[0].chance=0;group.idle[1].chance=0;r.reset(odds);
    assert(r.step(odds,-60,.2).image=="base");
    Submodel idleChild;idleChild.id="idleChild";odds.submodels.push_back(idleChild);
    assert(resolveProfile(odds,"idleChild").levels[0].groupMin==.1);
    Model mix;mix.smooth=0;mix.release=0;mix.levels={{-60,"base",{}},{-20,"talk",{}}};
    auto &ml=mix.levels[0];ml.groupMin=ml.groupMax=.1;
    Idle grouped;grouped.image="group";grouped.duration=.1;
    Idle personal;personal.image="personal";personal.independent=true;personal.minSeconds=personal.maxSeconds=.2;personal.duration=.1;
    Idle gesture;gesture.name="scratch";gesture.enabled=false;gesture.animation={{"f1",.1},{"f2",.1},{"f3",.1}};gesture.image="f1";
    ml.idle={grouped,personal,gesture};
    r.reset(mix);assert(r.step(mix,-60,.1).image=="group");
    assert(r.step(mix,-60,.1).image=="personal");
    assert(r.triggerIdle(mix,0,2));assert(r.step(mix,-60,0).image=="f1");
    assert(r.step(mix,-60,.11).image=="f2");
    assert(r.step(mix,-10,.05).image=="talk"); // кнопка тоже прерывается сменой громкости
    assert(r.triggerIdle(mix,0,2));assert(r.step(mix,-10,0).image=="f1"); // любая именованная метка
    assert(r.step(mix,-10,.11).image=="f2");
    assert(r.step(mix,-10,.11).image=="f3");
    assert(r.step(mix,-10,.11).image=="talk");
    mix.levels[1].animation={{"talk1",.1},{"talk2",.1}};mix.effects.breathAngle=2;
    r.reset(mix);assert(r.step(mix,-10,.03).image=="talk1");
    assert(r.step(mix,-10,.11).image=="talk2");
    auto rotated=r.step(mix,-10,.11);assert(rotated.image=="talk1"&&rotated.angle!=0);
    auto files=imageFiles(mix);assert(std::find(files.begin(),files.end(),"f3")!=files.end());
    Model layered;layered.id="model";Layer hat;hat.id="hat";hat.image="hat1.png";hat.animation={{"hat1.png",.1},{"hat2.png",.1}};hat.enabled=true;
    Layer glasses;glasses.id="glasses";glasses.image="glasses.png";glasses.behind=true;
    layered.layers={hat,glasses};LayerPlayer player;player.bind(Model{},layered);
    assert(player.visible().size()==1&&player.visible()[0].image=="hat1.png");
    player.step(layered,.11);assert(player.visible()[0].image=="hat2.png");
    player.hold(layered,"glasses",true);assert(player.visible().size()==2&&player.visible()[0].image=="hat2.png");
    player.toggle(layered,"glasses");player.hold(layered,"glasses",false);assert(player.visible().size()==2);
    player.toggle(layered,"hat");assert(player.visible().size()==1&&player.visible()[0].index==1);
    player.bind(layered,layered);assert(player.visible().size()==1&&player.visible()[0].index==1);
    Model next=layered;next.id="another";player.bind(layered,next);assert(player.visible().size()==1&&player.visible()[0].index==0);
    auto layerFiles=imageFiles(layered);assert(std::find(layerFiles.begin(),layerFiles.end(),"hat2.png")!=layerFiles.end());
    std::cout<<"state tests passed\n";
}
