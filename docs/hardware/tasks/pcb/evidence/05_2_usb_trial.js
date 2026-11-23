// Owner-selected two-layer personal build; nominal values, not a controlled stack.
// 1.600 mm total minus two 0.035 mm copper layers gives 1.530 mm core.
stack({boardThicknessMm:1.6, layers:[
  {kind:"copper",name:"TOP",thicknessMm:0.035},
  {kind:"dielectric",name:"FR4 nominal",material:"FR4",thicknessMm:1.53,relativePermittivity:4.5},
  {kind:"copper",name:"BOTTOM",thicknessMm:0.035}
]});
onlyNets("USB_DP", "USB_DN");
diffPair("USB_FS", {
  positive:"USB_DP",negative:"USB_DN",gapMm:0.152,
  trackWidthMm:1.2,minTrackWidthMm:0.127,allowedLayers:"TOP",
  maxSkewMm:1,maxUncoupledLengthMm:5,
  impedance:{targetOhm:90,tolerancePercent:15,referenceNet:"GND"}
});
plane({net:"GND",layers:"BOTTOM",region:board(),zone:{padConnection:{mode:"solid"},removeIslandsBelowMm2:1}});
runRouting();
