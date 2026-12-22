#pragma once
// The instrument as the panel sees it: patterns, the emulator's own button rules,
// and what the screen and lights show. Runs in the main loop; the audio callback only
// reads the PatternGrid. No hardware access: the desktop test runs the same class.
#include "../panel-beat/pattern_grid.h"
#include "../../g0/common/link.h"
#include "core/controller.h"

// Holds the patterns and carries out the Controller's commands.
class PanelInstrument {
public:
    static constexpr unsigned pattern_count=32;   // bank A: the sixteen TRX beats, bank B: empty
    struct Memory { md::InstrumentSnapshot patterns[pattern_count],saved[pattern_count],undo; std::uint8_t swing[pattern_count]; };
    PanelInstrument(Memory& memory,PatternGrid& grid):m_(memory),grid_(grid){}
    void init();
    const md::InstrumentSnapshot& look() const {return m_.patterns[current_];}
    bool input(const md::Command&);
    void select(unsigned pattern);                 // at the first step while playing
    void follow(unsigned step);                    // step now sounding; takes over a queued pattern
    void save(){m_.saved[current_]=m_.patterns[current_];has_saved_|=1u<<current_;}
    bool reload();
    void clear(int track);                         // trigs of one track, or all (-1); again to undo
    bool playing() const {return playing_;}
    unsigned current() const {return current_;}
    unsigned queued() const {return queued_;}      // pattern_count = none
    bool used(unsigned pattern) const;
private:
    Memory& m_;
    PatternGrid& grid_;
    unsigned current_=0,queued_=pattern_count,step_=0;
    std::uint32_t has_saved_=0;
    int cleared_=-2;                               // what `undo` would bring back
    bool playing_=false;
    static int velocity(const md::InstrumentSnapshot&,int track,int step);
    void send_step(int track,int step);
    void send_all(const md::InstrumentSnapshot&,PatternGrid::Side&,unsigned swing);
    void send_mutes();
    void carry_over(unsigned from,unsigned to);
};

class PanelSession {
public:
    PanelSession(PanelInstrument::Memory& memory,PatternGrid& grid):instrument_(memory,grid),controller_(instrument_){}
    void init(){instrument_.init();}
    void boot(double now){controller_.start_boot(now);}   // BURST animation when the panel first answers
    void panel_look(int display,int saver,int leds,int colours){controller_.set_panel_look(display,saver,leds,colours);}   // what the panel keeps
    void held(std::uint64_t switches,double now);  // bit = SW number; presses and releases follow from changes
    void tick(unsigned step,double now);
    void lights(std::uint8_t out[LINK_LIGHT_BYTES],double now) const;
    void screen(std::uint8_t out[LINK_SCREEN_BYTES],double now) const;
    const PanelInstrument& instrument() const {return instrument_;}
    unsigned volume() const {return volume_;}      // 0..10
private:
    PanelInstrument instrument_;
    md::BasicController<PanelInstrument> controller_;
    std::uint64_t held_=0;
    unsigned volume_=5,bank_=0,step_=0;
    double step_at_=-1,repeat_at_=0,volume_until_=0,notice_at_=0;
    int arrow_=0;
    void change(unsigned sw,bool down,double now);
    bool free_arrows(double now) const;
    void nudge(int sw,double now);
    void storage(double now);
};
