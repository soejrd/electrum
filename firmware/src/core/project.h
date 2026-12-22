// SPDX-License-Identifier: MIT
// A project in memory: eight banks of sixteen patterns, each with its working copy, its saved copy and its temporary
// restore point. Control owner only; files belong to the host.
#pragma once
#include <cstdint>
#include <vector>
#include "pattern.h"
namespace md {
constexpr int project_patterns=128,project_slots=128,preset_slots=2048,kit_slots=128,title_length=12;

// A sound for the library: the machine with its SYNTH, FILTER, RESONATOR, AMP, FX and LFO settings. Not the level or the steps.
struct Preset { std::array<char,title_length+1> name{};PatternTrack sound{}; };
std::string encode_preset(const Preset&);
bool decode_preset(const std::string&,Preset&,std::string& error);

// What the panel lists. The host fills it in; the controller only reads.
struct Catalogue {
    struct Slot { char name[title_length+1]={};std::uint8_t flags=0; };   // flags: 1 used, 2 protected
    Slot projects[project_slots]{};
    char presets[preset_slots][title_length+1]={};
    char kits[kit_slots][title_length+1]={};
    int kit_count=0,kit_fixed=0;                  // the first kit_fixed ones cannot be deleted
    bool library=false;                           // the host has preset locks and a kit library
    int preset_count=0,project=0;                 // project: the loaded slot
    bool changed=false;                           // edits that are not in the saved project
    std::uint8_t used[project_patterns]={};       // patterns with steps
};

class Project {
    struct Entry { Pattern working;PatternHistory history; };
    std::vector<Entry> entries_=std::vector<Entry>(project_patterns);
public:
    Pattern& working(int n){return entries_[std::size_t(n)].working;}
    PatternHistory& history(int n){return entries_[std::size_t(n)].history;}
    // Working copy and saved copy alike; the temporary restore point goes, as after loading a project.
    void load(int n,const Pattern& p){auto& e=entries_[std::size_t(n)];e.working=p;e.history=PatternHistory{};e.history.saved(p);}
    static bool used(const Pattern& p){for(const auto& t:p.tracks)for(const auto& s:t.steps)if(s.trig)return true;return false;}
};

// A new project: the sixteen TRX beats in bank A, the other banks without steps, all on the same kit as the board.
Pattern factory_pattern(int n);
}
