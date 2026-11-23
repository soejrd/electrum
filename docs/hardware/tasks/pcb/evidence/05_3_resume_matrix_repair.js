// Scoped matrix/shield repair, using the phase-5.2 validated clearance margin.
onlyNets('MATRIX_COL2','MATRIX_COL3','MATRIX_COL4','MATRIX_COL5','MATRIX_COL6','MATRIX_COL7','MATRIX_COL9','MATRIX_ROW3','USB_SHIELD');
for(const n of ['MATRIX_COL2','MATRIX_COL3','MATRIX_COL4','MATRIX_COL5','MATRIX_COL6','MATRIX_COL7','MATRIX_COL9','MATRIX_ROW3','USB_SHIELD']) signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.254,clearanceMm:.3,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
runRouting();
