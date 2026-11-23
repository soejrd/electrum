// Phase 5.2: critical local signal/pump routes only. USB awaits stack-up.
// Retain imported fabrication rules; do not change global track widths.
onlyNets(
  "HEADPHONE_CAP_PLUS", "HEADPHONE_CAP_MINUS", "HEADPHONE_HPVSS", "HEADPHONE_HPVDD",
  "HEADPHONE_INL_MINUS", "HEADPHONE_INR_MINUS", "HEADPHONE_INL", "HEADPHONE_INR",
  "EFUSE_DVDT", "EFUSE_ILM", "EFUSE_OVLO", "VOLUME", "VBUS_SENSE", "SEED3V3_SENSE"
);
for (const name of ["HEADPHONE_CAP_PLUS", "HEADPHONE_CAP_MINUS", "HEADPHONE_HPVSS", "HEADPHONE_HPVDD"])
  signalNet(name, { trackWidthMm: 0.254, minTrackWidthMm: 0.254, allowedLayers: "TOP", priority: "critical", viaPreference: "forbid" });
for (const name of ["HEADPHONE_INL_MINUS", "HEADPHONE_INR_MINUS", "HEADPHONE_INL", "HEADPHONE_INR", "EFUSE_DVDT", "EFUSE_ILM", "EFUSE_OVLO", "VOLUME", "VBUS_SENSE", "SEED3V3_SENSE"])
  signalNet(name, { trackWidthMm: 0.254, minTrackWidthMm: 0.254, allowedLayers: "TOP", priority: "high", viaPreference: "forbid" });
runRouting();
