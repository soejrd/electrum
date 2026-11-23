// Phase 5.3 resume: interfaces; retain all existing tracks and board rules.
onlyNets(...["HEADPHONE_R", "CC_INT_N", "USB_CC1", "CC_SDA", "CC_SCL"]);
for(const n of ["HEADPHONE_R", "CC_INT_N", "USB_CC1", "CC_SDA", "CC_SCL"]) signalNet(n,{trackWidthMm:.254,minTrackWidthMm:.127,clearanceMm:.17,edgeClearanceMm:.4,allowedLayers:['TOP','BOTTOM']});
runRouting();
