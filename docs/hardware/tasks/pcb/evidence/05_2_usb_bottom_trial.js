// Second candidate: the reserved bottom corridor with top GND reference.
// Remove only failed USB trial tracks; retain local and power copper.
stack({boardThicknessMm:1.6,layers:[
  {kind:"copper",name:"TOP",thicknessMm:0.035},
  {kind:"dielectric",material:"FR4",thicknessMm:1.53,relativePermittivity:4.5},
  {kind:"copper",name:"BOTTOM",thicknessMm:0.035}
]});
clearRouting({nets:["USB_DP","USB_DN"],items:["tracks","vias"]});
onlyNets("USB_DP","USB_DN");
diffPair("USB_FS",{positive:"USB_DP",negative:"USB_DN",gapMm:0.152,
  trackWidthMm:1.2,minTrackWidthMm:0.127,allowedLayers:["TOP","BOTTOM"],
  maxSkewMm:1,maxUncoupledLengthMm:5,
  impedance:{targetOhm:90,tolerancePercent:15,referenceNet:"GND"}});
plane({net:"GND",layers:"TOP",region:board(),zone:{padConnection:{mode:"solid"},removeIslandsBelowMm2:1}});
runRouting();
