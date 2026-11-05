// Minimal diagnostic: place a small library-footprint cluster only.
// placeOnlyComponents skips footprint resolution for every other component, including U5.
preserve({ board: true });
block("t", ["C27","C28"], "mcu");
component("C27").block("t").role("decoupling_cap").top();
component("C28").block("t").role("decoupling_cap").top();
solver({ grid: 0.5, ignoredSignals: ["GND"], placeOnlyComponents: ["C27","C28"] });
