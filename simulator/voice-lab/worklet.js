// Plays the same voice from exact.wasm (A) and trim.wasm (B) with the same knobs and hits.
class Lab extends AudioWorkletProcessor {
  constructor() {
    super();
    this.engines = null;
    this.x = 0; this.diff = false; this.diffGain = 1;
    this.autoEvery = 0; this.untilHit = 0;
    this.peakA = 0; this.peakB = 0; this.peakD = 0; this.posted = 0;
    this.hit = {a: 0, d: 0, n: 0};
    this.port.onmessage = (e) => this.message(e.data);
  }
  async message(m) {
    if (m.type === 'load') {
      const make = async (bytes) => {
        const {instance} = await WebAssembly.instantiate(bytes, {});
        const x = instance.exports;
        return {x, out: () => new Float32Array(x.memory.buffer, x.lab_out(), 128)};
      };
      this.engines = [await make(m.exact), await make(m.trim)];
      this.port.postMessage({type: 'ready'});
      return;
    }
    if (!this.engines) return;
    if (m.type === 'select') { for (const e of this.engines) { e.x.lab_select(m.voice); m.knobs.forEach((v, c) => e.x.lab_set(c, v)); } }
    else if (m.type === 'set') { for (const e of this.engines) e.x.lab_set(m.control, m.value); }
    else if (m.type === 'trigger') this.trigger();
    else if (m.type === 'mix') { this.x = m.x; this.diff = m.diff; this.diffGain = m.diffGain; }
    else if (m.type === 'auto') { this.autoEvery = m.frames; this.untilHit = 0; }
  }
  trigger() {
    if (this.hit.n) {
      const db = (v) => v > 0 ? 10 * Math.log10(v) : -Infinity;
      this.port.postMessage({type: 'hit', a: db(this.hit.a / this.hit.n), d: db(this.hit.d / this.hit.n)});
    }
    this.hit = {a: 0, d: 0, n: 0};
    for (const e of this.engines) e.x.lab_trigger();
  }
  process(_, outputs) {
    const out = outputs[0];
    const n = out[0].length;
    if (!this.engines) return true;
    let done = 0;
    while (done < n) {
      let len = n - done;
      if (this.autoEvery) { if (this.untilHit === 0) { this.trigger(); this.untilHit = this.autoEvery; } len = Math.min(len, this.untilHit); this.untilHit -= len; }
      for (const e of this.engines) e.x.lab_render(len);
      const a = this.engines[0].out(), b = this.engines[1].out();
      for (let i = 0; i < len; ++i) {
        const d = a[i] - b[i];
        const v = this.diff ? d * this.diffGain : a[i] * (1 - this.x) + b[i] * this.x;
        for (const ch of out) ch[done + i] = v;
        this.peakA = Math.max(this.peakA, Math.abs(a[i])); this.peakB = Math.max(this.peakB, Math.abs(b[i])); this.peakD = Math.max(this.peakD, Math.abs(d));
        this.hit.a += a[i] * a[i]; this.hit.d += d * d;
      }
      this.hit.n += len;
      done += len;
    }
    this.posted += n;
    if (this.posted >= 2048) {
      this.port.postMessage({type: 'meter', a: this.peakA, b: this.peakB, d: this.peakD});
      this.peakA = this.peakB = this.peakD = 0; this.posted = 0;
    }
    return true;
  }
}
registerProcessor('voice-lab', Lab);
