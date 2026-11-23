// Phase 5.3 batch H_power_control: power and control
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
  "MCU_LED", "EFUSE_FLT", "NRST", "PANEL_MAIN_TX", "PANEL_MAIN_RX", "G0_PB12_EFUSE_EN",
  "POWER_RED", "POWER_RED_A", "EFUSE_EN", "3V3_SEED"
);
runAll();
