// Read-only solver regression: include the actual 40-pad U5 footprint.
// No assembly; this verifies local footprint resolution and block solving only.
preserve({ board: true });
block("seed_regression", ["U5", "R20"], "generic");
component("U5").block("seed_regression").top();
component("R20").block("seed_regression").top();
veryNear(pin("R20", "2"), pin("U5", "15"), "high");
solver({ previewBlock: "seed_regression", ignoredSignals: ["GND"], grid: 0.5 });
