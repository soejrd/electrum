// Phase 5.3 batch A: local switch-diode matrix links (35 nets)
// runAll() is required because the board's source DRC has a 0.3 mm board-edge
// clearance; runRouting() refuses any weaker DSL rule. The board rule set is
// restored from 05_3_baseline_ruleconfig.json after the routing batches.
stack({
  boardThicknessMm: 1.6,
  fallbackCopperThicknessOz: 1,
  layers: [
    { kind: "copper", name: "TOP", thicknessOz: 1 },
    { kind: "copper", name: "BOTTOM", thicknessOz: 1 },
  ],
});
drc({
  trackWidthMm: 0.254,
  minTrackWidthMm: 0.127,
  clearanceMm: 0.152,
  edgeClearanceMm: 0.3,
  holeToHoleClearanceMm: 0.3,
  via: { diameterMm: 0.61, drillMm: 0.305, minDiameterMm: 0.5, minDrillMm: 0.3 },
});
onlyNets(
  "$1N21", "$1N24", "$1N27", "$1N30", "$1N33", "$1N36", "$1N39", "$1N42",
  "$1N45", "$1N48", "$1N51", "$1N54", "$1N57", "$1N60", "$1N63", "$1N66",
  "$1N69", "$1N72", "$1N75", "$1N78", "$1N81", "$1N84", "$1N87", "$1N90",
  "$1N93", "$1N96", "$1N111", "$1N114", "$1N117", "$1N120", "$1N123",
  "$1N141", "$1N144", "$1N147", "$1N153"
);
runAll();
