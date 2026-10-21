// Test-only output tap. Loaded by the test client, never by the application.
(
var dir = "MD_PROBE_DIR".getenv;
SynthDef(\md_panel_test_probe, { |buf=991|
    DiskOut.ar(buf, In.ar(0, 2));
}).writeDefFile(dir);
0.exit;
)
