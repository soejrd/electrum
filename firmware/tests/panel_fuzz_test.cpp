// Presses buttons and turns encoders at random for a long time, to find what makes the board stop. The Seed's session and player
// run here unchanged. The audio callback is a timer signal, so that it interrupts the main loop anywhere, as on the board.
// panel_fuzz_test [seed] [seconds of wall time] [0 = callback between the loops only, so that a seed repeats exactly]
// Best built with -fsanitize=address,undefined (MD_FUZZ_SANITIZE).
#include "../seed/instrument/player.h"
#include "../seed/instrument/session.h"
#include "fake_flash.h"
extern "C" {
#include "../../simulator/display/source.h"
}
#undef NDEBUG
#include <cassert>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <sys/time.h>
#include <vector>
#include <unistd.h>
static InstrumentPlayer* playing=nullptr;
static volatile sig_atomic_t bad=0;
static volatile unsigned long rendered=0;
static float left_[64],right_[64];
static void callback(){
    playing->render(left_,right_,64);++rendered;
    for(int i=0;i<64;++i)if(!(std::fabs(left_[i])<=1.f&&std::fabs(right_[i])<=1.f))bad=1;     // also not-a-number, which would stay in the delay for good
}
static void on_timer(int){callback();}
int main(int count,char** argument){
    const unsigned seed=count>1?unsigned(std::atoi(argument[1])):1;
    const double seconds=count>2?std::atof(argument[2]):10;
    const bool interrupt=count<=3||std::atoi(argument[3]);
    std::mt19937 random(seed);
    const auto pick=[&](int n){return int(random()%unsigned(n));};
    std::vector<float> delay(InstrumentPlayer::Sends::delay_floats),reverb(InstrumentPlayer::Sends::reverb_floats);
    auto slow=std::make_unique<SoundGrid::Slow>();auto fast=std::make_unique<SoundGrid::Fast>();
    auto player=std::make_unique<InstrumentPlayer>(*slow,*fast);player->init(delay.data(),reverb.data());playing=player.get();
    auto flash=std::make_unique<FakeFlash>();
    auto memory=std::make_unique<PanelInstrument::Memory>();
    auto session=std::make_unique<PanelSession>(*memory,player->own,*flash);session->init();
    double now=1;std::uint64_t held=0;
    std::vector<std::string> last(40);unsigned done=0;
    const auto note=[&](std::string s){last[done++%last.size()]=std::move(s);};
    if(interrupt){
        struct sigaction a{};a.sa_handler=on_timer;a.sa_flags=SA_RESTART;sigaction(SIGALRM,&a,nullptr);
        itimerval t{{0,4000},{0,4000}};setitimer(ITIMER_REAL,&t,nullptr);
    }
    const auto until=std::chrono::steady_clock::now()+std::chrono::duration<double>(seconds);
    std::uint8_t screen[LINK_SCREEN_BYTES],image[1024],lights[LINK_LIGHT_BYTES];
    int wait=0,heavy=0;
    while(std::chrono::steady_clock::now()<until){
        if(wait--<=0){
            wait=pick(12);
            const int what=pick(100);
            if(what<70){                                    // a key: mostly let go again soon, so that chords form and end
                const int sw=pick(3)?1+pick(44):(const int[]){17,18,19,20,21,27,36,33,35,37,42,44}[pick(12)];
                if(sw<=27||sw>=32){held^=1ull<<sw;note((held>>sw&1?"down ":"up ")+std::to_string(sw));}
            }else if(what<80)held=0,note("all up");
            else if(what<98){const int c=pick(9),n=pick(40)-20;note("turn "+std::to_string(c)+" "+std::to_string(n));for(int i=0;i<std::abs(n);++i)session->encoder(c,n<0?-1:1,now);}
            else{session->relief(unsigned(pick(33)),now);}
            // Often a machine at random, or a heavy pattern never comes up.
            if(pick(40)==0){const int t=pick(16),m=pick(md::machine_count);note("machine "+std::to_string(t)+" "+std::to_string(m));session->input({md::CommandKind::AssignMachine,t,0,0,m});}
            if(!session->instrument().playing()&&pick(4)==0){note("play");session->input({md::CommandKind::Play});}
            if(pick(30)==0){                                // a busy pattern, or random keys leave little to play
                note("fill");
                for(int i=0;i<40;++i){const int t=pick(16),s=pick(64);session->input({md::CommandKind::SetStep,t,s,1,1+pick(127)});if(pick(3)==0)session->input({md::CommandKind::TriggerLock,t,s,pick(md::trigger_count),pick(2)});}
            }
            if(pick(60)==0){const int n=pick(16);note("pattern "+std::to_string(n));session->store({md::StorageAction::SelectPattern,n});}
        }
        now+=64/44100.*(1+pick(4));
        session->held(held,now);session->tick(player->playhead(),now);session->relief(player->relief(),now);
        player->request({session->instrument().playing(),std::uint8_t(session->volume()),std::uint16_t(session->instrument().look().tempo)});
        if(heavy>0?--heavy==0:pick(20000)==0){          // too much to do for a while, then enough time again
            heavy=heavy||player->relief()?0:1000;
            for(int i=0,n=player->relief()?30000:pick(300);i<n;++i)player->spent(n==30000?.2f:1.2f);
        }
        if(!interrupt)callback();
        session->lights(lights,now);session->screen(screen,now);
        for(unsigned char c:lights)if(c>=LIGHTS)bad=2;
        if(pick(20)==0&&md_source_render(screen,image)<0)bad=3;
        if(bad){
            std::printf("seed %u: problem %d (1 sound, 2 lights, 3 screen %d) after %u actions. The last ones:\n",seed,int(bad),screen[40],done);
            for(unsigned i=done>last.size()?done-unsigned(last.size()):0;i<done;++i)std::printf("  %s\n",last[i%last.size()].c_str());
            return 1;
        }
    }
    signal(SIGALRM,SIG_IGN);
    std::printf("seed %u: %u actions, %lu blocks, %u hits, fine\n",seed,done,rendered,player->hits());
    assert(rendered>100&&done>100&&player->hits()>rendered/200);
    return 0;
}
