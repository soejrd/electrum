// Phase 5.3 batch B_led_chain: LED data-chain links
// runAll() is required because the board source DRC has a 0.3 mm board-edge
// clearance; runRouting() refuses any weaker DSL rule. Board rules are restored
// from 05_3_baseline_ruleconfig.json after the routing batches.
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
  "$1N239", "$1N156", "$1N157", "$1N158", "$1N201", "$1N163",
  "$1N162", "$1N161", "$1N200", "$1N168", "$1N167", "$1N166",
  "$1N199", "$1N173", "$1N172", "$1N171", "$1N198", "$1N178",
  "$1N177", "$1N176", "$1N197", "$1N183", "$1N182", "$1N181",
  "$1N196", "$1N188", "$1N241"
);
runAll();
