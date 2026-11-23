// Supply distribution feasibility only; actual neck/drop audit is mandatory.
onlyNets("5V_MAIN","3V3_PANEL");
powerNet("5V_MAIN",{trackWidthMm:2,minTrackWidthMm:.254,maxCurrentA:2,
 powerPads:[pad("U2","6"),pad("C73","1"),pad("J2","1"),pad("U7","14"),pad("C71","1"),pad("LED1","4"),pad("LED26","4")],
 tapWidthMm:.5,allowedLayers:["TOP","BOTTOM"],priority:"critical",viaPreference:"avoid"});
powerNet("3V3_PANEL",{trackWidthMm:.5,minTrackWidthMm:.254,maxCurrentA:.1,
 powerPads:[pad("U4","3"),pad("U3","8"),pad("OLED1","2")],
 tapWidthMm:.254,allowedLayers:["TOP","BOTTOM"],priority:"high",viaPreference:"avoid"});
runRouting();
