// Shared 3 A source path. Local taps are not load-carrying trunks.
onlyNets("VBUS_PORT", "PWR_IN");
powerNet("VBUS_PORT", {
  trackWidthMm: 2, minTrackWidthMm: 0.254, maxCurrentA: 3,
  powerPads: [pad("J1", "A4B9"), pad("J1", "B4A9"), pad("SW29", "3"), pad("D46", "1")],
  tapWidthMm: 0.254, allowedLayers: ["TOP", "BOTTOM"], priority: "critical", viaPreference: "avoid"
});
powerNet("PWR_IN", {
  trackWidthMm: 2, minTrackWidthMm: 0.254, maxCurrentA: 3,
  powerPads: [pad("SW29", "2"), pad("U2", "5")],
  tapWidthMm: 0.4, allowedLayers: ["TOP", "BOTTOM"], priority: "critical", viaPreference: "avoid"
});
// minTrackWidth is a local escape allowance, subject to the measured neck audit.
// A successful router result cannot by itself pass power current/drop checks.
runRouting();
