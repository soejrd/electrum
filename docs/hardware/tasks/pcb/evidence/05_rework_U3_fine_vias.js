// Local U3 escape vias use the native board minimum 0.5/0.3 mm; .61 mm vias choke the .5 mm pad-pitch escape channels. Global board DRC stays unchanged.
// Rework the complete coupled U3 signal escape cluster, preserving power, USB and local critical loops.
stack({boardThicknessMm:1.6,fallbackCopperThicknessOz:1,layers:[{kind:"copper",name:"TOP",thicknessOz:1},{kind:"copper",name:"BOTTOM",thicknessOz:1}]});
const signals=["CC_INT_N", "CC_SCL", "CC_SDA", "EFUSE_FLT", "ENC1_A", "ENC1_B", "ENC2_A", "ENC2_B", "ENC3_A", "ENC3_B", "ENC4_A", "ENC4_B", "ENC5_A", "ENC5_B", "ENC6_A", "ENC6_B", "ENC7_A", "ENC7_B", "ENC8_A", "ENC8_B", "ENC9_A", "ENC9_B", "ENC9_SW_D", "G0_PB12_EFUSE_EN", "MATRIX_COL1", "MATRIX_COL2", "MATRIX_COL3", "MATRIX_COL4", "MATRIX_COL5", "MATRIX_COL6", "MATRIX_COL7", "MATRIX_COL8", "MATRIX_COL9", "MATRIX_ROW1", "MATRIX_ROW2", "MATRIX_ROW3", "MATRIX_ROW4", "MATRIX_ROW5", "MCU_LED", "NRST", "OLED_SCL", "OLED_SDA", "PANEL_MAIN_RX", "PANEL_MAIN_TX", "POWER_RED", "SEED3V3_SENSE", "SWCLK_BOOT0", "SWDIO", "VBUS_SENSE", "VOLUME"];
clearRouting({nets:signals,items:["tracks","vias"]});
onlyNets(...signals);
for(const n of signals)signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.127,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:["TOP","BOTTOM"],via:{diameterMm:.5,drillMm:.3,minDiameterMm:.5,minDrillMm:.3}});
// Full-cluster normal routing failed at U3; use the open package underside for staggered via escapes.
fanout(component("U3"),{method:"underpad"});
runRouting();
