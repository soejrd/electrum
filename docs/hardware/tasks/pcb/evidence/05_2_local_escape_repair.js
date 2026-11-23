// Scoped second-layer escape trial; preserve successful pump/timing copper.
onlyNets("EFUSE_ILM", "EFUSE_OVLO", "HEADPHONE_INL", "HEADPHONE_INR");
for (const name of ["EFUSE_ILM", "EFUSE_OVLO", "HEADPHONE_INL", "HEADPHONE_INR"])
  signalNet(name, { trackWidthMm: 0.254, minTrackWidthMm: 0.254, allowedLayers: ["TOP", "BOTTOM"], priority: "high", viaPreference: "avoid" });
runRouting();
