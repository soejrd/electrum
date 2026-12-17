#pragma once
// STM32 ROM bootloader client (ST AN3155, USART), independent of the hardware:
// Port supplies send(byte), receive(byte&, timeout_ms) and drain().
#include <cstddef>
#include <cstdint>

template <class Port> class Stm32Rom {
  public:
    static constexpr std::uint32_t flash_base = 0x08000000u, page_size = 2048;
    static constexpr unsigned bank1_pages = 64; // ROM V9.2 cannot multi-erase bank 2; stay in bank 1
    explicit Stm32Rom(Port& port) : port_(port) {}
    const char* error = "";

    // The ROM measures the baud rate on the first 0x7F and answers ACK; once
    // it is synchronised a lone 0x7F is half a command, answered NACK.
    bool sync() {
        for(int i = 0; i < 3; ++i) {
            port_.drain();
            port_.send(0x7F);
            std::uint8_t b;
            if(port_.receive(b, 200) && (b == ack || b == nack)) return true;
        }
        // Stray bytes may have left the loader in the middle of a command. Feed it until
        // that ends with a refusal, at most one full data block with its length and check.
        for(int i = 0; i < 260; ++i) {
            port_.send(0x7F);
            std::uint8_t b;
            if(port_.receive(b, 2) && (b == ack || b == nack)) { port_.receive(b, 50); port_.drain(); return true; }
        }
        return fail("no answer");
    }
    bool version(std::uint8_t& v) {
        std::uint8_t n, b;
        if(!command(0x00) || !port_.receive(n, 100) || !port_.receive(v, 100)) return fail("version");
        for(unsigned i = 0; i < n; ++i) if(!port_.receive(b, 100)) return fail("version list");
        return acked(100, "version end");
    }
    bool id(std::uint16_t& v) {
        std::uint8_t n, h, l;
        if(!command(0x02) || !port_.receive(n, 100) || n != 1 || !port_.receive(h, 100) || !port_.receive(l, 100)) return fail("chip id");
        v = std::uint16_t(h << 8 | l);
        return acked(100, "chip id end");
    }
    bool read(std::uint32_t at, std::uint8_t* data, std::size_t size) {
        if(!command(0x11) || !address(at)) return fail("read refused");
        const std::uint8_t n = std::uint8_t(size - 1);
        port_.send(n); port_.send(std::uint8_t(~n));
        if(!acked(200, "read length")) return false;
        for(std::size_t i = 0; i < size; ++i) if(!port_.receive(data[i], 100)) return fail("read data");
        return true;
    }
    bool write(std::uint32_t at, const std::uint8_t* data, std::size_t size) {
        if(!command(0x31) || !address(at)) return fail("write refused");
        std::uint8_t sum = std::uint8_t(size - 1);
        port_.send(sum);
        for(std::size_t i = 0; i < size; ++i) { port_.send(data[i]); sum ^= data[i]; }
        port_.send(sum);
        return acked(1000, "write");
    }
    bool erase(unsigned page) {
        if(!command(0x44)) return fail("erase refused");
        const std::uint8_t b[4] = {0, 0, std::uint8_t(page >> 8), std::uint8_t(page)};
        std::uint8_t sum = 0;
        for(std::uint8_t v : b) { port_.send(v); sum ^= v; }
        port_.send(sum);
        return acked(3000, "erase");
    }
    bool go(std::uint32_t at) { return command(0x21) && address(at) ? true : fail("start"); }

    // Page 0 is erased first and the first block is written last, after all the
    // rest has been verified. An interrupted update therefore leaves the first
    // word blank, and the chip returns to this ROM loader at the next power-up.
    template <class Progress> bool program(const std::uint8_t* image, std::size_t size, Progress&& progress) {
        const unsigned pages = unsigned((size + page_size - 1) / page_size);
        if(size < 8 || pages > bank1_pages) return fail("image size");
        for(unsigned p = 0; p < pages; ++p) if(!erase(p)) return false;
        progress("erased");
        for(std::size_t at = block; at < size; at += block) if(!write_checked(image, size, at)) return false;
        progress("body written and verified");
        return write_checked(image, size, 0);
    }

  private:
    static constexpr std::uint8_t ack = 0x79, nack = 0x1F;
    static constexpr std::size_t block = 256;
    Port& port_;
    bool fail(const char* what) { error = what; return false; }
    bool acked(unsigned ms, const char* what) {
        std::uint8_t b;
        return port_.receive(b, ms) && b == ack ? true : fail(what);
    }
    bool command(std::uint8_t c) {
        port_.drain();
        port_.send(c); port_.send(std::uint8_t(~c));
        return acked(200, "command");
    }
    bool address(std::uint32_t at) {
        std::uint8_t sum = 0;
        for(int s = 24; s >= 0; s -= 8) { const std::uint8_t b = std::uint8_t(at >> s); port_.send(b); sum ^= b; }
        port_.send(sum);
        return acked(200, "address");
    }
    bool write_checked(const std::uint8_t* image, std::size_t size, std::size_t at) {
        std::uint8_t out[block], in[block];
        const std::size_t n = size - at < block ? size - at : block, padded = (n + 7) & ~std::size_t(7);
        for(std::size_t i = 0; i < padded; ++i) out[i] = i < n ? image[at + i] : 0xFF;
        if(!write(flash_base + at, out, padded) || !read(flash_base + at, in, padded)) return false;
        for(std::size_t i = 0; i < padded; ++i) if(in[i] != out[i]) return fail("verify mismatch");
        return true;
    }
};
