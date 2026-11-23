// Phase 5.3 batch D_encoders: encoder A/B and switch lines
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
  "ENC2_B", "ENC2_A", "ENC3_B", "ENC3_A", "ENC4_B", "ENC4_A",
  "ENC5_B", "ENC5_A", "ENC6_B", "ENC6_A", "ENC7_B", "ENC7_A",
  "ENC8_B", "ENC8_A", "ENC1_SW_E", "ENC2_SW_E", "ENC3_SW_E", "ENC4_SW_E",
  "ENC5_SW_E", "ENC6_SW_E", "ENC7_SW_E", "ENC8_SW_E", "ENC9_SW_D"
);
runAll();
