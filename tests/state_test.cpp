// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/state.hpp"
#include <cassert>
#include <iostream>
using namespace mizer;
int main(){
    Model m; m.smooth=0; m.levels={{-60,"base",{{"blink",.1,.1,.12,true}}},{-40,"talk",{}},{-15,"loud",{}}};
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
    s.reset(many); assert(s.step(many,-60,.1).image=="a");
    assert(s.step(many,-60,.1).image=="b"); // просроченный IDLE не теряется
    Submodel angry;angry.id="rage";angry.levels={{-60,"rage_idle",{}},{-40,"rage_talk",{}}};
    angry.inheritShake=false;angry.effects.shake=false;m.submodels.push_back(angry);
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
    std::cout<<"state tests passed\n";
}
