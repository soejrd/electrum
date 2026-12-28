// Presses the panel's buttons and checks what plays, what the screen shows and which
// lights are on. The Seed's session and player run here unchanged. With a file name it
// also writes the screens as one PGM picture.
#include "../seed/panel-beat/beat_player.h"
#include "../seed/instrument/player.h"
#include "../seed/instrument/session.h"
#include "fake_flash.h"
extern "C" {
#include "../../simulator/display/source.h"
}
#undef NDEBUG
#include <cstdlib>
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>
enum { SHIFT=17,TRACK,PATTERN,FILL,PERFORM,TRIGGER,SYNTH,FILTER,FX,MOD,SETTING,LEFT=32,DOWN,RIGHT,YES,UP,NO,PLAY=42,STOP,RECORD };
static std::vector<std::vector<std::uint8_t>> pictures;
struct Panel {
    std::shared_ptr<FakeFlash> flash;
    std::vector<float> delay=std::vector<float>(InstrumentPlayer::Sends::delay_floats),reverb=std::vector<float>(InstrumentPlayer::Sends::reverb_floats);
    std::unique_ptr<SoundGrid::Slow> slow=std::make_unique<SoundGrid::Slow>();std::unique_ptr<SoundGrid::Fast> fast=std::make_unique<SoundGrid::Fast>();
    std::unique_ptr<InstrumentPlayer> player=std::make_unique<InstrumentPlayer>(*slow,*fast);
    std::unique_ptr<PanelInstrument::Memory> memory=std::make_unique<PanelInstrument::Memory>();
    std::unique_ptr<PanelSession> session;
    std::uint64_t switches=0;double now=1;float peak=0;
    explicit Panel(std::shared_ptr<FakeFlash> f=std::make_shared<FakeFlash>()):flash(std::move(f)){player->init(delay.data(),reverb.data());session=std::make_unique<PanelSession>(*memory,player->own,*flash);session->init();run(.01);}
    void run(double seconds){ // the main loop and the audio callback
        for(const double end=now+seconds;now<end;now+=64/44100.){
            session->held(switches,now);session->tick(player->playhead(),now);
            player->request({session->instrument().playing(),std::uint8_t(session->volume()),std::uint16_t(session->instrument().look().tempo),std::uint8_t(session->volume_part())});
            float l[64],r[64];player->render(l,r,64);for(float x:l)peak=std::max(peak,std::fabs(x));
        }
    }
    void down(int sw){switches|=1ull<<sw;run(.02);}
    void up(int sw){switches&=~(1ull<<sw);run(.02);}
    void tap(int sw){down(sw);run(.03);up(sw);}
    void with(int modifier,int sw){down(modifier);tap(sw);up(modifier);}
    unsigned hits(double seconds){const unsigned before=player->hits();run(seconds);return player->hits()-before;}
    double bar()const{return 240./session->instrument().look().tempo;}
    std::vector<std::uint8_t> lights(){std::vector<std::uint8_t> x(LINK_LIGHT_BYTES);session->lights(x.data(),now);return x;}
    std::vector<std::uint8_t> screen(){
        std::vector<std::uint8_t> x(LINK_SCREEN_BYTES),image(1024);session->screen(x.data(),now);
        assert(md_source_render(x.data(),image.data())>=0);pictures.push_back(image);return x;
    }
    int view(){return screen()[40];}
    unsigned trigs(int track){unsigned m=0;for(int s=0;s<16;++s)m|=unsigned(session->instrument().look().tracks[track].steps[s].trig)<<s;return m;}
};
static int machine(const char* name){for(int i=0;i<md::machine_count;++i)if(!std::strcmp(md::machine_names[i],name))return i;assert(false);return -1;}
static void neutral(md::TrackSnapshot& k){for(unsigned g=0;g<SoundGrid::pages;++g)std::copy_n(md::track_defaults[g].begin(),8,SoundGrid::base_of(k,g));std::copy_n(md::trigger_defaults.begin(),8,k.trigger_base);}
static void neutral(md::InstrumentSnapshot& p){for(unsigned g=0;g<md::global_page_count;++g)std::copy_n(md::master_page_defaults[g].begin(),8,p.master_base[g]);std::memset(p.master_locks,-1,sizeof p.master_locks);}
// The sixteen usual voices sound exactly as in the beat player this one came from.
static void compare_with_beat_player(){
    std::vector<float> memory[4];for(int i=0;i<4;++i)memory[i].resize(i&1?std::max(BenchSends::reverb_floats,InstrumentPlayer::Sends::reverb_floats):std::max(BenchSends::delay_floats,InstrumentPlayer::Sends::delay_floats));
    auto old=std::make_unique<BeatPlayer>();assert(old->init(memory[0].data(),memory[1].data()));
    auto slow=std::make_unique<SoundGrid::Slow>();auto fast=std::make_unique<SoundGrid::Fast>();auto mine=std::make_unique<InstrumentPlayer>(*slow,*fast);mine->init(memory[2].data(),memory[3].data());
    auto p=std::make_unique<md::InstrumentSnapshot>();std::memset(static_cast<void*>(p.get()),0,sizeof *p);neutral(*p);
    for(int t=0;t<16;++t){
        const char* const name=BeatPlayer::suffixes[BeatPlayer::own_voice(unsigned(t))];
        auto& k=p->tracks[t];k.machine=machine(name);std::copy_n(md::machine_defaults[k.machine],8,k.source_base);
        neutral(k);
        for(auto& s:k.steps)md::clear_step(s);
    }
    p->timing=md::default_timing();mine->own.sounds[mine->own.live_side()].timing.write(p->timing);
    assert(mine->own.load(mine->own.live_side(),*p));
    for(int t=0;t<16;++t){     // as the engine of the beat player starts them
        md::Controls middle,base;middle.fill(64);for(int c=0;c<8;++c)base[c]=std::uint8_t(p->tracks[t].source_base[c]);
        auto& m=*mine->own.sounds[mine->own.live_side()].voice[t].load()->machine;m.reset();m.set_base(middle);m.set_base(base);
    }
    float worst=0,peak=0;
    for(int b=0;b<4000;++b){
        const bool play=b<3000;
        if(b==400)for(int t=0;t<16;++t)for(int s=0;s<16;++s)if((s*7+t*3)%5==0){old->own.now().velocity[t][s]=std::uint8_t(60+t+s);mine->own.now().velocity[t][s]=std::uint8_t(60+t+s);}
        old->request({std::uint8_t(play?BeatPlayer::own_beat:0),7,133});mine->request({play,7,133});
        float a[2][64],c[2][64];old->render(a[0],a[1],64);mine->render(c[0],c[1],64);
        for(int i=0;i<64;++i)for(int s=0;s<2;++s){worst=std::max(worst,std::fabs(a[s][i]-c[s][i]));peak=std::max(peak,std::fabs(a[s][i]));}
    }
    std::printf("against the beat player: peak %.3f, largest difference %g\n",peak,worst);
    assert(old->hits()==mine->hits()&&peak>.1f&&worst<1e-5f);
}
// DRIVE of the FX page sounds: on the track, as a lock on one step, and with a preset lock.
static void drive_sounds(){
    enum { Off,Base,Lock,Preset };
    const auto render=[](int what,int type,bool second){
        std::vector<float> delay(InstrumentPlayer::Sends::delay_floats),reverb(InstrumentPlayer::Sends::reverb_floats);
        auto slow=std::make_unique<SoundGrid::Slow>();auto fast=std::make_unique<SoundGrid::Fast>();auto q=std::make_unique<InstrumentPlayer>(*slow,*fast);q->init(delay.data(),reverb.data());
        auto p=std::make_unique<md::InstrumentSnapshot>();std::memset(static_cast<void*>(p.get()),0,sizeof *p);neutral(*p);auto pool=std::make_unique<SoundPool>();
        for(auto& k:p->tracks){k.machine=machine("EFM_BD");std::copy_n(md::machine_defaults[k.machine],8,k.source_base);neutral(k);for(auto& s:k.steps)md::clear_step(s);}
        auto& k=p->tracks[0];
        if(what==Preset){PackedSound s;std::memset(&s,0,sizeof s);auto other=k;other.extra_base[0][1]=127;other.extra_base[0][6]=type;pack(other,s);k.steps[0].sound=std::int16_t(pool->add(s));}
        if(what==Base){k.extra_base[0][1]=127;k.extra_base[0][6]=type;}
        if(what==Lock){k.steps[0].extra_locks[0][1]=127;k.steps[0].extra_locks[0][6]=std::int8_t(type);}
        assert(q->own.load(q->own.live_side(),*p,pool.get()));p->timing=md::default_timing();q->own.sounds[q->own.live_side()].timing.write(p->timing);auto& now=q->own.now();for(auto& t:now.velocity)for(auto& v:t)v=0;now.velocity[0][0]=now.velocity[0][8]=100;
        q->request({true,7,120});std::vector<float> out;
        for(int b=0;b<1378;++b){float l[64],r[64];q->render(l,r,64);if((b>=689)==second)out.insert(out.end(),l,l+64);}   // steps 0 to 7, or 8 to 15
        return out;
    };
    const auto apart=[](const std::vector<float>& a,const std::vector<float>& b){float d=0;for(std::size_t i=0;i<a.size();++i)d=std::max(d,std::fabs(a[i]-b[i]));return d;};
    const auto dry=render(Off,0,false),later=render(Off,0,true);
    for(int type=0;type<4;++type){
        const auto base=render(Base,type,false);
        assert(apart(base,dry)>.02f&&apart(render(Base,type,true),later)>.02f);
        assert(apart(render(Lock,type,false),base)<1e-6f&&apart(render(Preset,type,false),base)<1e-6f);
        assert(apart(render(Lock,type,true),later)<.02f&&apart(render(Preset,type,true),later)<.02f);  // only the echoes still differ
    }
}
// Too much to do: every track stops being calculated, so that the main loop gets its time back, and they return by themselves.
static void overload(){
    Panel p;p.tap(PLAY);p.run(p.bar());assert(p.player->sounding(0)>=0);
    for(int i=0;i<300;++i)p.player->spent(1.3f);
    assert(p.player->relief()==32);p.run(.05);
    for(unsigned t=0;t<16;++t)assert(p.player->sounding(t)<0);
    assert(p.hits(p.bar())==0);
    for(int i=0;i<40000;++i)p.player->spent(.2f);
    assert(p.player->relief()==0&&p.hits(p.bar())>0);
    for(unsigned t=0;t<16;++t)assert(p.player->sounding(t)>=0);
}
// The knobs turn the values of the page they are on, and their pushes are switches 45 to 53.
static void knobs(){
    Panel p;const auto& k=p.session->instrument().look().tracks[0];
    assert(k.machine==machine("TRX_B2")&&md::fine_controls[k.machine]>>3&1);           // what a new project starts with
    p.session->input({md::CommandKind::AssignMachine,0,0,0,machine("TRX_BD")});p.tap(1);p.tap(SYNTH);
    const auto exact=[&](int c){return k.source_base[c]*100+k.source_fine[c];};
    const auto turn=[&](int control,int clicks,double gap){for(int i=0;i<std::abs(clicks);++i){p.now+=gap;p.session->encoder(control,clicks>0?1:-1,p.now);}};
    // From the bottom: what so many clicks do at that speed, in hundredths.
    const auto travel=[&](int control,int clicks,double gap,bool push){
        turn(control,-400,.02);assert(exact(control)==0);
        const std::uint64_t held=push?1ull<<(45+control):0;p.now+=.6;p.session->held(held,p.now);
        turn(control,clicks,gap);p.session->held(0,p.now);return exact(control);
    };
    assert(travel(3,100,.6,false)==100);                      // very slowly a hundredth each, and the screen shows it
    assert(p.screen()[6]==3&&p.screen()[5]==1&&p.screen()[91]==1);
    assert(travel(3,3,.6,false)==3&&p.screen()[5]==0&&p.screen()[91]==4);
    assert(travel(3,10,.25,false)>10&&travel(3,10,.25,false)<100&&travel(3,10,.16,false)>travel(3,10,.25,false));
    const int calm=travel(3,12,.1,false),brisk=travel(3,12,.04,false),quick=travel(3,12,.02,false);
    assert(calm>600&&calm<1200&&brisk>1800&&brisk<5000&&quick>5000&&quick>brisk);
    assert(travel(3,12,.12,true)==4800);
    turn(3,200,.02);assert(exact(3)==12700);
    // KNOB SPEED: OFF is one step a click at any speed; more is steeper.
    const auto level=[&](int n){p.session->panel_look(4,0,4,0,n);};
    level(0);assert(travel(3,12,.02,false)==1200&&travel(3,12,.6,false)==1200);
    level(9);assert(travel(3,12,.02,false)>quick);level(5);
    // Whole steps by the arrows keep the hundredths, except at the ends.
    travel(0,3,.6,false);p.with(SHIFT,UP);
    assert(exact(0)==103);
    // A list never speeds up and stays whole; a page of the track takes hundredths.
    p.tap(TRIGGER);
    const auto list=[&](double gap){turn(3,-200,.2);const int start=k.trigger_base[3];p.now+=.6;turn(3,4,gap);return int(k.trigger_base[3])-start;};
    {const int slow=list(.2);assert(slow>0&&list(.012)==slow);}
    p.tap(FILTER);turn(2,-60,.2);{const int c=p.screen()[30];p.now+=.6;turn(2,3,.6);assert(p.screen()[30]==c&&p.screen()[91]==4);}
    // A step that is held takes a lock with hundredths and leaves the value of the track alone.
    p.tap(SYNTH);travel(3,3,.6,false);p.tap(RECORD);p.down(1);turn(3,2,.6);
    assert(k.steps[0].source_locks[3]==0&&k.steps[0].source_lock_fine[3]==5&&exact(3)==3&&p.screen()[91]==6);p.up(1);p.tap(RECORD);
    // The other pages the same: the base, a lock, the mixer, the pages all tracks share; SHIFT and lists turn whole steps.
    {const auto& look=p.session->instrument().look();
     const auto slow=[&](int control,int clicks){p.now+=.6;turn(control,clicks,.6);};
     p.tap(FILTER);p.now+=1;slow(2,3);const int place=md::filter_controls[2];assert(k.page_fine[0][place]>0&&p.screen()[91]==1+k.page_fine[0][place]);
     p.tap(47);assert(k.page_fine[0][place]==0&&k.filter_base[place]==md::track_defaults[0][std::size_t(place)]&&p.screen()[91]==1);
     p.tap(RECORD);p.down(2);slow(2,2);assert(k.steps[1].filter_locks[place]>=0&&k.steps[1].page_lock_fine[0][place]==2&&k.page_fine[0][place]==0&&p.screen()[91]==3);p.up(2);p.tap(RECORD);
     const auto send=[&](md::CommandKind kind,int track,int control,int value){return p.session->input({kind,track,0,control,value});};
     assert(send(md::CommandKind::FxFine,5,48,-150)&&look.tracks[5].extra_base[3][0]==98&&look.tracks[5].page_fine[6][0]==50);
     assert(send(md::CommandKind::FxBase,5,48,1)&&look.tracks[5].extra_base[3][0]==99&&look.tracks[5].page_fine[6][0]==50);
     assert(send(md::CommandKind::MasterFine,0,3*8+1,33)&&look.master_base[3][1]==72&&look.master_fine[3][1]==33);
     assert(send(md::CommandKind::MasterFineLock,0,3*8+1,33)&&look.master_locks[0][3][1]==72&&look.master_lock_fine[0][3][1]==66);
     assert(send(md::CommandKind::FxFine,0,48,99999)&&look.tracks[0].extra_base[3][0]==127&&look.tracks[0].page_fine[6][0]==0);
     // AMP SPEED: from a synced speed to the nearest free one, then by hundredths, not below the slowest synced one.
     assert(k.amp_base[4]<9&&send(md::CommandKind::FxFine,0,20,3)&&k.amp_base[4]>=9&&k.page_fine[2][4]==0);
     assert(send(md::CommandKind::FxFine,0,20,3)&&k.page_fine[2][4]==3&&send(md::CommandKind::FxFine,0,20,-99999)&&k.amp_base[4]>9&&k.page_fine[2][4]==0);
     p.session->input({md::CommandKind::ResetValue,0,0,20,int(md::CommandKind::FxBase)});assert(k.amp_base[4]<9);
     p.tap(SYNTH);}
    // A click sets a value back; a push that was turned, a long one and one with a step held do not.
    const int home=md::machine_defaults[k.machine][3]*100;
    travel(3,7,.04,false);assert(exact(3)!=home);p.tap(48);assert(exact(3)==home&&p.screen()[6]==3);
    {travel(3,5,.12,true);const int at=exact(3);assert(at==2000);p.down(48);turn(3,1,.6);p.up(48);assert(exact(3)>at);
     const int now=exact(3);p.down(48);p.run(.8);p.up(48);assert(exact(3)==now);
     p.tap(RECORD);p.down(2);p.tap(48);p.up(2);p.tap(RECORD);assert(exact(3)==now);p.tap(48);assert(exact(3)==home);}
    p.tap(TRIGGER);turn(1,-9,.2);assert(k.trigger_base[1]<100);p.tap(46);assert(k.trigger_base[1]==100);
    for(int page:{FILTER,FILTER,FX,MOD,MOD}){p.tap(page);const auto was=p.screen();std::array<int,8> a{};
        for(int c=0;c<8;++c)p.tap(45+c);
        const auto rest=p.screen();for(int c=0;c<8;++c)a[c]=rest[28+c];
        for(int c=0;c<8;++c){turn(c,-9,.2);turn(c,4,.2);}
        for(int c=0;c<8;++c)p.tap(45+c);
        const auto back=p.screen();for(int c=0;c<8;++c)assert(back[28+c]==a[c]);assert(was[40]==back[40]);}
    p.tap(SYNTH);
    const auto trigs=p.trigs(0);for(int sw=45;sw<=53;++sw)p.tap(sw);
    assert(p.trigs(0)==trigs&&!p.session->instrument().playing());
    p.session->restarted(p.now);assert(p.screen()[99]!=34);p.run(4.2);assert(p.screen()[99]==34);p.run(2);assert(p.screen()[99]!=34);
}
// Which controls of the machines take hundredths, measured against core/fine_controls.h: from a few places of the knob,
// with the others at their defaults, low and high, because some do nothing until another is turned up.
static void fractions(){
    for(int id=0;id<md::machine_count;++id){
        const bool md_voice=SoundGrid::is_md_voice(id);
        const std::size_t bytes=md_voice?md::EfmBd::required_bytes(md::machine_names[id]):0;
        std::vector<std::max_align_t> room(bytes/sizeof(std::max_align_t)+1);
        const auto render=[&](int control,int value,int others,int cents){
            std::fill(room.begin(),room.end(),std::max_align_t{});
            std::unique_ptr<md::Machine> made;
            if(md_voice)made=std::make_unique<md::EfmBd>(room.data(),room.size()*sizeof(std::max_align_t),md::machine_names[id]);
            else if(id==2)made=std::make_unique<md::FmStat>();
            else if(id==md::bohm_index)made=std::make_unique<md::BohmKick>();
            else if(id>=md::tr808_first)made=std::make_unique<md::Tr808>(id-md::tr808_first);
            else made=std::make_unique<md::MonoSynth>(md::mono_models[id]);
            md::Machine& v=*made;v.reset();
            md::Controls base;for(int c=0;c<8;++c)base[c]=std::uint8_t(others<0?md::machine_defaults[id][c]:others);
            base[control]=std::uint8_t(value);md::Controls fine{};fine[control]=std::uint8_t(cents);
            v.set_fine(fine);v.set_base(base);
            std::vector<float> x(8192);md::Hit h;h.lock_mask=255;h.locks=base;v.note_on(h,base);
            for(unsigned i=0;i<x.size();i+=64)v.render(&x[i],64);
            return x;
        };
        unsigned heard=0;
        for(int c=0;c<8;++c)for(int others:{-1,40,90})for(int value:{20,60,100})if(!(heard>>c&1)){
            const auto a=render(c,value,others,0),b=render(c,value,others,50);
            for(float y:b)assert(std::isfinite(y));
            if(a!=b)heard|=1u<<c;
        }
        if(heard!=md::fine_controls[id])std::printf("fine_controls: %s measured 0x%02X\n",md::machine_names[id],heard);
        assert(std::getenv("ELECTRUM_MEASURE")||heard==md::fine_controls[id]);
    }
}
// Every other page sounds as well, on the track and as a lock on one step; at the neutral settings nothing changes.
struct Sound { std::vector<float> left,right; };
static float power(const std::vector<float>& x,std::size_t from=0,std::size_t to=~std::size_t(0)){double e=0;to=std::min(to,x.size());for(std::size_t i=from;i<to;++i)e+=double(x[i])*x[i];return float(std::sqrt(e/double(to-from)));}
static float roughness(const std::vector<float>& x){double e=0;for(std::size_t i=1;i<x.size();++i)e+=double(x[i]-x[i-1])*(x[i]-x[i-1]);return float(std::sqrt(e/double(x.size())))/power(x);}
template<class Set> static Sound play(Set set,float seconds=2,const char* name="TRX_CP",float load=0){
    std::vector<float> delay(InstrumentPlayer::Sends::delay_floats),reverb(InstrumentPlayer::Sends::reverb_floats);
    auto slow=std::make_unique<SoundGrid::Slow>();auto fast=std::make_unique<SoundGrid::Fast>();auto q=std::make_unique<InstrumentPlayer>(*slow,*fast);q->init(delay.data(),reverb.data());
    auto p=std::make_unique<md::InstrumentSnapshot>();std::memset(static_cast<void*>(p.get()),0,sizeof *p);neutral(*p);p->timing=md::default_timing();
    for(auto& k:p->tracks){k.machine=machine(name);std::copy_n(md::machine_defaults[k.machine],8,k.source_base);neutral(k);for(auto& s:k.steps)md::clear_step(s);}
    set(*p);
    const unsigned side=q->own.live_side();assert(q->own.load(side,*p));q->own.sounds[side].timing.write(p->timing);
    auto& now=q->own.now();now.velocity[0][0]=now.velocity[0][8]=100;q->request({true,7,120});
    Sound out;
    for(int b=0;b<int(seconds*44100/64);++b){
        float l[64],r[64];q->render(l,r,64);q->spent(load);for(float x:l)assert(std::isfinite(x));
        out.left.insert(out.left.end(),l,l+64);out.right.insert(out.right.end(),r,r+64);
    }
    return out;
}
static void pages_sound(){
    enum { Filter,Resonator,Amp,Fx,Lfo1,Lfo2,Level };
    using P=md::InstrumentSnapshot;
    const auto set=[](int page,std::initializer_list<std::array<int,2>> v){std::vector<std::array<int,2>> list(v);return [page,list](P& p){for(const auto& c:list)SoundGrid::base_of(p.tracks[0],unsigned(page))[c[0]]=c[1];};};
    const auto lock=[](int page,std::initializer_list<std::array<int,2>> v){std::vector<std::array<int,2>> list(v);return [page,list](P& p){for(const auto& c:list)SoundGrid::lock_of(p.tracks[0].steps[8],unsigned(page))[c[0]]=std::int8_t(c[1]);};};
    const auto shared=[](int page,std::initializer_list<std::array<int,2>> v){std::vector<std::array<int,2>> list(v);return [page,list](P& p){for(const auto& c:list)p.master_base[page][c[0]]=c[1];};};
    const auto apart=[](const Sound& a,const Sound& b,std::size_t from,std::size_t to){float d=0;for(std::size_t i=from;i<to;++i)d=std::max({d,std::fabs(a.left[i]-b.left[i]),std::fabs(a.right[i]-b.right[i])});return d;};
    const std::size_t half=44100-64,end=88000;           // step 9 is one second in
    const Sound dry=play([](P&){});
    // Low-pass: duller; high-pass: thinner and rougher. A lock leaves the first half as it was.
    const Sound low=play(set(Filter,{{1,60}})),high=play(set(Filter,{{0,90}}));
    assert(roughness(low.left)<.6f*roughness(dry.left)&&roughness(high.left)>1.1f*roughness(dry.left));
    const Sound locked=play(lock(Filter,{{1,60}}));
    assert(apart(locked,dry,0,half)==0&&apart(locked,dry,half,end)>.01f&&apart(locked,low,half+2000,half+6000)<.1f);
    assert(apart(play(set(Filter,{{0,40},{1,20},{6,110},{4,0},{5,60}})),play(set(Filter,{{0,40},{1,20}})),0,end)>.01f);        // the envelope moves it
    for(int type=1;type<=4;++type)assert(apart(play(set(Resonator,{{0,type},{3,100}})),dry,0,end)>.02f);
    // AMP: decay, pan, volume. LEVEL and the sends.
    assert(power(play(set(Amp,{{1,20}})).left,4000,20000)<.7f*power(dry.left,4000,20000));
    const Sound panned=play(set(Amp,{{6,0}}));assert(power(panned.right,0,1400)<.02f*power(panned.left,0,1400)&&power(panned.left,0,1400)>1.2f*power(dry.left,0,1400));   // before the echoes
    assert(std::fabs(power(play(set(Level,{{0,50}})).left)/power(dry.left)-.5f)<.03f&&power(play(set(Level,{{0,0}})).left)==0);
    const Sound echo=play(set(Fx,{{3,127}})),room=play(set(Fx,{{4,127}}));
    assert(power(echo.left,20000,30000)>1.5f*power(dry.left,20000,30000)&&power(room.left,20000,30000)>1.5f*power(dry.left,20000,30000));
    assert(apart(play(lock(Level,{{0,30}})),dry,0,half)==0&&power(play(lock(Level,{{0,0}})).left,half+200,half+5000)<.5f*power(dry.left,half+200,half+5000));
    // LFOs: on the pan it goes from side to side; on a SOURCE control and on the filter it is heard.
    const auto lfo=[&](int to){return [to](P& p){int (&v)[8]=p.tracks[0].extra_base[1];v[0]=127;v[1]=6;v[3]=to;v[7]=127;};};
    const Sound swept=play(lfo(31));assert(apart({swept.left,swept.left},{swept.right,swept.right},0,end)>.02f);
    for(int to:{1,9,10,33,34,38})assert(apart(play(lfo(to),2,"TRX_BD"),play([](P&){},2,"TRX_BD"),0,end)>.002f);
    assert(apart(play([](P& p){int (&v)[8]=p.tracks[0].extra_base[1];v[0]=127;v[1]=6;v[3]=17;v[7]=127;p.tracks[0].resonator_base[3]=127;}),play([](P& p){p.tracks[0].resonator_base[3]=127;}),0,end)>.01f);
    assert(play([](P& p){p.tracks[0].extra_base[1][3]=31;}).left==dry.left);        // depth nought
    // The shared pages, and a lock on one of them.
    assert(std::fabs(power(play(shared(0,{{0,50}})).left)/power(dry.left)-.5f)<.05f);
    assert(apart(play(shared(0,{{1,100}})),dry,0,end)>.02f&&apart(play(shared(1,{{0,30},{7,127}})),dry,0,end)>.01f);
    assert(apart(play(shared(2,{{0,12}})),dry,0,end)>.002f&&apart(play(shared(3,{{1,120}})),dry,0,end)>.002f);
    const Sound turned=play([](P& p){p.master_locks[8][0][0]=20;});assert(apart(turned,dry,0,half)==0&&power(turned.left,half+100,half+5000)<.4f*power(dry.left,half+100,half+5000));
    // Too much work: the filters go first, then whole tracks, and it all comes back.
    assert(apart(play(set(Filter,{{1,60}}),2,"TRX_CP",.95f),dry,half,end)<.25f);
    assert(power(play([](P&){},2,"TRX_CP",.95f).left,half,end)<.05f*power(dry.left,half,end));
    assert(play([](P&){},2,"TRX_CP",.8f).left==dry.left);
}
// Every value of the other pages that shows hundredths is heard to have them, as a value of the track and as a lock alike.
static void page_fractions(){
    using P=md::InstrumentSnapshot;
    const auto lively=[](P& p){          // all stages at work
        auto& k=p.tracks[0];const int page[7][8]={{30,60,40,50,40,60,90,60},{1,55,60,60,60,60,60,60},{50,90,0,50,70,60,50,100},{40,60,50,50,50,50,0,40},{90,3,50,9,1,40,1,100},{110,6,40,31,0,40,1,100},{80}};
        for(int g=0;g<7;++g)for(int c=0;c<8;++c)SoundGrid::base_of(k,unsigned(g))[c]=page[g][c];
        const int shared[4][8]={{80,60},{60,40,40,60,3,0,30,90},{6,1,90,60,20,40,60,90},{40,60,60,60,20,40,90,90}};
        for(int g=0;g<4;++g)std::copy_n(shared[g],8,p.master_base[g]);
    };
    const auto apart=[](const Sound& a,const Sound& b){return a.left!=b.left||a.right!=b.right;};
    const float time=1.3f;const Sound plain=play(lively,time);
    int count=0;
    for(int g=0;g<7;++g)for(int c=0;c<8;++c)if(md::fx_fine(g,c)){
        // The chorus models have their own controls: whichever model hears it.
        bool heard=false;
        for(int model=1;model<=(g==1?4:1)&&!heard;++model){
            const auto with=[&](int part){return play([&](P& p){lively(p);p.tracks[0].resonator_base[0]=model;p.tracks[0].page_fine[g][c]=std::int8_t(part);},time);};
            heard=apart(with(50),model==1?plain:with(0));
        }
        if(!heard)std::printf("page %d control %d: a fraction is not heard\n",g,c);
        assert(heard);++count;
        const auto locked=play([&](P& p){lively(p);auto& k=p.tracks[0];const int v=SoundGrid::base_of(k,unsigned(g))[c];SoundGrid::base_of(k,unsigned(g))[c]=v+5>127?v-5:v+5;
            for(auto& s:k.steps){SoundGrid::lock_of(s,unsigned(g))[c]=std::int8_t(v);s.page_lock_fine[g][c]=50;}},time);
        const auto base=play([&](P& p){lively(p);p.tracks[0].page_fine[g][c]=50;},time);
        assert(!apart(locked,base));
    }
    for(int g=0;g<4;++g)for(int c=0;c<8;++c)if(md::master_fine(g,c)&&(g||c<2)){
        const auto base=play([&](P& p){lively(p);p.master_fine[g][c]=50;},time);
        if(!apart(base,plain))std::printf("shared page %d control %d: a fraction is not heard\n",g,c);
        assert(apart(base,plain));++count;
        const auto locked=play([&](P& p){lively(p);for(auto& s:p.master_locks)s[g][c]=std::int8_t(p.master_base[g][c]);for(auto& s:p.master_lock_fine)s[g][c]=50;},time);
        assert(!apart(locked,base));
    }
    std::printf("hundredths on %d values of the other pages\n",count);
}
// The punch-in effects: a kick on the beat and a hat between, a key held from `from` to `to`.
struct Take { Sound sound;unsigned hits=0; };
static Take punch(unsigned keys,double from=1.03,double to=2,double seconds=4,bool hats=true){
    std::vector<float> delay(InstrumentPlayer::Sends::delay_floats),reverb(InstrumentPlayer::Sends::reverb_floats);
    auto slow=std::make_unique<SoundGrid::Slow>();auto fast=std::make_unique<SoundGrid::Fast>();auto q=std::make_unique<InstrumentPlayer>(*slow,*fast);q->init(delay.data(),reverb.data());
    auto p=std::make_unique<md::InstrumentSnapshot>();std::memset(static_cast<void*>(p.get()),0,sizeof *p);neutral(*p);p->timing=md::default_timing();
    for(int t=0;t<16;++t){auto& k=p->tracks[t];k.machine=machine(t?"TRX_CH":"TRX_BD");std::copy_n(md::machine_defaults[k.machine],8,k.source_base);neutral(k);for(auto& x:k.steps)md::clear_step(x);}
    const unsigned side=q->own.live_side();assert(q->own.load(side,*p));q->own.sounds[side].timing.write(p->timing);
    auto& now=q->own.now();for(int i=0;i<16;i+=4){now.velocity[0][i]=100;if(hats)now.velocity[1][i+2]=100;}
    q->request({true,7,120});
    Take out;unsigned before=0;
    for(int b=0;b<int(seconds*44100/64);++b){
        const double at=b*64/44100.;const bool on=at>=from&&at<to;q->own.punch=std::uint16_t(on?keys:0);
        if(at<from)before=q->hits();
        float l[64],r[64];q->render(l,r,64);for(float x:l)assert(std::isfinite(x)&&std::fabs(x)<=1);
        if(on)out.hits=q->hits()-before;
        out.sound.left.insert(out.sound.left.end(),l,l+64);out.sound.right.insert(out.sound.right.end(),r,r+64);
    }
    return out;
}
static void punch_ins(){
    using P=md::PunchFx;const Take dry=punch(0);const auto& d=dry.sound.left;
    const auto at=[](double t){return std::size_t(t*44100);};
    const auto far=[&](const std::vector<float>& x,double from,double to){float m=0;for(std::size_t i=at(from);i<std::min({at(to),x.size(),d.size()});++i)m=std::max(m,std::fabs(x[i]-d[i]));return m;};
    for(int k=0;k<P::key_count;++k){
        const Take t=punch(P::bit(k));const auto& x=t.sound.left;
        std::printf("punch %2d: before %g, held %g, after %g, last second %g, hits %u of %u\n",k,far(x,0,1.02),far(x,1.04,2),far(x,2.3,3),far(x,3,4),t.hits,dry.hits);
        assert(far(x,0,1.02)==0&&far(x,1.04,2)>.02f);
        if(k<=P::HighPass||k==P::OctUp||k==P::Crush)assert(far(x,2.7,4)<1e-4f&&t.hits==dry.hits);       // the beat went on underneath
        else assert(std::fabs(power(x,at(3),at(4))/power(d,at(3),at(4))-1)<.1f);
    }
    // REPEAT: the piece from the last line of the grid, again and again.
    const double lengths[4]={.25,.125,.0625,.25/3};
    for(int k=0;k<4;++k){
        const auto x=punch(P::bit(k),1.03,3).sound.left;const long n=std::lround(lengths[k]*44100);const std::size_t start=std::size_t(std::llround(std::floor(1.03/lengths[k])*lengths[k]*44100));
        float worst=0;for(std::size_t i=start+std::size_t(n)*2;i<at(2.9);++i)worst=std::max(worst,std::fabs(x[i]-x[i-std::size_t(n)]));
        std::printf("repeat %d: difference between turns %g\n",k,worst);assert(worst<2e-3f);
    }
    {   // Just before the beat it waits for the beat; it also holds for longer than the memory of the mix is.
        const auto early=punch(P::bit(P::Repeat8),.97,2).sound.left;assert(far(early,0,1.2)<1e-3f);
        const auto x=punch(P::bit(P::Repeat8),1.03,18,19).sound.left;const std::size_t n=11025;
        assert(power(x,at(16),at(17))>.5f*power(x,at(3),at(4)));for(std::size_t i=at(16);i<at(17);++i)assert(std::fabs(x[i]-x[i-n])<2e-3f);
    }
    {   // REVERSE: what was just heard, backwards. TAPE: slower and slower within a beat, then silence.
        const auto x=punch(P::bit(P::Reverse)).sound.left;const std::size_t press=std::size_t(std::ceil(1.03*44100/64))*64;float worst=0;
        for(std::size_t i=300;i<30000;++i)worst=std::max(worst,std::fabs(x[press+i]-d[press-1-i]));std::printf("reverse: %g\n",worst);assert(worst<2e-3f);
        assert(power(punch(P::bit(P::TapeStop)).sound.left,at(1.55),at(1.98))<1e-4f);
    }
    // Filters: which end is left.
    const float rough=roughness({d.begin()+long(at(1.2)),d.begin()+long(at(2))});
    const auto held=[&](int k){const auto x=punch(P::bit(k)).sound.left;return roughness({x.begin()+long(at(1.2)),x.begin()+long(at(2))});};
    std::printf("roughness %g low %g high %g\n",rough,held(P::LowPass),held(P::HighPass));
    assert(held(P::LowPass)<.6f*rough&&held(P::HighPass)>1.5f*rough);
    // Octaves: how often the kick's tail crosses zero.
    const auto pitch=[&](unsigned keys){const auto x=punch(keys,1.4,2.6,3,false).sound.left;float n=0;for(std::size_t i=at(2.1);i<at(2.35);++i)n+=(x[i]>0)!=(x[i-1]>0);return n;};
    const float usual=pitch(0),down=pitch(P::bit(P::OctDown)),up=pitch(P::bit(P::OctUp));std::printf("crossings %g down %g up %g\n",usual,down,up);
    assert(std::fabs(down/usual-.5f)<.2f&&up>1.6f*usual&&up<2.5f*usual);
    // DEC: the energy late in the kick. STUTTER and ARP: how many hits.
    const auto tail=[&](unsigned keys){return power(punch(keys,1.4,2.6,3,false).sound.left,at(2.15),at(2.45));};
    std::printf("tail %g short %g long %g\n",tail(0),tail(P::bit(P::DecShort)),tail(P::bit(P::DecLong)));
    assert(tail(P::bit(P::DecShort))<.2f*tail(0)&&tail(P::bit(P::DecLong))>1.2f*tail(0));
    const auto hits=[&](int k){return punch(P::bit(k),1.03,3.03,4,false).hits;};
    std::printf("hits %u %u %u\n",hits(P::Stutter8),hits(P::Stutter16),hits(P::Arp));
    assert(hits(P::Stutter8)==8&&(hits(P::Stutter16)==16||hits(P::Stutter16)==17)&&hits(P::Arp)==hits(P::Stutter16));
    for(unsigned keys=1;keys<65536;keys=keys*5+3)punch(keys,.4,1.2,1.5);          // any keys together
    // And by the buttons.
    Panel p;p.tap(PLAY);p.run(.3);p.tap(PERFORM);assert(p.screen()[45]==9);
    const auto keys=[&]{return p.player->own.punch.load();};
    p.down(2);assert(keys()==2&&p.lights()[1]==LIGHT_PLAYHEAD&&p.lights()[0]==LIGHT_DIM&&p.screen()[111]==2);p.down(16);assert(keys()==0x8002&&p.screen()[112]==0x80);p.run(.3);
    p.up(2);assert(keys()==0x8000);p.tap(PERFORM);assert(!keys()&&p.screen()[45]==0);p.up(16);assert(!keys());
    p.tap(PERFORM);p.down(1);p.tap(FILTER);assert(!keys()&&p.screen()[45]==0&&p.view()==int(md::View::Filter));p.up(1);
    const unsigned trigs=p.trigs(0);p.tap(RECORD);p.tap(PERFORM);p.tap(2);p.tap(PERFORM);assert(p.trigs(0)==trigs);
}
// LIVE RECORDING: a hit lands on the nearest step with its distance from it, and plays back when it was heard.
static void live_recording(){
    Panel p;const auto look=[&]()->const md::InstrumentSnapshot&{return p.session->instrument().look();};
    const auto hits_of=[&](int t){int n=0;for(int s=0;s<64;++s)n+=look().tracks[t].steps[s].trig!=0;return n;};
    // The first empty pattern (bank B) so that only the keys sound.
    p.tap(PLAY);p.run(.1);p.tap(STOP);p.down(PATTERN);p.tap(RIGHT);p.tap(1);p.up(PATTERN);p.run(.2);assert(hits_of(0)==0&&hits_of(3)==0);
    const double step=60./look().tempo/4;
    const auto from_start=[&](double at){while(p.player->playhead().step!=0||!p.session->instrument().playing())p.run(.001);p.run(at);};
    p.down(RECORD);p.tap(PLAY);p.up(RECORD);assert(p.session->instrument().playing()&&p.screen()[99]==31);
    {bool on=false,off=false;for(int i=0;i<20;++i){p.run(.03);const auto l=p.lights()[25];on|=l==LIGHT_RECORD;off|=l==LIGHT_OFF;}assert(on&&off);}   // it flashes
    const auto next_bar=[&]{while(p.player->playhead().step!=15)p.run(.001);while(p.player->playhead().step!=0)p.run(.001);};
    next_bar();p.run(4.25*step);
    unsigned before=p.player->hits();p.tap(1);assert(p.player->hits()==before+1&&hits_of(0)==1&&look().tracks[0].steps[4].trig);
    const int late=look().tracks[0].steps[4].trigger_locks[6];std::printf("live: a quarter step late is %d\n",late);assert(std::abs(late-96)<=4);
    // Early: on the coming step, and it does not sound twice.
    while(p.player->playhead().step!=8)p.run(.001);p.run(.75*step);before=p.player->hits();p.tap(1);assert(look().tracks[0].steps[9].trig);
    const int early=look().tracks[0].steps[9].trigger_locks[6];std::printf("live: a quarter step early is %d\n",early);assert(std::abs(early-32)<=4);
    p.run(2*step);assert(p.player->hits()==before+1);
    // The next time round both sound by themselves, as far from the step as they were played.
    next_bar();before=p.player->hits();p.run(4.15*step);assert(p.player->hits()==before);p.run(.25*step);assert(p.player->hits()==before+1);
    p.run(4.2*step);assert(p.player->hits()==before+1);p.run(.3*step);assert(p.player->hits()==before+2);
    // A key on a step that has a hit leaves that hit alone.
    next_bar();p.run(4.*step);p.tap(1);assert(look().tracks[0].steps[4].trigger_locks[6]==late&&hits_of(0)==2);
    // The last half step belongs to step one.
    while(p.player->playhead().step!=15)p.run(.001);p.run(.8*step);p.tap(3);p.run(step);assert(look().tracks[2].steps[0].trig&&look().tracks[2].steps[0].trigger_locks[6]<64);
    // RECORD held and PLAY twice: quantize.
    p.down(RECORD);p.tap(PLAY);p.tap(PLAY);p.up(RECORD);assert(p.screen()[99]==32);
    next_bar();p.run(6.3*step);p.tap(2);assert(look().tracks[1].steps[6].trig&&look().tracks[1].steps[6].trigger_locks[6]==-1);
    // NO with a key erases that track as it passes, and only that one.
    p.down(NO);p.down(1);p.run(17*step);p.up(1);p.up(NO);assert(hits_of(0)==0&&hits_of(1)==1&&hits_of(2)==1);
    // SHIFT still mutes, TRACK still selects; PLAY leaves and keeps playing; then the keys only select.
    p.with(SHIFT,2);assert(look().tracks[1].muted);p.with(SHIFT,2);p.with(TRACK,5);assert(hits_of(4)==0&&p.lights()[25]!=LIGHT_TRIG);
    p.tap(PLAY);p.run(.3);assert(p.session->instrument().playing()&&p.lights()[25]==LIGHT_OFF);p.tap(6);assert(hits_of(5)==0);
    // From live to grid recording with RECORD; STOP ends both kinds of live.
    p.down(RECORD);p.tap(PLAY);p.up(RECORD);p.tap(RECORD);p.tap(16);assert(p.lights()[25]==LIGHT_RECORD&&look().tracks[5].steps[15].trig);p.tap(RECORD);
    p.down(RECORD);p.tap(PLAY);p.up(RECORD);p.tap(STOP);p.run(.5);assert(p.lights()[25]==LIGHT_OFF);p.tap(1);assert(hits_of(0)==0);
}
int main(int argc,char** argv){
    overload();knobs();fractions();page_fractions();compare_with_beat_player();drive_sounds();pages_sound();punch_ins();live_recording();
    {   // Holding FX, the arrows turn DRIVE and TYPE of the track, or lock them on a held step; the rest stays.
        Panel p;const auto& look=[&]()->const md::InstrumentSnapshot&{return p.session->instrument().look();};
        const auto fx=[&](int t,int c){return look().tracks[t].extra_base[0][c];};
        const int tempo=look().tempo;const unsigned volume=p.session->volume();
        p.tap(3);p.down(FX);p.tap(UP);p.tap(UP);p.tap(DOWN);assert(fx(2,1)==1&&p.screen()[40]==int(md::View::Fx)&&p.screen()[6]==0&&p.screen()[5]==1);
        p.down(UP);p.run(3.5);p.up(UP);assert(fx(2,1)==127);
        for(int type:{1,2,3,3}){p.tap(RIGHT);assert(fx(2,6)==type&&p.screen()[6]==3&&p.screen()[5]==type);}
        p.down(LEFT);p.run(1.5);p.up(LEFT);assert(fx(2,6)==2);   // one for each press
        p.down(DOWN);p.run(.1);p.up(FX);p.run(1);p.up(DOWN);
        assert(fx(2,1)==126&&fx(1,1)==0&&look().tempo==tempo&&p.session->volume()==volume);
        p.tap(UP);assert(p.session->volume()==volume+1&&fx(2,1)==126);p.run(3);assert(p.screen()[6]==255);
        const unsigned trigs=p.trigs(2);p.tap(RECORD);p.down(5);p.down(FX);p.tap(UP);p.tap(RIGHT);p.up(FX);p.up(5);p.tap(RECORD);
        const auto& k=look().tracks[2];assert(k.steps[4].extra_locks[0][1]==127&&k.steps[4].extra_locks[0][6]==3&&fx(2,1)==126&&p.trigs(2)==trigs);
        p.with(SHIFT,SETTING);p.run(.1);Panel again(p.flash);const auto& kept=again.session->instrument().look().tracks[2];
        assert(kept.extra_base[0][1]==126&&kept.extra_base[0][6]==2&&kept.steps[4].extra_locks[0][1]==127);
        p.run(1);p.tap(PLAY);p.run(p.bar());p.down(FX);p.down(DOWN);p.run(4);p.up(DOWN);p.up(FX);assert(fx(2,1)==0);assert(p.session->instrument().playing());
    }
    {   // Every machine can be chosen and sounds; changing while it plays needs no gap and gives the room back.
        Panel p;p.down(PATTERN);p.tap(RIGHT);p.tap(1);p.up(PATTERN);
        p.tap(RECORD);p.tap(1);p.tap(9);p.tap(RECORD);p.tap(PLAY);p.run(.05);
        const unsigned spare=p.player->own.spare();
        std::vector<bool> seen(md::machine_count);
        for(int m=0;m<md::machine_count;++m){
            const auto strip=md::ui::strip(0);const int id=strip.items[m];   // the whole list, in the order of the picker
            assert(p.session->input({md::CommandKind::AssignMachine,0,0,0,id}));
            p.run(.02);assert(p.player->sounding(0)==id&&p.player->own.spare()==spare);
            p.run(p.bar());p.peak=0;p.run(p.bar());
            if(!(p.peak>.002f)||!(p.peak<=1))std::printf("%s peak %g\n",md::machine_names[id],p.peak);
            assert(p.peak>.002f&&p.peak<=1);seen[id]=true;
        }
        for(bool s:seen)assert(s);
    }
    {   // The 808 kick through the buttons: SHIFT+SYNTH, down the KICK list, YES. Defaults and locks go with the machine.
        Panel p;p.tap(1);p.with(SHIFT,SYNTH);
        for(int i=0;i<3;++i)p.tap(DOWN);
        p.screen();p.tap(YES);const auto& k=p.session->instrument().look().tracks[0];
        assert(k.machine==machine("808_BD")&&k.source_base[2]==87);p.screen();p.tap(NO);p.screen();
        p.run(.1);assert(p.player->sounding(0)==machine("808_BD"));
        // Another pattern keeps its own machines; while playing the change comes at step one.
        p.tap(PLAY);p.run(p.bar()*.3);p.with(PATTERN,2);assert(p.player->sounding(0)==machine("808_BD"));
        p.run(p.bar());assert(p.session->instrument().current()==1&&p.player->sounding(0)==machine("TRX_B2"));
        p.with(PATTERN,1);p.with(PATTERN,2);p.with(PATTERN,1);p.run(1.3*p.bar());   // cancelled and asked again
        assert(p.session->instrument().current()==0&&p.player->sounding(0)==machine("808_BD"));p.tap(STOP);
        // SETTINGS > PATTERN: SAVE KIT keeps the sounds and not the steps.
        md::StorageRequest r;
        const unsigned steps=p.trigs(0);p.tap(RECORD);p.tap(3);p.tap(RECORD);assert(p.trigs(0)==(steps^4u));
        r.action=md::StorageAction::SaveKit;assert(p.session->store(r)==1);assert(p.trigs(0)==(steps^4u)&&p.session->instrument().catalogue().changed);
        {Panel q(p.flash);q.run(.02);assert(q.trigs(0)==steps&&q.player->sounding(0)==machine("808_BD"));}
        p.session->input({md::CommandKind::AssignMachine,0,0,0,machine("PI_BD")});
        r.action=md::StorageAction::SaveSequence;assert(p.session->store(r)==1);
        {Panel q(p.flash);q.run(.02);assert(q.trigs(0)==(steps^4u)&&q.player->sounding(0)==machine("808_BD"));}
        r.action=md::StorageAction::ReloadPreset;assert(p.session->store(r)==2);p.run(.3);
        assert(p.player->sounding(0)==machine("808_BD")&&p.trigs(0)==(steps^4u)&&!p.session->instrument().catalogue().changed);
    }
    {   // Sixteen of the largest voices, and a queued pattern with sixteen others: the slower memory takes the rest.
        Panel p;for(int t=0;t<16;++t)p.session->input({md::CommandKind::AssignMachine,t,0,0,machine("PI_RC")});
        p.with(PATTERN,2);for(int t=0;t<16;++t)p.session->input({md::CommandKind::AssignMachine,t,0,0,machine("PI_CC")});
        p.run(.05);p.tap(PLAY);p.run(.1);p.with(PATTERN,1);p.run(1.5*p.bar());
        for(unsigned t=0;t<16;++t)assert(p.player->sounding(t)==machine("PI_RC"));
    }
    {   // An empty pattern: program a kick on every beat and a snare, then listen.
        Panel p;p.down(PATTERN);p.tap(RIGHT);p.tap(1);p.up(PATTERN);
        assert(p.session->instrument().current()==16&&p.trigs(0)==0);
        p.screen();p.tap(PLAY);assert(p.hits(2*p.bar())==0&&p.peak==0);
        p.tap(RECORD);assert(p.lights()[25]==LIGHT_RECORD);
        for(int s:{1,5,9,13})p.tap(s);
        assert(p.trigs(0)==0x1111);
        p.with(TRACK,2);for(int s:{5,13})p.tap(s);
        assert(p.trigs(1)==0x1010&&p.trigs(0)==0x1111);p.screen();
        p.run(p.bar());assert(p.hits(p.bar()*4)==24&&p.peak>.01f);
        p.tap(5);assert(p.trigs(1)==0x1000);p.run(p.bar());assert(p.hits(p.bar()*4)==20);
        p.down(9);p.run(.7);p.up(9);assert(p.trigs(1)==0x1000); // a long hold is for locks
        // Leaving RECORD: steps choose tracks and do not edit.
        p.tap(RECORD);p.tap(1);assert(p.trigs(0)==0x1111&&p.trigs(1)==0x1000&&p.screen()[2]==1);
        // Mute from the base view, in the window, and two at once on letting SHIFT go.
        p.with(SHIFT,1);p.run(.1);assert(p.hits(p.bar()*4)==4);p.with(SHIFT,1);
        p.with(SHIFT,TRACK);assert(p.screen()[45]==1);p.tap(2);p.run(.1);assert(p.hits(p.bar()*4)==16);
        p.down(SHIFT);p.tap(1);p.tap(2);assert(p.hits(p.bar()*4)==16);p.up(SHIFT);p.run(.1);assert(p.hits(p.bar()*4)==4);
        p.tap(NO);assert(p.screen()[45]==0);p.with(SHIFT,1);
        p.tap(STOP);p.run(.1);assert(p.hits(1)==0);
        // Pattern mutes stay with their pattern, global mutes follow to the next one.
        p.down(SHIFT);p.tap(TRACK);p.tap(TRACK);p.up(SHIFT);assert(p.screen()[45]==1&&p.screen()[107]==1);p.screen();
        const auto muted=[&](int t){return p.session->instrument().look().tracks[t].muted;};
        const int global=muted(0);p.tap(1);assert(muted(0)==(global|2));p.tap(NO);
        p.with(PATTERN,2);assert(muted(0)==global);p.with(PATTERN,1);assert(muted(0)==(global|2));
        p.with(SHIFT,1);assert(muted(0)==global);
        p.down(SHIFT);p.tap(TRACK);p.tap(TRACK);p.up(SHIFT);assert(p.screen()[107]==0);p.tap(NO);
        // PLAY starts at step one, also while playing.
        p.tap(PLAY);p.run(.2);p.tap(PLAY);assert((p.player->steps_played()&15)==0);
        p.tap(STOP);
        // Temporary save and back; clear and undo.
        p.with(SHIFT,YES);assert(p.screen()[99]==6);
        p.with(SHIFT,PLAY);assert(p.trigs(0)==0);p.with(SHIFT,PLAY);assert(p.trigs(0)==0x1111);
        p.with(SHIFT,PLAY);p.with(SHIFT,NO);assert(p.trigs(0)==0x1111&&p.trigs(1)==0x1000&&p.screen()[99]==7);
        // ACCENT: SHIFT+PLAY clears the accents there, not the pattern; copy and paste reach the board's own pattern.
        const auto accents=[&]{return p.session->instrument().look().accent[0];};
        p.with(SHIFT,PERFORM);p.tap(3);p.with(SHIFT,RECORD);p.with(SHIFT,PLAY);assert(accents()==0&&p.trigs(0)==0x1111);
        p.with(SHIFT,PLAY);assert(accents()==1<<2);p.with(SHIFT,PLAY);p.with(SHIFT,STOP);assert(accents()==1<<2);p.with(SHIFT,PLAY);p.tap(NO);
    }
    {   // Built-in beats as editable patterns: the same hits as the beat player.
        for(unsigned b=0;b<TRX_BEATS;++b){
            Panel p;p.with(PATTERN,int(b)+1);assert(p.session->instrument().current()==b);
            unsigned expect=0;for(unsigned t=0;t<BEAT_EFM_BD;++t)for(unsigned s=0;s<16;++s)expect+=beat_hit(b,t,s)!=0;
            p.tap(PLAY);p.run(p.bar());const unsigned got=p.hits(4*p.bar());
            assert(got+8>=4*expect&&got<=4*expect+8);
        }
        // Changing pattern waits for step one; edits meanwhile stay with the old one.
        Panel p;p.tap(PLAY);p.run(p.bar()*.4);p.with(PATTERN,2);
        assert(p.session->instrument().current()==0&&p.session->instrument().queued()==1);
        p.down(PATTERN);assert(p.lights()[0]==LIGHT_PLAYHEAD);p.up(PATTERN);
        const unsigned before=p.trigs(0);p.tap(RECORD);p.tap(2);assert(p.trigs(0)==(before^2u));
        p.run(p.bar()*.7);assert(p.session->instrument().current()==1&&p.session->instrument().look().tempo==130);
        p.run(.1);assert(p.session->instrument().queued()==PanelInstrument::pattern_count);
        // Choosing the playing pattern again cancels a change.
        p.with(PATTERN,5);p.with(PATTERN,2);p.run(2*p.bar());assert(p.session->instrument().current()==1);
        p.with(PATTERN,1);p.run(1.5*p.bar());assert(p.session->instrument().current()==0&&p.trigs(0)==(before^2u));
    }
    {   // Arrows: tempo and volume, repeating while held; accents; every page draws.
        Panel p;const int bpm=p.session->instrument().look().tempo;
        p.tap(RIGHT);assert(p.session->instrument().look().tempo==bpm+1);p.down(LEFT);p.run(1);p.up(LEFT);assert(p.session->instrument().look().tempo<bpm-5);
        p.tap(UP);assert(p.session->volume()==6&&p.lights()[5]==LIGHT_LEVEL&&p.lights()[6]==LIGHT_OFF);
        {   // The volume pot: has it from the start, the arrows can take over, and turning the pot takes it back.
            Panel q;const auto& s=*q.session;const auto level=[&]{return s.volume()*100+s.volume_part();};
            q.session->pot(250,q.now);assert(level()==250&&q.lights()[0]!=LIGHT_LEVEL);
            q.session->pot(253,q.now);assert(level()==253);q.session->pot(730,q.now);assert(level()==730&&q.lights()[7]==LIGHT_LEVEL&&q.lights()[8]!=LIGHT_LEVEL);
            q.tap(DOWN);assert(level()==700);q.session->pot(735,q.now);assert(level()==700);q.session->pot(760,q.now);assert(level()==760);
            q.session->pot(0,q.now);assert(level()==0);q.run(.5);q.tap(PLAY);q.peak=0;q.run(.5);assert(q.peak<1e-6f);q.session->pot(1000,q.now);assert(level()==1000);q.run(1);assert(q.peak>.05f);q.tap(UP);assert(level()==1000);
        }
        p.down(DOWN);p.run(2);p.up(DOWN);assert(p.session->volume()==0);
        p.with(SHIFT,PERFORM);assert(p.screen()[45]==4);p.tap(3);assert(p.player->own.hit(3,2)==55+24);p.tap(3);assert(p.player->own.hit(3,2)==55);p.tap(NO);
        const int want[][2]={{TRIGGER,1},{SYNTH,0},{FILTER,3},{FILTER,4},{FX,6},{MOD,7},{MOD,8}};
        for(const auto& w:want){p.tap(w[0]);assert(p.view()==w[1]);}
        p.with(SHIFT,FILTER);assert(p.view()==5);p.with(SHIFT,FX);assert(p.view()==13);p.with(SHIFT,FX);assert(p.view()==14);
        p.tap(SYNTH);for(int v:{9,10,11,12}){p.with(SHIFT,MOD);assert(p.view()==v);}
        p.with(SHIFT,TRIGGER);assert(p.view()==15);p.with(SHIFT,TRIGGER);
        p.tap(SYNTH);p.with(SHIFT,SYNTH);assert(p.view()==2&&p.screen()[42]==p.screen()[3]); // picker, on the track's machine
        p.tap(NO);assert(p.view()==0);
        p.tap(SETTING);assert(p.view()==17&&p.screen()[92]==0);p.tap(NO);assert(p.view()==0);
        // SETTINGS > SYSTEM edits the look the panel keeps: the panel's report seeds it, edits ride on bytes 122..125.
        p.session->panel_look(7,2,3,5,8);
        p.tap(SETTING);for(int i=0;i<3;++i)p.tap(DOWN);p.tap(YES);
        {auto s=p.screen();assert(s[92]==2&&s[122]==7&&s[123]==2&&s[124]==3&&s[125]==5&&s[126]==1&&s[127]<14&&s[128]==0);}
        assert(p.screen()[91]==9);p.tap(RIGHT);p.session->panel_look(0,0,0,0);assert(p.screen()[122]==8); // the menu's edit wins while it is open
        p.run(.2);assert(p.screen()[127]>=14); // the slide is over
        p.tap(NO);assert(p.screen()[92]==0&&p.screen()[126]==2);p.tap(NO);assert(p.view()==0);
        // A panel that falls silent lets go of everything.
        p.down(SHIFT);p.down(TRACK);p.switches=0;p.run(.1);p.tap(NO);p.tap(4);assert(p.screen()[2]==4);
    }
    {   // Saving: SHIFT+SETTING keeps the project over a restart; SHIFT+YES alone does not.
        Panel p;const auto text=[&](Panel& x,int row){auto s=x.screen();std::string t;for(int i=row*12;i<row*12+12;++i)t+=char(s[i<24?12+i:26+i]);return t;};
        const auto changed=[](Panel& x){x.run(.3);return x.session->instrument().catalogue().changed;};
        assert(!changed(p)&&p.flash->erased==0);
        p.down(PATTERN);p.tap(RIGHT);p.tap(RIGHT);p.tap(5);p.up(PATTERN);assert(p.session->instrument().current()==36);
        p.tap(RECORD);p.tap(1);p.tap(9);p.tap(RIGHT);p.with(SHIFT,2);assert(changed(p)&&p.trigs(0)==0x101);
        p.with(SHIFT,YES);{Panel q(p.flash);assert(q.session->instrument().current()==0);}
        p.with(SHIFT,SETTING);assert(p.screen()[99]==6&&!changed(p));
        const unsigned first=p.flash->erased;assert(first==18);        // sixteen beats, this pattern, the root
        p.tap(3);p.with(SHIFT,SETTING);assert(p.flash->erased==first+2);
        p.tap(5);assert(changed(p));p.tap(5);assert(!changed(p));        // back as it was
        {
            Panel q(p.flash);const auto& i=q.session->instrument();
            assert(i.current()==36&&q.trigs(0)==0x105&&i.look().tempo==121&&i.look().tracks[1].muted==1&&!changed(q));
            q.tap(PLAY);assert(q.hits(q.bar()*4)>=11);
            q.tap(RECORD);q.tap(2);q.with(SHIFT,NO);assert(q.trigs(0)==0x105&&q.screen()[99]==7);   // without a temporary save: the saved one
            q.with(PATTERN,1);q.run(q.bar()*1.2);assert(i.current()==32);
        }
        // SAVE AS in slot 2 through the menu, then back to project 1.
        p.tap(5);p.tap(SETTING);p.tap(YES);assert(p.screen()[92]==4);p.tap(DOWN);p.tap(YES);assert(p.screen()[92]==5&&text(p,0)=="PROJECT 1   ");
        p.tap(DOWN);p.tap(YES);assert(p.screen()[92]==3&&p.screen()[94]==1);p.tap(UP);p.tap(YES);assert(p.screen()[99]==6);
        assert(p.session->instrument().catalogue().project==1&&!changed(p)&&p.trigs(0)==0x115);
        {Panel q(p.flash);assert(q.session->instrument().catalogue().project==1&&q.trigs(0)==0x115);}
        p.tap(DOWN);p.tap(YES);assert(p.screen()[92]==5&&p.screen()[131]==1&&text(p,1)=="QROJECT 1   "&&p.screen()[103]==5);
        p.tap(UP);p.tap(YES);assert(p.screen()[99]==19&&p.session->instrument().catalogue().project==0&&p.session->instrument().current()==0);
        {Panel q(p.flash);assert(q.session->instrument().catalogue().project==0);q.down(PATTERN);q.tap(RIGHT);q.tap(RIGHT);q.tap(5);q.up(PATTERN);assert(q.trigs(0)==0x105);}
        // Protect it: no more saving. Delete the other one.
        p.tap(NO);assert(p.screen()[92]==4);for(int i=0;i<3;++i)p.tap(DOWN);p.tap(YES);assert(p.screen()[99]==24);
        p.with(SHIFT,SETTING);assert(p.screen()[99]==20);
        p.tap(DOWN);p.tap(YES);p.tap(DOWN);p.tap(YES);assert(p.screen()[95]==1);p.tap(RIGHT);p.tap(YES);assert(p.screen()[99]==23);
        {Panel q(p.flash);const auto& c=q.session->instrument().catalogue();assert(c.project==0&&c.projects[0].flags==3&&c.projects[1].flags==0);}
        // A write that fails says so and the project is still there.
        p.tap(NO);p.tap(UP);p.tap(YES);assert(p.screen()[99]==25);p.flash->power=3;p.tap(YES);assert(p.screen()[99]==9);
        p.flash->power=-1;{Panel q(p.flash);assert(q.session->instrument().catalogue().projects[0].flags==1);}
        // SHIFT+PATTERN stays open and asks for the bank first.
        for(int i=0;i<4;++i)p.tap(NO);
        p.with(SHIFT,PATTERN);assert(p.screen()[45]==6&&p.lights()[8]==LIGHT_PLAYHEAD);p.tap(16);p.tap(16);assert(p.session->instrument().current()==127&&p.screen()[45]==0);
    }
    {   // Presets, preset locks and kits, through the buttons.
        Panel p;const auto text=[&](Panel& x,int row){auto s=x.screen();std::string t;for(int i=row*12;i<row*12+12;++i)t+=char(s[i<24?12+i:26+i]);return t;};
        const auto look=[](Panel& x)->const md::TrackSnapshot&{return x.session->instrument().look().tracks[0];};
        const auto kick=machine("TRX_B2"),bass=machine("808_BD");
        p.down(PATTERN);p.tap(RIGHT);p.tap(1);p.up(PATTERN);p.tap(1);
        p.with(SYNTH,YES);assert(p.view()==18&&p.screen()[108]==0);p.tap(YES);p.tap(NO);assert(p.view()==0);
        // Save the 808 kick and a cowbell: SHIFT+YES in the list, then the name.
        p.session->input({md::CommandKind::AssignMachine,0,0,0,bass});
        for(int i=0;i<20;++i)p.session->input({md::CommandKind::SourceBase,0,0,0,1});
        const int tune=look(p).source_base[0];
        p.with(SYNTH,YES);p.with(SHIFT,YES);assert(p.view()==17&&p.screen()[94]==4);p.tap(YES);assert(p.screen()[99]==6&&p.view()==18&&p.screen()[108]==1&&text(p,0)=="808 BD      ");
        p.session->input({md::CommandKind::AssignMachine,0,0,0,machine("EFM_CB")});
        p.with(SHIFT,YES);p.tap(YES);assert(p.screen()[108]==2);p.tap(NO);
        {Panel q(p.flash);assert(q.session->instrument().catalogue().preset_count==2);}      // kept without saving the project
        p.session->input({md::CommandKind::AssignMachine,0,0,0,kick});
        // Lock the 808 kick to step 5 of a plain kick.
        p.tap(RECORD);p.tap(1);
        p.down(5);p.with(SYNTH,YES);auto s=p.screen();assert(s[40]==18&&s[7]==4&&s[98]==0);p.up(5);assert(p.trigs(0)==1&&p.screen()[7]==4);
        p.tap(UP);p.tap(YES);assert(p.screen()[99]==27&&p.trigs(0)==0x11&&look(p).machine==kick);
        p.tap(NO);p.down(5);p.run(.6);s=p.screen();assert(s[7]==4&&s[3]==id_of(bass)&&s[12]==tune);p.up(5);
        assert(p.trigs(0)==0x11);
        p.tap(PLAY);p.run(.1);assert(p.player->sounding(0)==kick);p.run(p.bar()*.25);assert(p.player->sounding(0)==bass);
        p.run(p.bar()*.75-.05);assert(p.player->sounding(0)==kick&&p.hits(4*p.bar())==8);
        // Another pattern and back, with the locked sound in both.
        p.with(PATTERN,2);p.run(1.2*p.bar());assert(p.session->instrument().current()==17);p.with(PATTERN,1);p.run(1.4*p.bar());
        assert(p.session->instrument().current()==16&&p.player->sounding(0)==bass);p.tap(STOP);
        // Deleting the preset does not reach the lock. It is saved with the project.
        p.with(SYNTH,YES);p.tap(UP);p.with(SHIFT,NO);assert(p.screen()[95]==1);p.tap(RIGHT);p.tap(YES);s=p.screen();assert(s[99]==23&&s[108]==1&&text(p,0)=="EFM CB      ");p.tap(NO);
        p.with(SHIFT,SETTING);assert(p.screen()[99]==6);
        {
            Panel q(p.flash);assert(q.session->instrument().catalogue().preset_count==1&&q.session->instrument().current()==16);
            const auto* x=q.session->instrument().sound(look(q).steps[4].sound);assert(x&&x->machine==id_of(bass)&&x->value[0][0]==tune);
            q.run(.3);assert(!q.session->instrument().catalogue().changed);
            q.tap(PLAY);q.run(q.bar()*.3);assert(q.player->sounding(0)==bass);
        }
        // Take the lock away; the hit stays. With the list open another step can be chosen.
        const unsigned spare=p.player->own.spare();
        p.down(5);p.with(SYNTH,YES);p.with(SHIFT,NO);p.up(5);assert(p.screen()[99]==28&&p.trigs(0)==0x11&&look(p).steps[4].sound==0);p.run(.05);assert(p.player->own.spare()==spare+1);
        p.tap(9);assert(p.screen()[7]==8);p.tap(YES);assert(p.trigs(0)==0x111&&look(p).steps[8].sound);
        p.tap(NO);p.tap(9);p.tap(9);assert(p.trigs(0)==0x111&&look(p).steps[8].sound==0);p.tap(RECORD);
        // Without a held step YES loads the sound on the track.
        p.with(SYNTH,YES);p.tap(YES);assert(p.screen()[99]==19&&look(p).machine==machine("EFM_CB")&&p.trigs(0)==0x111);p.tap(NO);
        // Kits: PATTERN+YES. The 808 is there; steps stay.
        p.with(PATTERN,YES);s=p.screen();assert(s[40]==18&&s[98]==1&&s[108]==2&&text(p,1)=="808         "&&s[102]==3);
        p.tap(DOWN);p.tap(YES);assert(p.screen()[99]==19&&look(p).machine==bass&&p.trigs(0)==0x111&&p.session->instrument().look().tracks[2].machine==machine("808_CP"));
        p.with(SHIFT,NO);assert(p.screen()[99]==20&&p.screen()[95]==0);
        p.session->input({md::CommandKind::AssignMachine,3,0,0,kick});p.with(SHIFT,YES);p.screen();p.tap(YES);assert(p.screen()[99]==6&&p.screen()[108]==3);
        p.tap(UP);p.tap(YES);assert(look(p).machine==kick);p.tap(DOWN);p.tap(DOWN);p.tap(YES);assert(look(p).machine==bass&&p.session->instrument().look().tracks[3].machine==kick);
        {Panel q(p.flash);assert(q.session->instrument().catalogue().kit_count==3);}
        p.with(SHIFT,NO);assert(p.screen()[95]==1);p.tap(RIGHT);p.tap(YES);assert(p.screen()[99]==23&&p.screen()[108]==2);
        // A failed write says so and the list is as it was.
        p.flash->power=2;p.with(SHIFT,YES);p.tap(YES);p.flash->power=-1;assert(p.screen()[99]==9&&p.screen()[108]==2);
    }
    {   // PAGE SETUP: SHIFT+FILL, then FILL for whole pages, step keys, arrows. New pages are copies; FILL turns the page while recording.
        Panel p;const auto look=[&]()->const md::InstrumentSnapshot&{return p.session->instrument().look();};
        const auto all=[&](int t){std::uint64_t m=0;for(int s=0;s<64;++s)m|=std::uint64_t(look().tracks[t].steps[s].trig)<<s;return m;};
        const std::uint64_t kick=all(0);assert(kick&&!(kick>>16));
        p.with(SHIFT,FILL);auto s=p.screen();assert(s[45]==7&&s[107]==0&&s[109]==0&&s[110]==16&&s[111]==4&&s[39]==0x11);
        p.tap(FILL);assert(look().timing.length==32&&all(0)==(kick|kick<<16));
        p.tap(FILL);p.tap(FILL);assert(look().timing.length==64&&all(0)==(kick|kick<<16|kick<<32|kick<<48));
        p.tap(8);s=p.screen();assert(look().timing.length==56&&s[110]==56&&s[39]==0x41);
        auto l=p.lights();assert(l[7]==LIGHT_LEVEL&&l[8]==LIGHT_OFF);
        p.tap(UP);assert(look().timing.length==57);p.with(SHIFT,DOWN);assert(look().timing.length==48);p.with(SHIFT,UP);assert(look().timing.length==64);
        p.down(DOWN);p.run(1);p.up(DOWN);assert(look().timing.length<60&&look().timing.length>40);const int held=look().timing.length;p.run(1);assert(look().timing.length==held);
        p.tap(FILL);assert(look().timing.length==64);p.tap(FILL);assert(look().timing.length==16&&all(0)>>48);p.tap(FILL);p.tap(FILL);
        p.tap(RIGHT);p.tap(UP);assert(look().timing.speed==5&&p.screen()[109]==1);p.tap(DOWN);p.tap(NO);assert(p.screen()[45]==0);
        // Three pages: page two, step three is step nineteen.
        p.tap(1);p.tap(RECORD);assert(p.screen()[39]==0x31&&p.lights()[19]==LIGHT_TRIG&&p.lights()[17]==LIGHT_DIM&&p.lights()[16]==LIGHT_OFF);
        p.tap(FILL);assert(p.screen()[39]==0x32);const auto before=all(0);p.tap(3);assert(all(0)==(before^1ull<<18));
        assert(p.lights()[2]==(all(0)>>18&1?LIGHT_TRIG:LIGHT_OFF));p.down(3);p.run(.6);assert(p.screen()[7]==18);p.up(3);p.tap(3);assert(all(0)==before);
        p.with(SHIFT,PERFORM);assert(p.screen()[45]==4&&p.screen()[39]==0x32);p.tap(1);assert(look().accent[0]==1ull<<16);p.with(SHIFT,PLAY);assert(!look().accent[0]);p.with(SHIFT,PLAY);assert(look().accent[0]==1ull<<16);p.tap(1);p.tap(PERFORM);
        p.with(SHIFT,TRIGGER);p.tap(YES);assert((all(0)&0xFFFF0000FFFFull)==(before&0xFFFF0000FFFFull));p.tap(NO);assert(all(0)==before);p.with(SHIFT,TRIGGER);
        p.tap(FILL);p.tap(FILL);assert(p.screen()[39]==0x31);p.tap(RECORD);
        // It plays all of it, comes back from the flash, and the next pattern waits for its end.
        int count=0;for(int t=0;t<16;++t)for(int i=0;i<48;++i)count+=int(all(t)>>i&1);
        p.tap(PLAY);p.run(.5);const int got=int(p.hits(3*p.bar()));assert(std::abs(got-count)<=4);p.tap(STOP);
        p.with(SHIFT,SETTING);p.run(.1);{Panel q(p.flash);assert(q.session->instrument().look().timing.length==48);for(int i=0;i<64;++i)assert(q.session->instrument().look().tracks[0].steps[i].trig==int(before>>i&1));}
        p.run(.2);p.tap(PLAY);p.run(.3*p.bar());p.with(PATTERN,2);p.run(1.5*p.bar());assert(p.session->instrument().current()==0);p.run(1.3*p.bar());assert(p.session->instrument().current()==1);p.tap(STOP);
    }
    {   // PER TRACK: the switch changes nothing by itself; then each track has its own length and speed, with RESET and CHANGE.
        Panel p;const auto look=[&]()->const md::InstrumentSnapshot&{return p.session->instrument().look();};
        for(int t=0;t<16;++t)for(int i=0;i<16;++i)p.session->input({md::CommandKind::SetStep,t,i,0,0});
        for(int t=0;t<3;++t)p.session->input({md::CommandKind::SetStep,t,0,1,100});
        const auto hits=[&](double bars){p.tap(STOP);p.run(.1);p.tap(PLAY);return p.hits(bars*p.bar()-.045);};
        p.with(SHIFT,FILL);p.tap(FILL);const int length=look().timing.length;p.with(SHIFT,YES);auto s=p.screen();
        assert(length==32&&s[107]==1&&s[110]==32&&s[114]==32&&look().timing.track_length[15]==32&&look().tracks[0].steps[16].trig);
        assert(hits(2)==6);
        p.tap(4);assert(look().timing.track_length[0]==20);p.with(TRACK,2);assert(p.screen()[108]==1&&p.screen()[110]==32);
        for(int i=0;i<8;++i)p.with(SHIFT,DOWN);
        assert(look().timing.track_length[1]==1&&look().timing.track_length[0]==20);   // a hit on every step
        p.with(TRACK,3);p.tap(RIGHT);p.tap(UP);p.tap(UP);assert(look().timing.track_speed[2]==6);
        assert(hits(2)==3+32+4);                         // 0 16 20; every step; twice as fast
        p.tap(RIGHT);p.tap(RIGHT);p.tap(RIGHT);assert(p.screen()[109]==3);p.with(SHIFT,DOWN);assert(look().timing.reset==24);p.with(SHIFT,DOWN);assert(look().timing.reset==16);
        assert(hits(2)==2+32+4);                         // from the start after sixteen
        for(int i=0;i<15;++i)p.with(SHIFT,UP);
        assert(look().timing.reset==0&&p.screen()[114]==0);p.tap(DOWN);assert(look().timing.reset==1024);p.tap(UP);
        // Without RESET another pattern starts only at CHANGE.
        p.tap(NO);p.tap(STOP);p.tap(PLAY);p.with(PATTERN,2);p.run(4*p.bar());assert(p.session->instrument().current()==0);
        p.with(SHIFT,FILL);p.tap(LEFT);p.tap(LEFT);p.tap(LEFT);p.tap(RIGHT);p.tap(RIGHT);assert(p.screen()[109]==2);p.tap(UP);p.tap(NO);p.run(.1*p.bar());assert(p.session->instrument().current()==1);   // CHANGE 1
    }
    {   // TEMPO: tempo and swing, with the arrows. The late sixteenths move, nothing else.
        Panel p;const auto look=[&]()->const md::InstrumentSnapshot&{return p.session->instrument().look();};
        const int bpm=look().tempo;p.with(SHIFT,FILL);p.with(SHIFT,FILL);auto s=p.screen();assert(s[45]==8&&s[109]==0);
        p.tap(UP);assert(look().tempo==bpm+1);p.with(SHIFT,DOWN);assert(look().tempo==bpm-9);
        const int swing=look().timing.swing;p.tap(RIGHT);p.tap(UP);assert(look().timing.swing==swing+1&&p.screen()[110]==swing+1&&look().tempo==bpm-9);
        p.down(UP);p.run(3);p.up(UP);assert(look().timing.swing==80);p.with(SHIFT,FILL);assert(p.screen()[45]==0);
        const auto second=[&](int value){       // when the second step sounds
            Panel q;for(int t=0;t<16;++t)for(int i=0;i<16;++i)q.session->input({md::CommandKind::SetStep,t,i,0,0});
            q.session->input({md::CommandKind::SetStep,0,1,1,100});q.session->input({md::CommandKind::Timing,0,0,int(md::TimingField::Swing),value});
            q.run(.1);const auto from=q.player->hits();q.session->input({md::CommandKind::Play});const double start=q.now;while(q.player->hits()==from)q.run(.001);return (q.now-start)/(q.bar()/16);};
        assert(std::fabs(second(50)-1)<.04&&std::fabs(second(75)-1.5)<.04);
    }
    {   // The TRIGGER page: conditions, FILL, chance, retriggers, late and early hits, REST, and all of it as locks on a step.
        const auto count=[](std::initializer_list<std::array<int,2>> locks,int bars,bool fill=false,int base=-1,int value=0){
            Panel p;const auto send=[&](md::CommandKind k,int s,int c,int v){p.session->input({k,0,s,c,v});};
            for(int t=0;t<16;++t)for(int i=0;i<16;++i)p.session->input({md::CommandKind::SetStep,t,i,0,0});
            send(md::CommandKind::SetStep,4,1,100);
            for(const auto& l:locks)for(int i=0;i<l[1];++i)send(md::CommandKind::TriggerLock,4,l[0],1);
            for(int i=0;i<value;++i)send(md::CommandKind::TriggerBase,0,base,1);
            if(fill)p.down(FILL);
            p.tap(PLAY);std::vector<int> per;for(int b=0;b<bars;++b)per.push_back(int(p.hits(p.bar()-(b?0:.05))));
            return per;
        };
        using Hits=std::vector<int>;
        assert((count({},4)==Hits{1,1,1,1}));
        assert((count({{3,5}},4)==Hits{1,0,1,0})&&(count({{3,6}},4)==Hits{0,1,0,1})&&(count({{3,12}},8)==Hits{0,0,1,0,0,0,1,0}));   // 1:2 2:2 3:4
        assert((count({{3,16}},3)==Hits{1,0,0})&&(count({{3,17}},3)==Hits{0,1,1}));
        assert((count({{3,14}},2)==Hits{0,0})&&(count({{3,14}},2,true)==Hits{1,1})&&(count({{3,15}},2,true)==Hits{0,0}));
        assert((count({},2,false,3,5)==Hits{1,0}));                      // the track's own COND
        int half=0;for(int n:count({{3,2}},200))half+=n;assert(half>70&&half<130);
        assert((count({{7,1}},2)==Hits{1,1})&&(count({{7,1},{4,3}},2)==Hits{4,4})&&(count({{7,3},{4,3}},2)==Hits{0,0}));  // GATE on, RTRG 4; REST
        half=0;for(int n:count({{7,1},{4,3},{3,2}},100)){assert(n==0||n==4);half+=n==4;}assert(half>30&&half<70);           // one chance for all four
        {   // By buttons: SHIFT with the arrows chooses a value of the page and turns it, on the track or for held steps.
            Panel p;const auto track=[&]()->const md::TrackSnapshot&{return p.session->instrument().look().tracks[0];};
            const int bpm=p.session->instrument().look().tempo;const unsigned volume=p.session->volume(),trigs=p.trigs(0);
            p.tap(1);p.tap(TRIGGER);p.with(SHIFT,RIGHT);assert(p.screen()[6]==0);
            for(int i=0;i<3;++i)p.with(SHIFT,RIGHT);
            assert(p.screen()[6]==3);p.with(SHIFT,UP);p.with(SHIFT,UP);p.with(SHIFT,DOWN);assert(md::eidx(track().trigger_base[3],md::cond_count)==1);
            p.with(SHIFT,DOWN);assert(track().trigger_base[3]==0);
            p.tap(RECORD);p.down(5);for(int i=0;i<5;++i)p.with(SHIFT,UP);
            p.with(SHIFT,RIGHT);p.with(SHIFT,UP);p.up(5);assert(md::eidx(track().steps[4].trigger_locks[3],md::cond_count)==5&&track().steps[4].trigger_locks[4]>=0&&track().trigger_base[3]==0);
            assert(p.trigs(0)==trigs&&p.session->instrument().look().tempo==bpm&&p.session->volume()==volume);
            p.tap(RECORD);p.with(SHIFT,LEFT);p.with(SHIFT,LEFT);assert(p.screen()[6]==2);
            p.down(SHIFT);p.down(UP);p.run(1);p.up(SHIFT);const int len=track().trigger_base[2];assert(len>30);p.run(1);p.up(UP);assert(track().trigger_base[2]==len);
            p.tap(SYNTH);p.with(SHIFT,UP);assert(track().source_base[0]==md::machine_defaults[track().machine][0]+1);
            p.with(SHIFT,SETTING);p.run(.1);Panel q(p.flash);assert(md::eidx(q.session->instrument().look().tracks[0].steps[4].trigger_locks[3],md::cond_count)==5);
        }
        {   // Every page by the same buttons, and all of it is saved.
            Panel p;const auto& k=p.session->instrument().look().tracks[0];const auto& all=p.session->instrument().look();
            p.tap(1);p.tap(FILTER);p.with(SHIFT,RIGHT);p.with(SHIFT,RIGHT);p.with(SHIFT,RIGHT);p.with(SHIFT,RIGHT);p.with(SHIFT,RIGHT);
            const int which=md::filter_controls[std::size_t(p.screen()[6])];p.with(SHIFT,UP);assert(k.filter_base[which]==std::min(127,md::filter_defaults[std::size_t(which)]+1));
            p.with(SHIFT,FILTER);p.with(SHIFT,UP);assert(p.view()==5&&k.amp_base[0]==1);
            p.tap(MOD);p.with(SHIFT,UP);assert(k.extra_base[1][0]==81);
            p.with(SHIFT,FX);if(p.view()!=13)p.with(SHIFT,FX);assert(p.view()==13);p.with(SHIFT,UP);assert(all.master_base[2][0]==25);
            for(int i=0;i<4&&p.view()!=9;++i)p.with(SHIFT,MOD);
            assert(p.view()==9);p.with(SHIFT,DOWN);assert(k.extra_base[3][0]==99);
            p.with(SHIFT,SETTING);p.run(3);assert(p.screen()[99]==0);
            p.session->relief(1,p.now);assert(p.screen()[99]==30);p.run(2);assert(p.screen()[99]==0);
            Panel q(p.flash);const auto& kept=q.session->instrument().look();
            assert(kept.tracks[0].amp_base[0]==1&&kept.tracks[0].extra_base[1][0]==81&&kept.tracks[0].extra_base[3][0]==99&&kept.master_base[2][0]==25);
            // A page goes back to the saved one, and only that page.
            p.with(SHIFT,DOWN);p.with(SHIFT,DOWN);assert(k.extra_base[3][0]==97);p.with(SHIFT,FILTER);p.with(SHIFT,UP);assert(k.amp_base[0]==2);
            p.with(FILTER,NO);assert(k.amp_base[0]==1&&k.extra_base[3][0]==97);
        }
        // MICR: exactly half a step late or almost half a step early, also for the first step.
        const auto when=[](int step,int micro){
            Panel p;for(int t=0;t<16;++t)for(int i=0;i<16;++i)p.session->input({md::CommandKind::SetStep,t,i,0,0});
            p.session->input({md::CommandKind::SetStep,0,step,1,100});for(int i=0;i<std::abs(micro);++i)p.session->input({md::CommandKind::TriggerLock,0,step,6,micro>0});
            p.session->input({md::CommandKind::Timing,0,0,int(md::TimingField::Swing),50});p.run(.1);p.session->input({md::CommandKind::Play});const double start=p.now;p.run(.9*p.bar());
            const auto from=p.player->hits();while(p.player->hits()==from)p.run(.001);return (p.now-start)/(p.bar()/16)-16;};
        assert(std::fabs(when(4,0)-4)<.05&&std::fabs(when(4,63)-4.49)<.05&&std::fabs(when(4,-64)-3.5)<.05&&std::fabs(when(0,-64)+.5)<.05);
    }
    {   // The most a pattern can ask for: sixteen large voices and sixteen large preset locks, in two patterns.
        Panel p;md::StorageRequest r;r.action=md::StorageAction::SavePreset;const int cc=machine("PI_CC");
        for(int i=0;i<17;++i){r.track=0;p.session->input({md::CommandKind::AssignMachine,0,0,0,cc});for(int n=0;n<=i;++n)p.session->input({md::CommandKind::SourceBase,0,0,0,1});r.name[0]=char('A'+i);assert(p.session->store(r)==1);}
        for(int pattern:{2,1}){
            p.with(PATTERN,pattern);
            for(int t=0;t<16;++t){
                p.session->input({md::CommandKind::AssignMachine,t,0,0,machine(pattern==1?"PI_RC":"PI_HH")});
                r.action=md::StorageAction::LockPreset;r.track=t;r.slot=t;r.steps=0x10;assert(p.session->store(r)==27);
            }
            r.slot=16;r.track=3;r.steps=2;assert(p.session->store(r)==29&&p.session->instrument().look().tracks[3].steps[1].sound==0);
        }
        p.run(.1);p.tap(PLAY);while((p.player->steps_played()&15)!=4)p.run(.005);for(unsigned t=0;t<16;++t)assert(p.player->sounding(t)==cc);
        p.with(PATTERN,2);p.run(1.05*p.bar());assert(p.session->instrument().current()==1);while((p.player->steps_played()&15)!=4)p.run(.005);for(unsigned t=0;t<16;++t)assert(p.player->sounding(t)==cc);
        assert(p.peak<=1);
    }
    if(argc>1){
        const unsigned columns=4,rows=unsigned((pictures.size()+columns-1)/columns),w=columns*132,h=rows*68;
        std::vector<std::uint8_t> out(w*h,90);
        for(unsigned i=0;i<pictures.size();++i)for(unsigned y=0;y<64;++y)for(unsigned x=0;x<128;++x)
            out[(i/columns*68+y+2)*w+i%columns*132+x+2]=pictures[i][(y>>3)*128+x]>>(y&7)&1?255:0;
        FILE* f=std::fopen(argv[1],"wb");std::fprintf(f,"P5 %u %u 255\n",w,h);std::fwrite(out.data(),1,out.size(),f);std::fclose(f);
    }
    std::puts("instrument panel: ok");
}
