// Scoped replacement of MATRIX_COL6; baseline or3c582gwl3aajzu.
// Preserve board rules and all other nets. Native DRC decides acceptance.
onlyNets("MATRIX_COL6");
clearRouting({nets:["MATRIX_COL6"],items:["tracks","vias"]});
signalNet("MATRIX_COL6",{trackWidthMm:.254,minTrackWidthMm:.254,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:["TOP","BOTTOM"],viaPreference:"avoid"});
runRouting();
