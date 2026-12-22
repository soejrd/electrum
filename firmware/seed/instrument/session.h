#pragma once
// The instrument as the panel sees it: patterns, the emulator's own button rules,
// and what the screen and lights show. Runs in the main loop; the audio callback only
// reads the SoundGrid. No hardware access: the desktop test runs the same class.
#include "voice_pool.h"
#include "../../g0/common/link.h"
#include "core/controller.h"
#include "store.h"
#include <bitset>

// Holds the patterns and carries out the Controller's commands.
class PanelInstrument {
public:
    static constexpr unsigned pattern_count=md::project_patterns;   // a new project: bank A the sixteen TRX beats, the rest empty
    struct Memory { md::InstrumentSnapshot patterns[pattern_count],kept[pattern_count],undo,blank,spare; std::uint8_t swing[pattern_count]; std::uint32_t saved[pattern_count]; ProjectStore::Memory store; md::Catalogue catalogue;
        PackedSound preset[md::preset_slots]; PackedKit kit[md::kit_slots]; unsigned presets,kits; };   // the libraries; factory kits first
    PanelInstrument(Memory& memory,SoundGrid& grid,FlashPort& flash):m_(memory),grid_(grid),store_(flash,memory.store){}
    void init();                                   // opens the project saved or loaded last
    const md::InstrumentSnapshot& look() const {return m_.patterns[current_];}
    bool input(const md::Command&);
    void select(unsigned pattern);                 // at the first step while playing
    void follow(unsigned step);                    // step now sounding; takes over a queued pattern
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
private:
    Memory& m_;
    SoundGrid& grid_;
    bool sounds_wait_=false,queue_waits_=false;    // voices still to build, for this pattern or the queued one
    unsigned current_=0,queued_=pattern_count,step_=0;
    ProjectStore store_;
    std::bitset<pattern_count> kept_,changed_;     // has a temporary save; differs from the saved project
    unsigned saved_mutes_=0;
    bool touched_=false;
    int cleared_=-2;                               // what `undo` would bring back
    bool playing_=false;
    static int velocity(const md::InstrumentSnapshot&,int track,int step);
    void send_step(int track,int step);
    void send_all(const md::InstrumentSnapshot&,PatternGrid::Side&,unsigned swing);
    void send_mutes();
    void send_sounds();
    bool withdraw();                               // the queued pattern; false when it went live just now
    int partly(const md::StorageRequest&);         // reloads the kit, a sound or a page
    bool keep_library(ProjectStore::Library);
    int lock_sound(int track,unsigned steps,int preset);   // preset -1 takes the locks away
    void carry_over(unsigned from,unsigned to);
    void replace(const md::InstrumentSnapshot&,unsigned swing);
    void factory(unsigned pattern,md::InstrumentSnapshot&,std::uint8_t& swing) const;
    void base(unsigned pattern,md::InstrumentSnapshot&,std::uint8_t& swing) const;   // as in the saved project
    std::uint32_t check(const md::InstrumentSnapshot&,unsigned swing);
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
    void panel_look(int display,int saver,int leds,int colours){controller_.set_panel_look(display,saver,leds,colours);}   // what the panel keeps
    void held(std::uint64_t switches,double now);  // bit = SW number; presses and releases follow from changes
    void tick(unsigned step,double now);
    void lights(std::uint8_t out[LINK_LIGHT_BYTES],double now) const;
    void screen(std::uint8_t out[LINK_SCREEN_BYTES],double now) const;
    const PanelInstrument& instrument() const {return instrument_;}
    unsigned volume() const {return volume_;}      // 0..10
    bool input(const md::Command& c){return instrument_.input(c);}            // for tests
    int store(const md::StorageRequest& r){return instrument_.storage(r);}   // for tests
private:
    PanelInstrument instrument_;
    md::BasicController<PanelInstrument> controller_;
    std::uint64_t held_=0;
    unsigned volume_=5,step_=0;
    double step_at_=-1,repeat_at_=0,volume_until_=0,settle_at_=0;
    int arrow_=0,notice_=0;
    bool arrow_fx_=false,repeating_=false;         // the arrow turns DRIVE or TYPE; it is held long enough to repeat
    void change(unsigned sw,bool down,double now);
    bool free_arrows(double now) const;
    void nudge(int sw,double now);
    void storage();
};
