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
    tap(md::Button::Trigger,5);controller.encoder(0,7,1,5.1);assert(controller.view(0,5.2).changed==7);
    assert(!instrument.input({md::CommandKind::TriggerBase,0,0,8,1}));assert(instrument.input({md::CommandKind::TriggerBase,0,0,7,1}));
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
    {   // ACCENT (SHIFT+PERFORM) and SLIDE (again) windows write the pattern data; accent raises the velocity of its steps.
        md::Instrument inst;md::Controller c(inst);md::InstrumentSnapshot snap;
        auto press=[&](md::Button b,double t){assert(c.button(0,b,true,t));assert(c.button(0,b,false,t+.01));};
        auto snapshot=[&]{inst.render(nullptr,0);inst.snapshot(snap);};
        assert(c.button(0,md::Button::Shift,true,-.1));press(md::Button::Perform,0);assert(c.button(0,md::Button::Shift,false,.05));assert(c.view(0,.1).window==4);
        press(md::Button(7+3),1);snapshot();assert(snap.accent[0]==1<<3);assert((c.view(0,1.1).win_steps)==1<<3&&c.view(0,1.1).win_cursor==3);
        assert(c.encoder(0,8,1,2));snapshot();assert(snap.accent_amount==9);assert(c.view(0,2.1).win_age<1000);
        press(md::Button::Right,3);assert(c.button(0,md::Button::Shift,true,3.1));press(md::Button(7+1),3.2);assert(c.button(0,md::Button::Shift,false,3.3));press(md::Button(7+5),4);snapshot();   // own pattern for track 1: copy of ALL, then step 5 toggled
        assert((snap.accent[1]&2)&&snap.accent[2+1]==((1<<3)|(1<<5)));assert(c.view(0,4.1).win_track==1);
        assert(c.button(0,md::Button::Shift,true,4.5));press(md::Button::No,5);assert(c.button(0,md::Button::Shift,false,5.05));snapshot();
        assert(!(snap.accent[1]&2));assert(c.view(0,5.1).window==4);   // SHIFT+NO: track follows ALL again, window stays
        press(md::Button::Right,5.5);assert(c.button(0,md::Button::Shift,true,5.55));press(md::Button(7+2),5.6);assert(c.button(0,md::Button::Shift,false,5.65));press(md::Button(7+6),5.7);snapshot();assert(snap.accent[1]&4);
        press(md::Button::No,6);assert(c.view(0,6.1).window==0);snapshot();assert(snap.accent[1]&4);        // plain NO only closes; nothing is cleared
        assert(c.button(0,md::Button::Shift,true,7));press(md::Button::Perform,7.05);press(md::Button::Perform,7.1);assert(c.button(0,md::Button::Shift,false,7.2));assert(c.view(0,7.3).window==5);
        press(md::Button(7+4),8);snapshot();assert(snap.slide[0]==1<<4);
        press(md::Button::Filter,9);assert(c.view(0,9.1).window==0&&c.view(0,9.1).page==3);               // a page button leaves and still switches page
    }
    {   // ACCENT / SLIDE: SHIFT+RECORD copies, SHIFT+STOP pastes, SHIFT+PLAY clears; repeating a paste or clear undoes it.
        md::Instrument inst;md::Controller c(inst);md::InstrumentSnapshot snap;double t=0;
        auto snapshot=[&]{inst.render(nullptr,0);inst.snapshot(snap);};
        auto press=[&](md::Button b){t+=1;assert(c.button(0,b,true,t));assert(c.button(0,b,false,t+.01));snapshot();};
        auto shifted=[&](md::Button b){assert(c.button(0,md::Button::Shift,true,t+.5));press(b);assert(c.button(0,md::Button::Shift,false,t+.02));};
        auto toast=[&]{return c.view(0,t+.1).toast;};
        const int beat=1<<0|1<<4;
        shifted(md::Button::Perform);shifted(md::Button::Stop);assert(toast()==18&&snap.accent[0]==0);   // empty clipboard
        press(md::Button(7));press(md::Button(7+4));shifted(md::Button::Record);assert(toast()==16&&snap.accent[0]==beat);
        shifted(md::Button::Play);assert(toast()==5&&snap.accent[0]==0&&!snap.playing);
        shifted(md::Button::Play);assert(toast()==4&&snap.accent[0]==beat);
        shifted(md::Button::Play);press(md::Button(7+8));shifted(md::Button::Play);assert(toast()==5&&snap.accent[0]==0);   // an edit in between ends the undo
        press(md::Button::Right);shifted(md::Button::Stop);assert(toast()==17&&(snap.accent[1]&1)&&snap.accent[2]==beat&&snap.accent[0]==0);
        shifted(md::Button::Stop);assert(toast()==4&&!(snap.accent[1]&1));   // the track follows ALL again
        press(md::Button(7+2));assert(snap.accent[2]==1<<2);shifted(md::Button::Stop);assert(snap.accent[2]==beat);
        press(md::Button::Up);shifted(md::Button::Stop);assert(snap.accent[3]==beat);press(md::Button::Down);   // undo does not reach another track
        shifted(md::Button::Stop);assert(toast()==17&&snap.accent[2]==beat);
        shifted(md::Button::Perform);assert(c.view(0,t+.1).window==5);shifted(md::Button::Stop);assert(snap.slide[0]==beat);   // one clipboard for both windows
        press(md::Button::No);press(md::Button::Play);assert(snap.playing);
    }
    {   // MUTE: global and pattern mutes are separate; a quick second SHIFT+TRACK or LEFT/RIGHT changes mode, a later one closes.
        md::Instrument inst;md::Controller c(inst);md::InstrumentSnapshot snap;
        auto snapshot=[&]{inst.render(nullptr,0);inst.snapshot(snap);};
        auto press=[&](md::Button b,double t){assert(c.button(0,b,true,t));assert(c.button(0,b,false,t+.01));snapshot();};
        auto shifted=[&](md::Button b,double t){assert(c.button(0,md::Button::Shift,true,t-.05));press(b,t);assert(c.button(0,md::Button::Shift,false,t+.05));snapshot();};
        const auto step=[](int n){return md::Button(6+n);};
        shifted(step(1),1);assert(snap.tracks[0].muted==1);
        shifted(md::Button::Track,2);assert(c.view(0,2.1).window==1&&c.view(0,2.1).mute_mode==0);
        shifted(md::Button::Track,2.2);assert(c.view(0,2.3).window==1&&c.view(0,2.3).mute_mode==1);
        press(step(1),3);press(step(2),3.1);assert(snap.tracks[0].muted==3&&snap.tracks[1].muted==2);
        assert(c.button(0,md::Button::Shift,true,4));press(step(2),4.1);press(step(3),4.2);assert(snap.tracks[2].muted==0&&c.view(0,4.3).pending==6);
        assert(c.button(0,md::Button::Shift,false,4.4));snapshot();assert(snap.tracks[1].muted==0&&snap.tracks[2].muted==2);
        shifted(md::Button::Track,5);assert(c.view(0,5.1).window==0);
        shifted(step(4),6);assert(snap.tracks[3].muted==2);   // the last mode is remembered
        shifted(md::Button::Track,7);assert(c.view(0,7.1).mute_mode==1);press(md::Button::Left,8);assert(c.view(0,8.1).mute_mode==0);
        press(step(1),9);assert(snap.tracks[0].muted==2);press(md::Button::No,10);assert(c.view(0,10.1).window==0);
        auto energy=[&](int control){
            md::Instrument i;i.input({md::CommandKind::Mute,0,0,control});i.input({md::CommandKind::Mute,1,0,control});i.input({md::CommandKind::Mute,2,0,control});i.input({md::CommandKind::Play});
            std::vector<float> out(44100*2);for(int n=0;n<44100;n+=256)i.render(out.data()+n*2,std::min(256,44100-n));double e=0;for(float v:out)e+=v*v;return e;
        };
        assert(energy(0)==0&&energy(1)==0);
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
    {   // TRIG E-H: conditions, retrigs, rate, micro-timing and gate modes shape the hits of a step.
        auto run=[&](auto setup,int steps_to_play){   // returns the frames at which track 0 started a note
            md::Instrument inst;
            for(int t=0;t<16;++t)for(int s=0;s<16;++s)if(inst.input({md::CommandKind::SetStep,t,s,0,0}))inst.render(nullptr,0);
            inst.input({md::CommandKind::SetStep,0,0,1,100});inst.render(nullptr,0);
            setup(inst);inst.render(nullptr,0);
            inst.input({md::CommandKind::Play});
            std::vector<unsigned> starts;std::vector<float> buf(2*64);double energy_prev=0;unsigned frame=0;
            for(int i=0;i<steps_to_play*5512/64+4;++i){
                inst.render(buf.data(),64);double e=0;for(float x:buf)e+=double(x)*x;
                if(e>1e-9&&energy_prev<=1e-9)starts.push_back(frame);energy_prev=e;frame+=64;
            }
            return starts;
        };
        auto bump=[&](md::Instrument& inst,int control,int n,int value=1){for(int i=0;i<n;++i){inst.input({md::CommandKind::TriggerBase,0,0,control,value});inst.render(nullptr,0);}};
        auto plain=run([](md::Instrument&){},2);
        assert(!plain.empty());
        // REST: nothing plays. GATE moves one option (of 4) per detent: NOTE -> EACH -> HOLD -> REST.
        auto rest=run([&](md::Instrument& i){bump(i,7,3);},2);assert(rest.empty());
        // COND 1ST/N1ST: 16 steps later (second pass) only N1ST plays. Here: N1ST on the first pass is silent.
        auto n1st=run([&](md::Instrument& i){bump(i,3,17);},2);assert(n1st.empty());
        // RTRG 4 pulses with GATE EACH and RATE 1/16: four separate onsets, one step apart (retrigs run on past the step).
        auto energy_of=[&](auto setup){md::Instrument inst;
            for(int t=0;t<16;++t)for(int s=0;s<16;++s)if(inst.input({md::CommandKind::SetStep,t,s,0,0}))inst.render(nullptr,0);
            inst.input({md::CommandKind::SetStep,0,0,1,100});inst.render(nullptr,0);setup(inst);inst.render(nullptr,0);inst.input({md::CommandKind::Play});
            std::vector<float> buf(2*512);std::vector<double> per_step;double e=0;unsigned n=0;
            for(int i=0;i<4*5512/512+2;++i){inst.render(buf.data(),512);for(float x:buf)e+=double(x)*x;n+=512;if(n>=5512){per_step.push_back(e);e=0;n-=5512;}}
            return per_step;};
        auto base=energy_of([](md::Instrument&){});
        auto eachr=energy_of([&](md::Instrument& i){bump(i,7,1);bump(i,4,3);});   // EACH, 4 pulses
        assert(eachr.size()>=4&&base.size()>=4);
        assert(base[1]<base[0]*.5);                         // a single hit has decayed by the second step...
        assert(eachr[1]>base[1]*1.5&&eachr[3]>base[3]*1.5); // ...but retrigs keep hitting in steps 2 and 4
        // MICR later (+): the onset moves later than the plain one.
        auto late=run([&](md::Instrument& i){bump(i,6,40);},2);assert(!late.empty()&&late[0]>plain[0]+500);
    }
}
