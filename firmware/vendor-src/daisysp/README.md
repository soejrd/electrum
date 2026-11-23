# DaisySP subset

Source: [electro-smith/DaisySP `2c72eaf`](https://github.com/electro-smith/DaisySP/tree/2c72eaf9eac5fc0dca1919d65d606da907832618). MIT; notices and LICENSE retained. Imported Svf, OnePole, ResonatorSvf and their utility header. `ResonatorSvf` has local `Configure`/`ProcessCached` methods: identical BAND_PASS arithmetic with coefficients cached outside the audio sample loop. The original Process path remains available and is compared in `track_fx_test`. No hardware driver is included; Seed speed is unmeasured.
