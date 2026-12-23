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
    std::cout<<"state tests passed\n";
}
