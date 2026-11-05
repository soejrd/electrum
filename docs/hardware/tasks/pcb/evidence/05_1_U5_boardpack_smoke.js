// Tool smoke test: U5 resolution, local solving, board packing and refinement.
// Preview filter intentionally excludes the rest of the 277-part floorplan.
// Never assemble this diagnostic result.
preserve({ board: true });
block("seed_smoke", ["U5", "R20"], "generic");
component("U5").block("seed_smoke").top();
component("R20").block("seed_smoke").top();
veryNear(pin("R20", "2"), pin("U5", "15"), "high");
solver({ placeOnlyComponents: ["U5", "R20"], ignoredSignals: ["GND"], grid: 0.5 });
