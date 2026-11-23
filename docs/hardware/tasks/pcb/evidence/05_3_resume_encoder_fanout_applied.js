// Dense U3 escape retry after normal routing failed for these exact four pads.
onlyNets('ENC2_A','ENC2_B','ENC3_A','ENC3_B');
for(const n of ['ENC2_A','ENC2_B','ENC3_A','ENC3_B']) signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.127,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
for(const p of ['22','23','24','37']) fanout(pad('U3',p),{method:'auto'});
runRouting();
