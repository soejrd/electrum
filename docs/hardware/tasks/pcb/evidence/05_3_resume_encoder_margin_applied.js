// Phase 5.3 resume: encoder_1; retain all existing tracks and board rules.
onlyNets(...["ENC2_A", "ENC2_B", "ENC3_A", "ENC3_B"]);
for(const n of ["ENC2_A", "ENC2_B", "ENC3_A", "ENC3_B"]) signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.127,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
runRouting();
