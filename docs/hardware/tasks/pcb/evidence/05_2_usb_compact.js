// Owner approved 6 Nov 2026: compact USB FS pair, impedance unverified.
// Fixed two-layer, nominal 1.6 mm / 1 oz build; no controlled-impedance claim.
onlyNets("USB_DP","USB_DN");
clearRouting({nets:["USB_DP","USB_DN"],items:["tracks","vias"]});
diffPair("USB_FS",{positive:"USB_DP",negative:"USB_DN",
 trackWidthMm:.254,minTrackWidthMm:.127,gapMm:.152,
 allowedLayers:["TOP","BOTTOM"],maxSkewMm:1,maxUncoupledLengthMm:5,
 clearanceMm:.16,edgeClearanceMm:.4});
// Retain the existing BOTTOM GND reference. Verify/refill after routing.
runRouting();
