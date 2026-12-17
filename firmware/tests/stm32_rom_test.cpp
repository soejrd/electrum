// Checks the Seed's STM32 ROM-loader client against a simulated AN3155 chip.
#include "../seed/g0-flasher/stm32_rom.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <vector>
struct Chip {
    std::vector<std::uint8_t> flash = std::vector<std::uint8_t>(256 * 1024, 0x00), in;
    std::deque<std::uint8_t> out;
    bool synced = false, started = false;
    int state = 0; std::uint8_t cmd = 0; std::uint32_t at = 0;
    int writes_left = -1; // power cut after this many writes
    void put(std::uint8_t b) { out.push_back(b); }
    void send(std::uint8_t b) {
        if(writes_left == 0) return;
        if(!synced) { if(b == 0x7F) { synced = true; put(0x79); } return; }
        in.push_back(b);
        if(state == 0) {
            if(in.size() < 2) { if(b == 0x7F) { in.clear(); put(0x1F); } return; }
            cmd = in[0]; assert(std::uint8_t(~in[0]) == in[1]); in.clear(); put(0x79);
            if(cmd == 0x00) { put(2); put(0x31); put(0x00); put(0x02); put(0x79); }
            else if(cmd == 0x02) { put(1); put(0x04); put(0x67); put(0x79); }
            else state = cmd == 0x44 ? 2 : 1;
        } else if(state == 1) {
            if(in.size() < 5) return;
            assert((in[0] ^ in[1] ^ in[2] ^ in[3]) == in[4]);
            at = std::uint32_t(in[0]) << 24 | in[1] << 16 | in[2] << 8 | in[3]; in.clear(); put(0x79);
            at -= 0x08000000u; state = cmd == 0x21 ? (started = true, 0) : 2;
        } else if(cmd == 0x11) {
            if(in.size() < 2) return;
            assert(std::uint8_t(~in[0]) == in[1]); put(0x79);
            for(unsigned i = 0; i <= in[0]; ++i) put(flash[at + i]);
            in.clear(); state = 0;
        } else if(cmd == 0x31) {
            if(in.size() < std::size_t(in[0]) + 3) return;
            std::uint8_t x = 0; for(auto v : in) x ^= v; assert(x == 0);
            const unsigned n = in[0] + 1u; assert(n % 8 == 0 && at % 8 == 0);
            for(unsigned i = 0; i < n; ++i) { assert(flash[at + i] == 0xFF); flash[at + i] = in[1 + i]; }
            put(0x79); in.clear(); state = 0; if(writes_left > 0) --writes_left;
        } else if(cmd == 0x44) {
            if(in.size() < 5) return;
            assert(in[0] == 0 && in[1] == 0 && (in[2] ^ in[3]) == in[4]);
            const unsigned p = in[2] << 8 | in[3]; assert(p < 64);
            for(unsigned i = 0; i < 2048; ++i) flash[p * 2048 + i] = 0xFF;
            put(0x79); in.clear(); state = 0;
        }
    }
    bool receive(std::uint8_t& b, unsigned) { if(out.empty()) return false; b = out.front(); out.pop_front(); return true; }
    void drain() { out.clear(); }
};
int main() {
    for(std::size_t size : {8u, 255u, 256u, 257u, 5996u, 126u * 1024u}) {
        std::vector<std::uint8_t> image(size);
        for(std::size_t i = 0; i < size; ++i) image[i] = std::uint8_t(i * 31 + 7);
        Chip chip; Stm32Rom<Chip> rom(chip);
        std::uint8_t v; std::uint16_t id;
        assert(rom.sync() && rom.sync() && rom.version(v) && v == 0x31 && rom.id(id) && id == 0x467);
        assert(rom.program(image.data(), size, [](const char*) {}));
        for(std::size_t i = 0; i < size; ++i) assert(chip.flash[i] == image[i]);
        assert(chip.flash[200 * 1024] == 0); // pages outside the image untouched
        assert(rom.go(rom.flash_base) && chip.started);
    }
    Chip cut; cut.writes_left = 5; Stm32Rom<Chip> rom(cut);
    std::vector<std::uint8_t> image(5996, 0x11);
    assert(rom.sync() && !rom.program(image.data(), image.size(), [](const char*) {}));
    for(int i = 0; i < 8; ++i) assert(cut.flash[i] == 0xFF); // still boots to the ROM loader
    std::puts("stm32_rom ok");
}
