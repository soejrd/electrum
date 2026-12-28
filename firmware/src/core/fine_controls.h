#pragma once
#include "catalog.h"
#include <array>
#include <cstdint>
#include <string_view>
namespace md {
// Which SOURCE controls have hundredths, one bit each: those where a fraction changes the sound. The other controls and machines
// round to whole values inside, as the EFM machines other than BD do. Measured by fractions() in tests/instrument_panel_test.cpp.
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
    return 0;
}
inline constexpr auto fine_controls=[]{std::array<std::uint8_t,machine_count> m{};for(int i=0;i<machine_count;++i)m[std::size_t(i)]=fine_mask(machine_names[i]);return m;}();
}
