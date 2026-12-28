#pragma once
// The instrument as the panel sees it: patterns, the emulator's own button rules,
// and what the screen and lights show. Runs in the main loop; the audio callback only
// reads the SoundGrid. No hardware access: the desktop test runs the same class.
#include "core/knob_speed.h"
#include <array>
#include "player.h"
#include "../../g0/common/link.h"
#include "core/controller.h"
#include "store.h"
#include <bitset>

// Holds the patterns and carries out the Controller's commands.
class PanelInstrument {
public:
    static constexpr unsigned pattern_count=md::project_patterns;   // a new project: bank A the sixteen TRX beats, the rest empty
    struct Memory { md::InstrumentSnapshot patterns[pattern_count],kept[pattern_count],undo,blank,spare; std::uint32_t saved[pattern_count]; ProjectStore::Memory store; md::Catalogue catalogue;
        PackedSound preset[md::preset_slots]; PackedKit kit[md::kit_slots]; unsigned presets,kits; };   // the libraries; factory kits first
    PanelInstrument(Memory& memory,SoundGrid& grid,FlashPort& flash):m_(memory),grid_(grid),store_(flash,memory.store){}
    void init();                                   // opens the project saved or loaded last
    const md::InstrumentSnapshot& look() const {return m_.patterns[current_];}
    bool input(const md::Command&);
    void select(unsigned pattern);                 // at the first step while playing
    using Playhead=InstrumentPlayer::Playhead;
    void punch(unsigned keys){grid_.punch.store(std::uint16_t(keys),std::memory_order_relaxed);}
    void record(bool quantize);                    // takes over the hits that the player placed (LIVE RECORDING)
    void erase(int track,int step);
    void follow(const Playhead&);                  // the steps now sounding; takes over a queued pattern
    int storage(const md::StorageRequest&);        // carries it out; the code for the controller's notice
    void settle();                                 // notes whether the current pattern differs from the saved one
    const md::Catalogue& catalogue() const {return m_.catalogue;}
    const ProjectStore& store() const {return store_;}
    const PackedSound* sound(int number) const {return store_.pool().get(number);}   // of a preset lock
    void clear(int track);                         // trigs of one track, or all (-1); again to undo
    bool playing() const {return playing_;}
    unsigned current() const {return current_;}
    unsigned queued() const {return queued_;}      // pattern_count = none
    bool used(unsigned pattern) const;
    unsigned edits() const {return edits_;}        // counts what input() took
private:
    Memory& m_;
    SoundGrid& grid_;
    bool sounds_wait_=false,queue_waits_=false;    // voices still to build, for this pattern or the queued one
    unsigned current_=0,queued_=pattern_count;
    Playhead at_;
    ProjectStore store_;
    std::bitset<pattern_count> kept_,changed_;     // has a temporary save; differs from the saved project
    unsigned saved_mutes_=0;
    bool touched_=false,full_=false;               // full_: the last save had a pattern with more locks than a record holds
    unsigned edits_=0;
    std::uint32_t taken_=0;
    int cleared_=-2;                               // what `undo` would bring back
    bool playing_=false;
    static int velocity(const md::InstrumentSnapshot&,int track,int step);
    void send_step(int track,int step);
    void send_all(const md::InstrumentSnapshot&,unsigned side);
    void send_now(){send_all(look(),grid_.live_side());}
    void place(md::InstrumentSnapshot&) const;     // the transport as the snapshot shows it
    void extend_page(int from,int to,int only);    // as Instrument::extend_page
    void send_mutes();
    void send_sounds();
    bool withdraw();                               // the queued pattern; false when it went live just now
    void send_track(int track);                    // what a knob changed, instead of send_sounds()
    void send_locks(int track,int step);
    void send_shared(int step);                    // the pages all tracks share; -1 without a lock
    int partly(const md::StorageRequest&);         // reloads the kit, a sound or a page
    bool keep_library(ProjectStore::Library);
    int lock_sound(int track,std::uint64_t steps,int preset);   // preset -1 takes the locks away
    void carry_over(unsigned from,unsigned to);
    void replace(const md::InstrumentSnapshot&);
    void factory(unsigned pattern,md::InstrumentSnapshot&) const;
    void base(unsigned pattern,md::InstrumentSnapshot&) const;   // as in the saved project
    std::uint32_t check(const md::InstrumentSnapshot&);
    void open(unsigned slot,unsigned current,unsigned mutes);
    bool write(unsigned slot,const char* name,bool locked,int only);   // only: one pattern, -1 all changes, -2 none
    bool make(unsigned slot,const char* name);
    bool locked() const {return m_.catalogue.projects[m_.catalogue.project].flags&2;}
    void list();
};

class PanelSession {
public:
    PanelSession(PanelInstrument::Memory& memory,SoundGrid& grid,FlashPort& flash):instrument_(memory,grid,flash),controller_(instrument_){}
    void init(){instrument_.init();controller_.set_catalogue(&instrument_.catalogue());}
    void boot(double now){controller_.start_boot(now);}   // BURST animation when the panel first answers
    void panel_look(int display,int saver,int leds,int colours,int speed=md::KnobSpeed::normal){controller_.set_panel_look(display,saver,leds,colours,speed);}   // what the panel keeps
    void restarted(double now){restarted_=now+4;}   // after a crash: the screen says so once the BURST animation is over
    void held(std::uint64_t switches,double now);  // bit = SW number, 45 to 53 the encoder pushes; presses and releases follow from changes
    void tick(const PanelInstrument::Playhead&,double now);
    // How much the player leaves out to save time (InstrumentPlayer::relief). The screen says CPU FULL when that starts.
    void relief(unsigned n,double now){if(n&&!relief_)relieved_=now;relief_=n;}
    void lights(std::uint8_t out[LINK_LIGHT_BYTES],double now) const;
    void screen(std::uint8_t out[LINK_SCREEN_BYTES],double now) const;
    void encoder(int control,int clicks,double now);   // since the last call; 0 to 7 = A to H, 8 = LEVEL / DATA. Faster and pressed turn further
    const PanelInstrument& instrument() const {return instrument_;}
    unsigned volume() const {return loudness_/100;}      // 0..10
    unsigned volume_part() const {return loudness_%100;} // hundredths on top
    void pot(unsigned thousandths,double now);     // where the volume pot stands; it has the volume until the arrows change it, and again once it turns
    bool input(const md::Command& c){return instrument_.input(c);}            // for tests
    int store(const md::StorageRequest& r){return instrument_.storage(r);}   // for tests
private:
    unsigned relief_=0;double relieved_=-10,restarted_=-10;
    PanelInstrument instrument_;
    md::BasicController<PanelInstrument> controller_;
    std::uint64_t held_=0;
    unsigned loudness_=500;                        // hundredths of a step of the volume
    int pot_=-1;bool arrows_have_volume_=false;
    PanelInstrument::Playhead at_;
    double step_at_[16]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},repeat_at_=0,volume_until_=0,settle_at_=0;
    int arrow_=0,notice_=0;
    int knob_=0,knob_page_=-1;                     // the value of the page that SHIFT with the arrows turns
    bool arrow_knob_=false,arrow_fx_=false,arrow_window_=false,repeating_=false;   // the arrow turns DRIVE or TYPE, or a value of PAGE SETUP or TEMPO; it is held long enough to repeat
    void change(unsigned sw,bool down,double now);
    bool free_arrows(double now) const;
    void nudge(int sw,double now);
    void turn(int control,int direction,double now);   // one step of a value, as from its encoder
    std::array<md::KnobSpeed,9> knob_speed_{};
    std::array<double,9> push_at_{};              // when an encoder was pressed; -1 once it was turned
    int knobs(double now) const;                   // how many the page has, 0 = none here
    void storage();
};
