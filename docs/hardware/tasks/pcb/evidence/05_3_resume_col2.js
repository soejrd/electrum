// Replace MATRIX_COL2 alone, preserving other copper and fixed hardware.
clearRouting({nets:['MATRIX_COL2'],items:['tracks','vias']});
onlyNets('MATRIX_COL2');
signalNet('MATRIX_COL2',{trackWidthMm:.254,minTrackWidthMm:.254,clearanceMm:.3,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
runRouting();
