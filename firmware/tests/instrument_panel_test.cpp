// Presses the panel's buttons and checks what plays, what the screen shows and which
// lights are on. The Seed's session and player run here unchanged. With a file name it
// also writes the screens as one PGM picture.
#include "../seed/panel-beat/beat_player.h"
#include "../seed/instrument/session.h"
extern "C" {
#include "../../simulator/display/source.h"
}
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <vector>
enum { SHIFT=17,TRACK,PATTERN,FILL,PERFORM,TRIGGER,SYNTH,FILTER,FX,MOD,SETTING,LEFT=32,DOWN,RIGHT,YES,UP,NO,PLAY=42,STOP,RECORD };
static std::vector<std::vector<std::uint8_t>> pictures;
struct Panel {
    std::vector<float> delay=std::vector<float>(BenchSends::delay_floats),reverb=std::vector<float>(BenchSends::reverb_floats);
    std::unique_ptr<BeatPlayer> player=std::make_unique<BeatPlayer>();
    std::unique_ptr<PanelInstrument::Memory> memory=std::make_unique<PanelInstrument::Memory>();
    std::unique_ptr<PanelSession> session;
    std::uint64_t switches=0;double now=1;float peak=0;
    Panel(){assert(player->init(delay.data(),reverb.data()));session=std::make_unique<PanelSession>(*memory,player->own);session->init();run(.01);}
    void run(double seconds){ // the main loop and the audio callback
        for(const double end=now+seconds;now<end;now+=64/44100.){
            session->held(switches,now);session->tick(player->steps_played()&15,now);
            player->request({std::uint8_t(session->instrument().playing()?BeatPlayer::own_beat:0),std::uint8_t(session->volume()),std::uint16_t(session->instrument().look().tempo)});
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
int main(int argc,char** argv){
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
        p.tap(PERFORM);p.tap(3);p.with(SHIFT,RECORD);p.with(SHIFT,PLAY);assert(accents()==0&&p.trigs(0)==0x1111);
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
        p.down(DOWN);p.run(2);p.up(DOWN);assert(p.session->volume()==0);
        p.tap(PERFORM);assert(p.screen()[45]==4);p.tap(3);assert(p.player->own.hit(3,2)==55+24);p.tap(3);assert(p.player->own.hit(3,2)==55);p.tap(PERFORM);
        const int want[][2]={{TRIGGER,1},{SYNTH,0},{FILTER,3},{FILTER,4},{FX,6},{MOD,7},{MOD,8}};
        for(const auto& w:want){p.tap(w[0]);assert(p.view()==w[1]);}
        p.with(SHIFT,FILTER);assert(p.view()==5);p.with(SHIFT,FX);assert(p.view()==13);p.with(SHIFT,FX);assert(p.view()==14);
        p.tap(SYNTH);for(int v:{9,10,11,12}){p.with(SHIFT,MOD);assert(p.view()==v);}
        p.with(SHIFT,TRIGGER);assert(p.view()==15);p.with(SHIFT,TRIGGER);
        p.tap(SYNTH);p.with(SHIFT,SYNTH);assert(p.view()==2&&p.screen()[42]==p.screen()[3]); // picker, on the track's machine
        p.tap(NO);assert(p.view()==0);
        p.tap(SETTING);assert(p.view()==17&&p.screen()[92]==0);p.tap(NO);assert(p.view()==0);
        // SETTINGS > SYSTEM edits the look the panel keeps: the panel's report seeds it, edits ride on bytes 122..125.
        p.session->panel_look(7,2,3,5);
        p.tap(SETTING);p.tap(DOWN);p.tap(DOWN);p.tap(YES);
        {auto s=p.screen();assert(s[92]==2&&s[122]==7&&s[123]==2&&s[124]==3&&s[125]==5&&s[126]==1&&s[127]<14&&s[128]==0);}
        p.tap(RIGHT);p.session->panel_look(0,0,0,0);assert(p.screen()[122]==8); // the menu's edit wins while it is open
        p.run(.2);assert(p.screen()[127]>=14); // the slide is over
        p.tap(NO);assert(p.screen()[92]==0&&p.screen()[126]==2);p.tap(NO);assert(p.view()==0);
        // A panel that falls silent lets go of everything.
        p.down(SHIFT);p.down(TRACK);p.switches=0;p.run(.1);p.tap(NO);p.tap(4);assert(p.screen()[2]==4);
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
