#include "../../src/pocket/pet.h"
#include <assert.h>
#include <stdio.h>
int main() {
    using namespace pocket;
    Pet p;
    assert(p.act(Action::Feed)); assert(p.food == 95);
    assert(!p.act(Action::Feed)); assert(p.bond == 1);
    assert(p.act(Action::Play)); assert(!p.act(Action::Play));
    assert(p.act(Action::Pet)); assert(!p.act(Action::Pet));
    p.act(Action::Sleep); assert(!p.act(Action::Feed));
    for(int i=0;i<100;++i) p.tick();
    assert(!p.sleeping && p.energy <=100);
    p.food=0; assert(p.mood()==Mood::Hungry);
    p.sleeping=true; assert(p.mood()==Mood::Sleeping);
    p.minutes=1440; p.bond=0; assert(p.stage()==0);
    p.bond=5; assert(p.stage()==1);
    p.minutes=4320; p.bond=20; assert(p.stage()==2);
    p.minutes=10080; p.bond=50; assert(p.stage()==3);
    p=Pet(); for(int i=0;i<20000;++i) p.tick();
    assert(p.food==0 && p.joy==0 && p.energy>=0 && p.energy<=100);
    p=Pet(); p.minutes=UINT32_MAX-1; p.tick(); p.tick();
    assert(p.food>=0 && p.food<=100);
    puts("Pocket care, cooldown, sleep, growth and long-run checks passed.");
}
