#pragma once
#include "catalog.h"
#include <array>
#include <cstdint>
#include <string_view>
namespace md {
// Which SOURCE controls have hundredths, one bit each: those where a fraction changes the sound. The other controls
// round to whole values inside, as those of the EFM machines other than BD do, or choose from a list. Measured by fractions() in tests/instrument_panel_test.cpp.
constexpr std::uint8_t fine_mask(std::string_view name){
    if(name==std::string_view("EFM_BD"))return 0xFF;
    if(name==std::string_view("TRX_BD"))return 0xFF;
    if(name==std::string_view("TRX_SD"))return 0xB5;
    if(name==std::string_view("TRX_XT"))return 0x7F;
    if(name==std::string_view("TRX_CP"))return 0xA3;
    if(name==std::string_view("TRX_RS"))return 0x05;
    if(name==std::string_view("TRX_CB"))return 0x3B;
    if(name==std::string_view("TRX_CH"))return 0x1E;
    if(name==std::string_view("TRX_OH"))return 0x1E;
    if(name==std::string_view("TRX_CY"))return 0x1F;
    if(name==std::string_view("TRX_MA"))return 0x7F;
    if(name==std::string_view("TRX_CL"))return 0x35;
    if(name==std::string_view("TRX_XC"))return 0x7D;
    if(name==std::string_view("TRX_B2"))return 0xBC;
    if(name==std::string_view("PI_BD"))return 0x33;
    if(name==std::string_view("PI_SD"))return 0xBF;
    if(name==std::string_view("PI_MT"))return 0xD7;
    if(name==std::string_view("PI_ML"))return 0x0F;
    if(name==std::string_view("PI_RS"))return 0x1F;
    if(name==std::string_view("PI_RC"))return 0x1D;
    if(name==std::string_view("PI_CC"))return 0x19;
    if(name==std::string_view("PI_HH"))return 0x1D;
    if(name==std::string_view("FM+STAT"))return 0xEE;
    if(name==std::string_view("GND_SIN"))return 0xFF;
    if(name==std::string_view("GND_NOIS"))return 0x03;
    if(name==std::string_view("GND_PERC"))return 0x7F;
    if(name==std::string_view("SID_6581"))return 0xC3;
    if(name==std::string_view("FM+PAR"))return 0xEA;
    if(name==std::string_view("FM+DYN"))return 0xFF;
    if(name==std::string_view("SWAV_SAW"))return 0xFF;
    if(name==std::string_view("SWAV_PUL"))return 0xBF;
    if(name==std::string_view("SWAV_ENS"))return 0xF8;
    if(name==std::string_view("DIGI_WAV"))return 0x6F;
    if(name==std::string_view("VOX_6"))return 0x0B;
    if(name==std::string_view("BOHM_KICK"))return 0xFF;
    if(name==std::string_view("808_BD"))return 0x5F;
    if(name==std::string_view("808_SD"))return 0x2F;
    if(name==std::string_view("808_LT"))return 0x17;
    if(name==std::string_view("808_MT"))return 0x17;
    if(name==std::string_view("808_HT"))return 0x17;
    if(name==std::string_view("808_LC"))return 0x17;
    if(name==std::string_view("808_MC"))return 0x17;
    if(name==std::string_view("808_HC"))return 0x17;
    if(name==std::string_view("808_RS"))return 0x17;
    if(name==std::string_view("808_CL"))return 0x17;
    if(name==std::string_view("808_MA"))return 0x2F;
    if(name==std::string_view("808_CP"))return 0x17;
    if(name==std::string_view("808_CB"))return 0x17;
    if(name==std::string_view("808_CH"))return 0x17;
    if(name==std::string_view("808_OH"))return 0x17;
    if(name==std::string_view("808_CY"))return 0x15;
    return 0;
}
inline constexpr auto fine_controls=[]{std::array<std::uint8_t,machine_count> m{};for(int i=0;i<machine_count;++i)m[std::size_t(i)]=fine_mask(machine_names[i]);return m;}();
}
