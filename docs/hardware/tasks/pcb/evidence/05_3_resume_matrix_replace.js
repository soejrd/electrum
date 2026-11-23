// Repair matrix nets reported against fixed switch slots; preserve all other copper.
clearRouting({nets:['MATRIX_COL2','MATRIX_COL3','MATRIX_COL4','MATRIX_COL5','MATRIX_COL6','MATRIX_COL7','MATRIX_COL9','MATRIX_ROW3'],items:['tracks','vias']});
onlyNets('MATRIX_COL2','MATRIX_COL3','MATRIX_COL4','MATRIX_COL5','MATRIX_COL6','MATRIX_COL7','MATRIX_COL9','MATRIX_ROW3');
for(const n of ['MATRIX_COL2','MATRIX_COL3','MATRIX_COL4','MATRIX_COL5','MATRIX_COL6','MATRIX_COL7','MATRIX_COL9','MATRIX_ROW3']) signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.254,clearanceMm:.3,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
runRouting();
