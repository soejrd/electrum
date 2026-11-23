// Representative simultaneous MCU/control passages, not complete control routing.
onlyNets("MATRIX_ROW1","MATRIX_ROW2","MATRIX_COL1","MATRIX_COL8","ENC1_A","ENC1_B","ENC9_A","ENC9_B","OLED_SCL","OLED_SDA","SWDIO","SWCLK_BOOT0");
for(const name of ["MATRIX_ROW1","MATRIX_ROW2","MATRIX_COL1","MATRIX_COL8","ENC1_A","ENC1_B","ENC9_A","ENC9_B","OLED_SCL","OLED_SDA","SWDIO","SWCLK_BOOT0"])
 signalNet(name,{trackWidthMm:.254,minTrackWidthMm:.254,allowedLayers:["TOP","BOTTOM"],viaPreference:"avoid"});
runRouting();
