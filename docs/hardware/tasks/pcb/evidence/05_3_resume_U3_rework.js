// Authorize scoped rework of two existing U3 signal routes identified by
// KRT_FIXED_COPPER_CHANGED; both must be restored with the encoder routes.
clearRouting({nets:['ENC1_B','SEED3V3_SENSE'],items:['tracks','vias']});
onlyNets('ENC1_B','SEED3V3_SENSE','ENC2_A','ENC2_B','ENC3_A','ENC3_B');
for(const n of ['ENC1_B','SEED3V3_SENSE','ENC2_A','ENC2_B','ENC3_A','ENC3_B']) signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.127,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
for(const p of ['22','23','24','37']) fanout(pad('U3',p),{method:'auto'});
runRouting();
