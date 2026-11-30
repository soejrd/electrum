// SPDX-License-Identifier: MIT
#include <iostream>
#include "core/controller.h"
#include <cassert>
#include <vector>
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
    {   // SEQ page: SHIFT+TRIGGER enters, YES writes the generated pattern to the selected track, NO undoes it, double YES switches LIVE.
        md::Instrument inst;md::Controller c(inst);md::InstrumentSnapshot snap;
        auto press=[&](md::Button b,double t){assert(c.button(0,b,true,t));assert(c.button(0,b,false,t+.01));};
        auto count=[&]{inst.render(nullptr,0);inst.snapshot(snap);int n=0;for(auto& st:snap.tracks[0].steps)n+=st.trig;return n;};
        assert(c.button(0,md::Button::Shift,true,0));press(md::Button::Trigger,.1);assert(c.button(0,md::Button::Shift,false,.2));
        assert(c.view(0,.3).page==15);assert(count()==4);
        press(md::Button::Yes,1);   // EUCL default: 6 hits
        assert(count()==6);assert(c.view(0,1.1).toast==1);assert(c.view(0,1.1).seq_mode==0);
        assert(c.view(0,4).toast==0);
        press(md::Button::No,5);assert(count()==4);assert(c.view(0,5.1).toast==4);
        for(int i=0;i<2;++i)assert(c.encoder(0,0,1,6+i*.01));   // divider 2: one MODE step -> GRID
        assert(c.view(0,6.1).seq_mode==1);
        press(md::Button::Yes,7);press(md::Button::Yes,7.1);   // double YES: write, then LIVE on
        assert(c.view(0,7.2).seq_live==1);
        int before=count();assert(c.encoder(0,3,1,8));assert(c.encoder(0,3,1,8.1));assert(c.encoder(0,3,1,8.2));assert(count()!=before);
        press(md::Button::Trigger,9);assert(c.view(0,9.1).page==1);   // plain TRIGGER leaves the page
    }
    {   // ACCENT (PERFORM) and SLIDE (SHIFT+PERFORM) windows write the pattern data; accent raises the velocity of its steps.
        md::Instrument inst;md::Controller c(inst);md::InstrumentSnapshot snap;
        auto press=[&](md::Button b,double t){assert(c.button(0,b,true,t));assert(c.button(0,b,false,t+.01));};
        auto snapshot=[&]{inst.render(nullptr,0);inst.snapshot(snap);};
        press(md::Button::Perform,0);assert(c.view(0,.1).window==4);
        press(md::Button(7+3),1);snapshot();assert(snap.accent[0]==1<<3);assert((c.view(0,1.1).win_steps)==1<<3&&c.view(0,1.1).win_cursor==3);
        assert(c.encoder(0,8,1,2));snapshot();assert(snap.accent_amount==9);assert(c.view(0,2.1).win_age<1000);
        press(md::Button::Right,3);assert(c.button(0,md::Button::Shift,true,3.1));press(md::Button(7+1),3.2);assert(c.button(0,md::Button::Shift,false,3.3));press(md::Button(7+5),4);snapshot();   // own pattern for track 1: copy of ALL, then step 5 toggled
        assert((snap.accent[1]&2)&&snap.accent[2+1]==((1<<3)|(1<<5)));assert(c.view(0,4.1).win_track==1);
        assert(c.button(0,md::Button::Shift,true,4.5));press(md::Button::No,5);assert(c.button(0,md::Button::Shift,false,5.05));snapshot();
        assert(!(snap.accent[1]&2));assert(c.view(0,5.1).window==4);   // SHIFT+NO: track follows ALL again, window stays
        press(md::Button::Right,5.5);assert(c.button(0,md::Button::Shift,true,5.55));press(md::Button(7+2),5.6);assert(c.button(0,md::Button::Shift,false,5.65));press(md::Button(7+6),5.7);snapshot();assert(snap.accent[1]&4);
        press(md::Button::No,6);assert(c.view(0,6.1).window==0);snapshot();assert(snap.accent[1]&4);        // plain NO only closes; nothing is cleared
        assert(c.button(0,md::Button::Shift,true,7));press(md::Button::Perform,7.1);assert(c.button(0,md::Button::Shift,false,7.2));assert(c.view(0,7.3).window==5);
        press(md::Button(7+4),8);snapshot();assert(snap.slide[0]==1<<4);
        press(md::Button::Filter,9);assert(c.view(0,9.1).window==0&&c.view(0,9.1).page==3);               // a page button leaves and still switches page
    }
    {   // An accented step plays louder: velocity goes up by 6 per accent level.
        auto energy=[&](bool accent){
            md::Instrument inst;
            for(int i=0;i<107;++i){inst.input({md::CommandKind::TriggerBase,0,0,1,0});inst.render(nullptr,0);}   // VEL 127 -> 20
            if(accent){inst.input({md::CommandKind::Flag,0,0,0,1});inst.input({md::CommandKind::AccentAmount,0,0,0,15});}
            inst.input({md::CommandKind::Play});
            double e=0;std::vector<float> buf(2*512);
            for(int i=0;i<40;++i){inst.render(buf.data(),512);for(float x:buf)e+=double(x)*x;}
            return e;
        };
        assert(energy(true)>energy(false)*1.1);
    }
}
