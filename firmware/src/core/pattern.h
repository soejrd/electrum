// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <string>
#include "fx_parameters.h"
namespace md {
constexpr int pattern_tracks=16, pattern_steps=16;
struct PatternStep {
    int trig=0;
    FxValues filter_locks{{-1,-1,-1,-1,-1,-1,-1,-1}},resonator_locks{{-1,-1,-1,-1,-1,-1,-1,-1}},amp_locks{{-1,-1,-1,-1,-1,-1,-1,-1}};
    std::array<int,8> source_locks{{-1,-1,-1,-1,-1,-1,-1,-1}};
    std::array<int,4> trigger_locks{{-1,-1,-1,-1}};
};
struct PatternTrack {
    int machine=0;
    FxValues filter=filter_defaults,resonator=resonator_defaults,amp=amp_defaults;
    std::array<int,8> source{{64,64,64,64,64,64,64,64}};
    std::array<int,4> trigger{{60,127,16,100}};
    std::array<PatternStep,pattern_steps> steps{};
};
struct Pattern {
    std::array<char,33> name{{'U','N','T','I','T','L','E','D',0}};
    int tempo=120;
    std::array<PatternTrack,pattern_tracks> tracks{};
};
enum class PatternPart { Whole, Kit, Sequence, SourcePage, TriggerPage, Preset, FilterPage, ResonatorPage, AmpPage };
bool valid_pattern(const Pattern&);
std::string encode_pattern(const Pattern&);
bool decode_pattern(const std::string&,Pattern&,std::string& error);
}
namespace md {
// Restore points are portable state, separate from OS files and live DSP.
enum class StorageAction { None, TempSave, TempReload, SaveWhole, SaveKit, SaveSequence, ReloadWhole, ReloadKit, ReloadSequence, ReloadSource, ReloadTrigger, ReloadPreset, ReloadFilter, ReloadResonator, ReloadAmp };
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
