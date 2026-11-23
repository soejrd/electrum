// Replace only USB_SHIELD copper to repair its connector slot clearance.
clearRouting({nets:['USB_SHIELD'],items:['tracks','vias']});
onlyNets('USB_SHIELD');
signalNet('USB_SHIELD',{trackWidthMm:.254,minTrackWidthMm:.254,clearanceMm:.3,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
runRouting();
