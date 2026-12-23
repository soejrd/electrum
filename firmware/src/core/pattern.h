// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <string>
#include "fx_parameters.h"
#include "step_clock.h"
#include "trigger_params.h"
namespace md {
constexpr int pattern_tracks=16, pattern_steps=max_steps;
// Locks of a step, one byte each: -1 = none.
using Locks=std::array<std::int8_t,8>;
constexpr Locks no_locks{{-1,-1,-1,-1,-1,-1,-1,-1}};
// Step patterns of ACCENT and SLIDE, bit = step: [0] ALL, [1] bit per track that has its own, [2+t] that track's.
using StepMasks=std::array<std::uint64_t,18>;
struct PatternStep {
    int trig=0;
    std::array<Locks,4> extra_locks{{no_locks,no_locks,no_locks,no_locks}};
    Locks filter_locks=no_locks,resonator_locks=no_locks,amp_locks=no_locks,source_locks=no_locks,trigger_locks=no_locks;
};
struct PatternTrack {
    int machine=0;
    std::array<FxValues,4> extra{{track_fx_defaults,lfo_defaults,lfo_defaults,level_defaults}};
    FxValues filter=filter_defaults,resonator=resonator_defaults,amp=amp_defaults;
    std::array<int,8> source{{64,64,64,64,64,64,64,64}};
    TriggerValues trigger=trigger_defaults;
    std::array<PatternStep,pattern_steps> steps{};
};
struct Pattern {
    std::array<FxValues,global_page_count> master=master_page_defaults;
    std::array<std::array<Locks,global_page_count>,pattern_steps> master_locks=[] {std::array<std::array<Locks,global_page_count>,pattern_steps> a{};for(auto& s:a)s.fill(no_locks);return a;}();
    std::array<char,33> name{{'U','N','T','I','T','L','E','D',0}};
    int tempo=120;
    int accent_amount=8;StepMasks accent{},slide{};   // amount 0..15
    Timing timing=default_timing();
    int mutes=0;   // pattern mutes, bit per track; global mutes belong to the project and are not stored here
    std::array<PatternTrack,pattern_tracks> tracks{};
};
enum class PatternPart { Whole, Kit, Sequence, SourcePage, TriggerPage, Preset, FilterPage, ResonatorPage, AmpPage, FxPage, Lfo1Page, Lfo2Page, MixerPage, MasterPage, CompressorPage, DelayPage, ReverbPage };
bool valid_pattern(const Pattern&);
// PAGE SETUP made a pattern longer: page `to` of an accent or slide pattern becomes a copy of page `from`, if it is empty.
inline void extend_mask(std::uint64_t& mask,int from,int to){if(!(mask>>to*page_steps&0xFFFF))mask|=(mask>>from*page_steps&0xFFFF)<<to*page_steps;}
std::string encode_pattern(const Pattern&);
bool decode_pattern(const std::string&,Pattern&,std::string& error);
}
namespace md {
// Restore points are portable state, separate from OS files and live DSP.
enum class StorageAction { None, TempSave, TempReload, SaveWhole, SaveKit, SaveSequence, ReloadWhole, ReloadKit, ReloadSequence, ReloadSource, ReloadTrigger, ReloadPreset, ReloadFilter, ReloadResonator, ReloadAmp, ReloadFx, ReloadLfo1, ReloadLfo2, ReloadMixer, ReloadMaster, ReloadCompressor, ReloadDelay, ReloadReverb,
    // With projects (project.h). slot: pattern, project or preset number; name where one is asked for.
    SelectPattern, SaveProject, SaveProjectAs, LoadProject, NewProject, RenameProject, ProtectProject, DeleteProject, SavePreset, LoadPreset, DeletePreset,
    // Where the host has them (Catalogue::library). LockPreset: steps, slot -1 takes the lock away.
    LockPreset, SaveLibraryKit, LoadLibraryKit, DeleteLibraryKit };
class PatternHistory {
    Pattern saved_{},temporary_{};
    bool has_saved_=false,has_temporary_=false;
public:
    bool prepare(StorageAction,const Pattern& current,Pattern& target);
    void saved(const Pattern& p){saved_=p;has_saved_=true;}
    void temporary(const Pattern& p){temporary_=p;has_temporary_=true;}
    const Pattern* permanent()const{return has_saved_?&saved_:nullptr;}
    const Pattern* restore()const{return has_temporary_?&temporary_:permanent();}
};
Pattern merge_pattern(const Pattern& saved,const Pattern& current,PatternPart part);
}
