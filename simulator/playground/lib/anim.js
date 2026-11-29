// Integer-only value smoothing, the kind of thing a firmware frame loop can run.
// Each tween has step(target) -> displayed value (0..127), called once per frame (~30 fps).
export const TWEENS = {
  snap:   () => ({v: 0, step(t) { return this.v = t; }}),
  linear: () => ({v: 0, step(t) { const d = t - this.v; return this.v += d > 4 ? 4 : d < -4 ? -4 : d; }}),
  ease:   () => ({v: 0, step(t) { const d = t - this.v; return this.v += d === 0 ? 0 : (d > 0 ? Math.max(1, d >> 2) : -Math.max(1, (-d) >> 2)); }}),
  spring: () => ({v: 0, vel: 0, step(t) {   // fixed-point 8.8 damped spring
    this.vel = ((this.vel * 200) >> 8) + (((t - this.v) * 40) >> 4); this.fix = (this.fix ?? this.v << 8) + this.vel;
    return this.v = Math.max(0, Math.min(127, this.fix >> 8)); }}),
};
export const TWEEN_NAMES = Object.keys(TWEENS);
/** Source waveforms for auto-driving a control, t in ms -> 0..127. */
export const DRIVERS = {
  sine:  t => Math.round(63.5 + 63.5 * Math.sin(t / 700)),
  saw:   t => ((t / 14) | 0) % 128,
  steps: t => (((t / 600) | 0) * 37) % 128,
  tri:   t => { const p = ((t / 12) | 0) % 254; return p < 128 ? p : 254 - p; },
};
// Sine/cos LUT (64 steps/turn, radius 1.0 * 256): port as a const int16 table.
export const SIN = Array.from({length: 64}, (_, i) => Math.round(256 * Math.sin(i * Math.PI / 32)));
export const COS = Array.from({length: 64}, (_, i) => Math.round(256 * Math.cos(i * Math.PI / 32)));
