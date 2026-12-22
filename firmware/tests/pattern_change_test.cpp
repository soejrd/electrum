// SPDX-License-Identifier: MIT
// Changing patterns: at the first step while playing, sounds ring until the track's next hit, chunk size does not matter.
#include "core/instrument.h"
#include <cassert>
#include <iostream>
#include <memory>
namespace {
md::Pattern pattern(int machine,int tempo){
    md::Pattern p;p.tempo=tempo;
    for(int t=0;t<16;++t){p.tracks[t].machine=machine;for(int c=0;c<8;++c)p.tracks[t].source[c]=md::machine_defaults[machine][c];}
    return p;
}
struct Run {
    std::unique_ptr<md::Instrument> i=std::make_unique<md::Instrument>();std::vector<float> out;int chunk=256;
    void render(int frames){std::size_t at=out.size();out.resize(at+std::size_t(frames)*2);for(int n=0;n<frames;n+=chunk)i->render(out.data()+at+n*2,unsigned(std::min(chunk,frames-n)));}
    double energy(int from,int to)const{double e=0;for(int n=from*2;n<to*2;++n)e+=out[std::size_t(n)]*out[std::size_t(n)];return e;}
    md::InstrumentSnapshot look()const{return i->look();}
    void load(const md::Pattern& p){assert(i->begin_pattern(&p));i->render(nullptr,0);md::Pattern old;assert(i->finish_pattern(old));}
};
const int step120=5513,bar120=int(44100.0*60/(120*4)*16+1);
}
int main(){
    md::Pattern a=pattern(0,120),b=pattern(1,150);
    a.tracks[0].steps[14].trig=1;b.name={{'B',0}};b.mutes=1<<3;
    {   // Stopped: at once. The pattern that was left comes back with its latest edits.
        Run r;r.load(a);assert(r.i->input({md::CommandKind::Tempo,0,0,0,1}));
        assert(r.i->queue_pattern(b,17));r.render(1);auto s=r.look();
        assert(s.pattern==17&&s.queued==-1&&s.tempo==150&&s.tracks[0].machine==1&&s.tracks[3].muted==2);
        assert(!r.i->queue_pattern(a,0));   // collect the old one first
        md::Pattern left;int id=-1;assert(r.i->finish_change(left,id)&&id==0&&left.tempo==121&&left.tracks[0].machine==0);
        r.render(1);md::Pattern now;assert(r.i->begin_pattern());r.render(1);assert(r.i->finish_pattern(now,&id)&&id==17&&now.tempo==150);
    }
    {   // Playing: at the first step, and the last queued pattern wins.
        Run r;r.load(a);assert(r.i->input({md::CommandKind::Play}));r.render(step120*3);
        assert(r.i->queue_pattern(a,5)&&r.i->queue_pattern(b,6));r.render(step120);assert(r.look().pattern==0&&r.look().queued==6);
        r.render(bar120-step120*4-600);assert(r.look().pattern==0&&r.look().step==15);r.render(1200);assert(r.look().pattern==6&&r.look().step==0&&r.look().queued==-1);
    }
    {   // The kick on step 15 rings on in a pattern without hits, exactly as when nothing changes.
        Run same,other;md::Pattern quiet=pattern(1,120),still=a;still.tracks[0].steps[14].trig=0;
        for(auto* r:{&same,&other}){r->load(a);r->i->input({md::CommandKind::Play});r->render(step120);r->i->queue_pattern(r==&same?still:quiet,1);r->render(bar120+step120*4);}
        assert(same.energy(bar120+100,bar120+4000)>1e-3);
        assert(same.out==other.out);
        // A pattern mute of the new pattern does not cut the tail either.
        Run muted;quiet.mutes=1;muted.load(a);muted.i->input({md::CommandKind::Play});muted.render(step120);muted.i->queue_pattern(quiet,1);muted.render(bar120+step120*4);assert(muted.out==same.out);
    }
    {   // The first hit of the new pattern has the new sound from its first sample, whatever the chunk size.
        md::Pattern first=pattern(1,120);first.tracks[0].steps[0].trig=first.tracks[0].steps[4].trig=1;first.tracks[0].steps[4].source_locks[0]=20;first.tracks[0].amp[1]=30;
        Run big,small,fresh;small.chunk=7;
        for(auto* r:{&big,&small}){md::Pattern empty=pattern(0,120);r->load(empty);r->i->input({md::CommandKind::Play});r->render(1000);r->i->queue_pattern(first,1);r->render(bar120*2);}
        for(std::size_t n=0;n<big.out.size();++n)assert(big.out[n]==small.out[n]);
        fresh.load(first);fresh.i->input({md::CommandKind::Play});fresh.render(bar120);
        const double want=fresh.energy(0,step120*3),got=big.energy(bar120-2,bar120-2+step120*3);
        assert(want>1e-3&&std::abs(got/want-1)<.02);
    }
    {   // Withdrawing after the last step was scheduled still plays the current pattern's first step.
        md::Pattern beat=pattern(0,120);beat.tracks[0].steps[0].trig=1;Run r;r.load(beat);r.i->input({md::CommandKind::Play});r.render(step120);
        r.i->queue_pattern(b,1);r.render(bar120-step120*2+2000);assert(r.look().step==15);assert(r.i->cancel_change());const int at=int(r.out.size()/2);r.render(step120*2);
        assert(r.look().pattern==0&&r.energy(at+step120-1500,at+step120*2)>1e-3);
    }
    std::cout<<"PASS pattern change: first step, tails, takeover, withdrawal\n";
}
