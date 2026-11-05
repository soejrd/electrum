// Minimal placement diagnostic: 3 library-footprint parts only.
preserve({ board: true });
block("t", ["C27","C28","C29"], "generic");
solver({ grid: 0.5, ignoredSignals: ["GND"] });
