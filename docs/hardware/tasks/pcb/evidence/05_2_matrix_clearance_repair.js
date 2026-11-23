// Native DRC found 0.150/0.152 mm pad gaps and 0.198..0.282/0.300 mm slot gaps.
// Re-route these four failed trials with positive clearance margin, same widths.
onlyNets("MATRIX_ROW1","MATRIX_ROW2","MATRIX_COL1","MATRIX_COL8");
for(const n of ["MATRIX_ROW1","MATRIX_ROW2","MATRIX_COL1","MATRIX_COL8"])
 signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.254,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:["TOP","BOTTOM"],viaPreference:"avoid"});
runRouting();
