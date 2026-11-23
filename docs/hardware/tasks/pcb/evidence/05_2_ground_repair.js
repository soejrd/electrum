// Existing rebuilt pours left isolated required pads; repair their connections.
onlyNets("GND");
signalNet("GND",{trackWidthMm:.254,minTrackWidthMm:.127,clearanceMm:.16,edgeClearanceMm:.4,allowedLayers:["TOP","BOTTOM"]});
runRouting();
