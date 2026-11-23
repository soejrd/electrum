// Common-ground reference and short cross-layer return connections.
// CN4 cable-side nets and USB_SHIELD remain separate nets; inspect final fill.
plane({net:"GND",layers:"TOP",region:board(),zone:{padConnection:{mode:"solid"},removeIslandsBelowMm2:1}});
for(const name of ["U1","U2","U3","U4","U6","U7","U8"])
 viaStitch("local-"+name,{mode:"around",net:"GND",target:component(name),pitchMm:1.5,offsetMm:1,rows:1,side:"outside",via:{diameterMm:.61,drillMm:.305}});
runCopper();
