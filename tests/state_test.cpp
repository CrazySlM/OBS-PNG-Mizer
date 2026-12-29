// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/state.hpp"
#include <cassert>
#include "../src/assets.hpp"
#include <iostream>
#include <set>
using namespace mizer;
int main(){
    {
        Model m;Layer eyes;eyes.id="eyes";eyes.enabled=true;eyes.image="open";
        LayerIdle blink;blink.image="blink";blink.duration=.15;eyes.events.push_back(blink);m.layers.push_back(eyes);
        LayerPlayer p;p.bind({},m);
        assert(!p.playEvent(m,"eyes",1)&&p.playEvent(m,"eyes",0));p.step(m,.05);
        assert(p.visible().front().image=="blink");p.updateContext(m,"",-20);p.step(m,.02);
        assert(p.visible().front().image=="blink");p.step(m,.20);assert(p.visible().front().image=="open");
    }
    {
        Model m;Layer hair;hair.id="A";hair.group="hair";hair.exclusive=true;hair.enabled=true;
        auto other=hair;other.id="B";other.enabled=false;
        Layer pin;pin.id="pin";pin.anchors["B"]={7,3,1,0};pin.parent="root";pin.followHidden=true;
        Layer root;root.id="root";root.animation={{"1",.1},{"2",.1}};root.animation[1].offset.x=10;
        m.layers={hair,other,pin,root};
        LayerPlayer p;p.bind({},m);assert(p.visible().size()==1);
        p.wear(m,{"B","pin"});p.step(m,.12);p.updateContext(m,"happy",-12);
        assert(p.visible().size()==2&&p.visible()[0].index==1);
        assert(p.world(m,p.visible()[1]).x==17);
        p.toggle(m,"A");assert(p.visible().size()==2&&p.visible()[0].index==0);
        assert(p.outfit(m).count("A")&&!p.outfit(m).count("B"));
        assert(p.world(m,p.visible()[1]).x==10);
        m.layers[2].followHidden=false;p.bind(m,m);assert(p.world(m,p.visible()[1]).x==0);
    }
    {
        Model original;Layer l;l.id="keep";l.image="gone.png";
        l.animation={{"gone.png",.1},{"ok.png",.1,{{"gone.png"}}}};
        original.layers.push_back(l);l.id="remove";l.animation.clear();original.layers.push_back(l);
        Model draft=original;
        rewriteAssets(draft,[](auto &s){return s!="gone.png";});
        assert(draft.layers.size()==1&&draft.layers[0].animation.size()==1);
        assert(draft.layers[0].image=="ok.png"&&draft.layers[0].animation[0].objects.empty());
        assert(original.layers.size()==2&&original.layers[0].image=="gone.png");
    }
    {
        Model rig;Layer arm,hand;arm.id="arm";hand.id="hand";hand.parent=arm.id;
        arm.enabled=hand.enabled=true;arm.part=hand.part=true;hand.x=20;arm.pivotX=10;
        arm.animation={{"arm.png",.1},{"arm.png",.1}};arm.animation[1].offset.angle=90;
        rig.layers={hand,arm};LayerPlayer player;player.bind({},rig);
        auto pose=[&]{return player.world(rig,player.visible().front());};
        player.step(rig,.099);assert(pose().x==20&&pose().angle==0);
        player.step(rig,.002);assert(std::abs(pose().x-10)<1e-6&&std::abs(pose().y-10)<1e-6);
        player.step(rig,.1);assert(pose().x==20);
        rig.layers[1].parent="hand";assert(pose().angle==0&&pose().x==0);
    }
    for(int count:{1,2,4,8}){
        Model demo;demo.levels={{-60,"base"},{-20,"talk"}};
        Idle event;event.automatic=false;event.name="test";event.keepBase=true;
        event.animation={{"a",.1,{{"plane"}}},{"b",.1,{}}};
        demo.levels[0].idle.push_back(event);
        std::vector<State> players;
        for(int n=0;n<count;++n){players.emplace_back(42+n);players.back().reset(demo);}
        assert(players.front().triggerIdle(demo,0,0));
        for(int n=0;n<count;++n){
            auto f=players[n].step(demo,-60,.02);
            assert(f.image=="base" && f.objects.size()==size_t(n==0));
        }
        assert(players.front().step(demo,-60,.11).objects.empty());
        assert(players.front().triggerIdle(demo,0,0));
        assert(players.front().step(demo,0,.01).objects.empty());
    }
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
    // Preview may exercise automatic/unnamed IDLE without changing live manual eligibility.
    assert(!r.triggerIdle(mix,0,0));
    assert(r.triggerIdle(mix,0,0,true));assert(r.step(mix,-10,0).image=="group");
    ml.idle[2].button=false;
    assert(!r.triggerIdle(mix,0,2));
    assert(r.triggerIdle(mix,0,2,true));assert(r.step(mix,-10,0).image=="f1");
    ml.idle[2].button=true;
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
    // Avoid consecutive repeats at a steady voice level.
    Model voices;voices.id="voice";voices.smooth=0;voices.release=0;voices.hysteresis=0;
    voices.levels={{-60,"quiet.png",{}},{-30,"talk.png",{}},{-10,"loud.png",{}}};
    voices.levels[1].variations={"a.png","b.png","c.png"};
    State v(73);v.setVariationMs(100);v.reset(voices);
    std::string prev;
    auto shot=v.step(voices,-20,.05);assert(shot.level==1);
    std::set<std::string> seenInCycle;
    for(int n=0;n<48;++n){
        if(n%4==0)seenInCycle.clear();
        assert(seenInCycle.insert(shot.image).second);
        assert(shot.image!=prev);prev=shot.image;
        assert(v.step(voices,-20,.04).image==prev);
        shot=v.step(voices,-20,.06);
    }
    assert(v.step(voices,-5,.01).image=="loud.png"); // threshold preempts interval
    assert(v.step(voices,-60,.01).image=="quiet.png");
    assert(v.step(voices,-60,.2).image=="quiet.png");
    voices.levels[1].variations={"a.png"};v.reset(voices);
    const auto firstVariant=v.step(voices,-20,.01).image;
    assert(v.step(voices,-20,.1).image!=firstVariant);
    assert(v.step(voices,-20,.1).image==firstVariant);
    v.step(voices,-60,.01);
    assert(v.step(voices,-20,.01).image!=firstVariant);
    v.setVariationMode(0);v.reset(voices);
    const auto held=v.step(voices,-20,.01).image;
    v.step(voices,-20,.08);v.step(voices,-60,.01);
    assert(v.step(voices,-20,.01).image==held);
    assert(v.step(voices,-20,.05).image==held);
    assert(v.step(voices,-20,.05).image!=held);
    v.setVariationMode(2);
    v.setVariationMs(200);v.reset(voices);
    const auto before=v.step(voices,-20,.01).image;
    assert(v.step(voices,-20,.1).image==before);
    assert(v.step(voices,-20,.1).image!=before);
    // Manual IDLE interrupts base playback, resumes the same variant afterward.
    Idle blink;blink.name="blink";blink.image="blink.png";blink.enabled=false;blink.duration=.1;
    voices.levels[1].idle={blink};v.reset(voices);
    const auto beforeIdle=v.step(voices,-20,.01).image;
    assert(v.triggerIdle(voices,1,0));assert(v.step(voices,-20,0).image=="blink.png");
    assert(v.step(voices,-20,.11).image==beforeIdle);
    Submodel child;child.id="rage";syncMarkers(voices,child);voices.submodels.push_back(child);
    assert(resolveProfile(voices,"rage").levels[1].variations==voices.levels[1].variations);
    auto &voiceChild=voices.submodels.front();
    voiceChild.levels[1].image="rage.png";
    assert(resolveProfile(voices,"rage").levels[1].variations.empty());
    const auto variantFiles=imageFiles(voices);assert(std::find(variantFiles.begin(),variantFiles.end(),"a.png")!=variantFiles.end());
    // Live audio edits do not publish structural draft changes or effects.
    auto draftVoice=voices;draftVoice.audioUuid="new-mic";draftVoice.smooth=.7;draftVoice.levels[1].db=-45;
    draftVoice.levels[1].image="unsaved.png";draftVoice.effects.breath=false;
    draftVoice.submodels.front().smooth=.3;draftVoice.submodels.front().overrides=Smooth|Shake;
    assert(copyAudioSettings(voices,draftVoice));
    assert(voices.audioUuid=="new-mic"&&voices.smooth==.7&&voices.levels[1].db==-30&&voices.levels[1].image=="talk.png"&&voices.effects.breath);
    assert(voices.submodels.front().overrides==Smooth&&voices.submodels.front().smooth==.3);
    assert(!copyAudioSettings(voices,draftVoice));
    draftVoice.id="other";draftVoice.audioUuid="other";assert(!copyAudioSettings(voices,draftVoice)&&voices.audioUuid=="new-mic");
    // Automatic layer conditions use stable selected thresholds and emotion IDs.
    Layer autoHat=hat;autoHat.id="auto";autoHat.trigger=LayerTrigger::Both;autoHat.emotionId="rage";autoHat.minDb=-30;autoHat.maxDb=-10;
    Layer autoBase=glasses;autoBase.id="base";autoBase.trigger=LayerTrigger::Emotion;
    Layer autoVoice=glasses;autoVoice.id="volume";autoVoice.trigger=LayerTrigger::Volume;autoVoice.minDb=-30;autoVoice.maxDb=-30;
    voices.layers={autoHat,autoBase,autoVoice};LayerPlayer rules;rules.bind(Model{},voices);
    assert(rules.visible().size()==1&&rules.visible()[0].index==1);
    rules.updateContext(voices,"rage",-30);assert(rules.visible().size()==2&&rules.visible()[0].index==0&&rules.visible()[1].index==2);
    rules.step(voices,.11);assert(rules.visible()[0].image=="hat2.png");
    rules.updateContext(voices,"rage",-10);assert(rules.visible().size()==1&&rules.visible()[0].image=="hat2.png");
    rules.toggle(voices,"auto");assert(rules.visible().empty());
    rules.updateContext(voices,"rage",-30);assert(rules.visible().size()==1&&rules.visible()[0].index==2); // condition still true, override retained
    rules.hold(voices,"auto",true);assert(rules.visible().size()==2);
    rules.hold(voices,"auto",false);assert(rules.visible().size()==1);
    rules.updateContext(voices,"rage",-60);assert(rules.visible().empty());
    rules.updateContext(voices,"rage",-30);assert(rules.visible().size()==2); // condition changed, override cleared
    rules.updateContext(voices,"",-60);assert(rules.visible().size()==1&&rules.visible()[0].index==1);
    {
        Model m;m.id="test";m.smooth=0;m.release=0;
        m.levels={{-60,"a",{}},{-30,"b",{}}};m.levels[1].variations={"c","d"};
        State v(7);v.setVariationMode(1);v.reset(m);std::set<std::string> seen;
        std::string previous;
        for(int i=0;i<30;++i){
            v.step(m,-60,.1);auto first=v.step(m,-20,.1).image;seen.insert(first);assert(previous!=first);previous=first;
            for(int k=0;k<10;++k)assert(v.step(m,-20,.15).image==first);
        }
        assert(seen.size()==3);
        Layer l;l.id="a";l.image="base";l.enabled=true;l.restricted=true;
        l.markers={-60,-30};l.poses[-30]={5,6,.75,15};
        LayerIdle e;e.minSeconds=e.maxSeconds=.1;e.duration=.2;e.image="event";
        l.events.push_back(e);m.layers.push_back(l);
        l.id="b";l.enabled=false;l.events[0].reveal=true;l.events[0].keep=false;
        l.events[0].animation={{"event",.1},{"end",.1}};m.layers.push_back(l);
        LayerPlayer p;p.bind({},m);assert(p.visible().size()==1);
        p.step(m,.1);assert(p.visible().size()==2&&p.visible()[0].image=="event");
        p.step(m,.11);assert(p.visible()[1].image=="end");
        p.updateContext(m,"",-30);assert(p.visible().size()==1&&p.visible()[0].image=="event");
        p.step(m,.09);assert(p.visible()[0].image=="base");
        p.updateContext(m,"",-10);p.hold(m,"a",true);p.step(m,.2);assert(p.visible().empty());
        assert(moveMarker(m,nullptr,1,-28)==1&&m.layers[0].pose(-28).x==5&&!m.layers[0].allows(-30));
        assert(m.layers[0].allows(-28)&&m.layers[0].pose(-60).x==0);
        assert(imageFiles(m).size()==7);
        m.layers.resize(1);auto &events=m.layers.front().events;
        events[0].duration=.01;events[0].minSeconds=events[0].maxSeconds=.01;
        auto second=events.front();second.image="second";events.push_back(second);
        LayerPlayer simultaneous;simultaneous.bind({},m);
        simultaneous.step(m,.05);assert(simultaneous.visible()[0].image=="event");
        simultaneous.step(m,.05);assert(simultaneous.visible()[0].image=="base");
        simultaneous.step(m,.05);assert(simultaneous.visible()[0].image=="second");
    }
    {
        Model m;m.id="context";m.levels={{-60,"silent"},{-30,"talk"},{-10,"shout"}};
        Submodel rage;rage.id="rage";rage.inheritMarkers=false;rage.levels={{-60,"angry"},{-25,"angrytalk"}};
        m.submodels.push_back(rage);
        Layer hat;hat.id="hat";hat.image="hat";hat.x=2;hat.poses[-60]={7,8,1,0};hat.poses[-30]={10,20,1,5};
        setLayerPose(hat,"rage",-25,{99,3,1,10});
        assert(layerPose(m,hat,"rage",-25).x==99);
        setLayerPose(hat,"rage",std::nullopt,{42,9,.8,4});
        assert(hat.contexts.at("rage").poses.empty());
        assert(layerPose(m,hat,"rage",-25).x==42&&layerPose(m,hat,"rage",-60).x==42);
        assert(layerPose(m,hat,"",-30).x==10);
        resetLayerPose(hat,"rage",std::nullopt);
        assert(layerPose(m,hat,"rage",-25).x==2&&layerPose(m,hat,"rage",-60).x==7);
        setLayerPose(hat,"rage",-25,{55,0,1,0});
        resetLayerPose(hat,"rage",-25);assert(layerPose(m,hat,"rage",-25).x==2);
        resetLayerPose(hat,"",std::nullopt);assert(hat.poses.empty()&&hat.x==7&&layerPose(m,hat,"",-30).x==7);
        setLayerPose(hat,"",std::nullopt,{17,0,1,0});assert(hat.poses.empty()&&hat.x==17);
        setLayerVisibility(hat,"rage",std::nullopt,true);
        setLayerVisibility(hat,"rage",-25,false);
        m.layers={hat};LayerPlayer p;p.bind({},m);assert(p.visible().empty());
        p.updateContext(m,"rage",-60);assert(p.visible().size()==1);
        p.updateContext(m,"rage",-25);assert(p.visible().empty());
        p.toggle(m,"hat");assert(p.visible().size()==1);
        p.updateContext(m,"",-60);assert(p.visible().empty());
        setLayerPose(m.layers[0],"rage",-25,{55,0,1,0});
        assert(moveMarker(m,&m.submodels[0],1,-20)==1);
        assert(layerPose(m,m.layers[0],"rage",-20).x==55);
        assert(layerVisibility(m,m.layers[0],"rage",-20)==false);
        resetLayerVisibility(m.layers[0],"rage",std::nullopt);
        assert(!layerVisibility(m,m.layers[0],"rage",-20).has_value());
    }
    {
        Model m;m.id="assets";m.levels={{-60,"silent"},{-30,"talk"}};
        m.levels[1].variations={"mouth"};Idle idle;idle.image="blink";m.levels[0].idle.push_back(idle);
        Submodel rage;rage.id="rage";rage.inheritMarkers=false;rage.levels={{-60,"anger"}};m.submodels.push_back(rage);
        Layer hat;hat.id="hat";hat.image="hat";hat.enabled=true;hat.group="clothes";hat.exclusive=true;
        Layer spare=hat;spare.id="spare";spare.image="spare";spare.enabled=false;
        Layer automatic;automatic.id="automatic";automatic.image="auto";automatic.trigger=LayerTrigger::Volume;automatic.minDb=-30;
        Layer hidden;hidden.id="hidden";hidden.image="hidden";LayerIdle event;event.image="revealed";event.reveal=true;hidden.events={event};
        m.layers={hat,spare,automatic,hidden};LayerPlayer p;p.bind({},m);
        auto assets=activeImageFiles(m,"",p);
        assert(assets.count("silent")&&assets.count("talk")&&assets.count("mouth")&&assets.count("blink"));
        assert(assets.count("hat")&&assets.count("auto")&&assets.count("revealed")&&!assets.count("spare")&&!assets.count("anger"));
        p.toggle(m,"spare");assets=activeImageFiles(m,"",p);assert(assets.count("spare")&&!assets.count("hat"));
        p.updateContext(m,"rage",-60);assets=activeImageFiles(m,"rage",p);assert(assets.count("anger")&&!assets.count("mouth"));
    }
    { // A voice-only transition can expire a manual context override.
        Model m;m.id="reachability";m.levels={{-60,"silent"},{-40,"quiet"},{-20,"loud"}};
        Layer hat;hat.id="hat";hat.image="hat.png";
        setLayerVisibility(hat,"",std::nullopt,true);setLayerVisibility(hat,"",-40,false);
        m.layers={hat};LayerPlayer p;p.bind({},m);p.toggle(m,"hat");assert(p.visible().empty());
        auto assets=activeImageFiles(m,"",p);assert(assets.count("hat.png"));
        p.updateContext(m,"",-40);p.updateContext(m,"",-20);assert(!p.visible().empty());
    }
    std::cout<<"state tests passed\n";
}


