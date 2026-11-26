// SPDX-License-Identifier: MIT
#include "core/controller.h"
#include <cassert>
int main(){
    md::Instrument instrument;md::Controller controller(instrument);
    auto tap=[&](md::Button b,double t){assert(controller.button(0,b,true,t));assert(controller.button(0,b,false,t+.01));};
    tap(md::Button::Record,0);
    auto step=static_cast<md::Button>(7+4);
    assert(controller.button(0,step,true,1));
    assert(controller.encoder(0,0,1,1.1));
    assert(controller.button(0,step,false,1.2));
    instrument.render(nullptr,0);md::InstrumentSnapshot s;instrument.snapshot(s);
    assert(s.tracks[0].steps[4].trig==1);assert(s.tracks[0].steps[4].source_locks[0]==md::machine_defaults[0][0]+1);
    controller.button(0,step,true,2);controller.release(0);controller.button(0,step,false,2.1);
    instrument.render(nullptr,0);instrument.snapshot(s);assert(s.tracks[0].steps[4].trig==1);
    controller.button(0,step,true,3);controller.button(0,step,false,3.6);
    instrument.render(nullptr,0);instrument.snapshot(s);assert(s.tracks[0].steps[4].trig==1);
    controller.button(1,step,true,4);tap(md::Button::Record,4.1);
    assert(controller.view(1,4.2).edit_step==-1);
    tap(md::Button::Trigger,5);controller.encoder(0,7,1,5.1);assert(controller.view(0,5.2).changed==255);
    assert(!instrument.input({md::CommandKind::TriggerBase,0,0,7,1}));
}
