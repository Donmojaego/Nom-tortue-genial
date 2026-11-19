// Aperçu en ligne uniquement : version JavaScript des 8 modulations Session
// (même logique que source/engine/SessionFx.cpp). Le plugin utilise le code C++.
class SessionProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.p = { effect: 0, bpm: 120, phaserRate: 2, phaserDepth: .7, phaserMix: .5, dblDelayMs: 18, dblDetune: 9, dblWidth: .8,
      stutDiv: 2, stutLength: .8, stutMix: 1, chopADiv: 1, chopBDiv: 2, chopDepth: 1, chopSmoothMs: 4,
      pitchRange: 12, pitchTimeMs: 450, pitchCurve: .5, panRate: 2, panDepth: .9, panPhaseDeg: 0 };
    this.port.onmessage = e => Object.assign(this.p, e.data);
    const sr = sampleRate;
    this.cur = 0; this.prev = 0; this.fade = 1; this.fadeStep = 0; this.beat = 0;
    this.ap = [new Float32Array(6), new Float32Array(6)]; this.fb = [0, 0];
    this.dblSize = Math.floor(sr * .12) + 4; this.dbl = new Float32Array(this.dblSize); this.dw = 0; this.dlfo = 0;
    this.capSize = Math.floor(sr * 2.5) + 4; this.capL = new Float32Array(this.capSize); this.capR = new Float32Array(this.capSize);
    this.stPos = 0; this.slice = 1; this.chopG = 1;
    this.psSize = Math.floor(sr * .25) + 4; this.psL = new Float32Array(this.psSize); this.psR = new Float32Array(this.psSize);
    this.psW = 0; this.psPh = 0; this.psT = 0;
    this.A = [new Float32Array(128), new Float32Array(128)]; this.B = [new Float32Array(128), new Float32Array(128)];
  }
  activate(fx) {
    const p = this.p, sr = sampleRate;
    if (fx === 3) { const secs = [1, .5, .25, .125][p.stutDiv] * 60 / Math.max(24, p.bpm); this.slice = Math.max(16, Math.min(this.capSize - 1, Math.floor(secs * sr))); this.stPos = 0; }
    if (fx === 4 || fx === 5) this.chopG = 1;
    if (fx === 6) { this.psT = 0; this.psPh = 0; }
    if (fx === 1) { this.ap[0].fill(0); this.ap[1].fill(0); this.fb = [0, 0]; }
  }
  read(buf, size, pos) { while (pos < 0) pos += size; const i0 = Math.floor(pos) % size, i1 = (i0 + 1) % size, f = pos - Math.floor(pos); return buf[i0] + f * (buf[i1] - buf[i0]); }
  render(fx, iL, iR, oL, oR, n, beat0) {
    const p = this.p, sr = sampleRate, bps = p.bpm / 60 / sr, TAU = Math.PI * 2;
    switch (fx) {
      case 1: { const per = [16, 8, 4, 2, 1, .5][p.phaserRate], fLo = 180, fHi = 180 * Math.pow(2, 1 + p.phaserDepth * 4.5);
        for (let i = 0; i < n; i++) { const beat = beat0 + i * bps;
          for (let ch = 0; ch < 2; ch++) { const ph = beat / per + (ch ? .25 : 0), tri = 1 - Math.abs(2 * (ph - Math.floor(ph)) - 1);
            const f = fLo * Math.pow(fHi / fLo, tri), t = Math.tan(Math.PI * Math.min(f, sr * .45) / sr), a = (t - 1) / (t + 1);
            const inp = ch ? iR[i] : iL[i]; let x = inp + this.fb[ch] * .35; const st = this.ap[ch];
            for (let s = 0; s < 6; s++) { const y = a * x + st[s]; st[s] = x - a * y; x = y; }
            this.fb[ch] = x; const wet = .5 * (inp + x); (ch ? oR : oL)[i] = inp + p.phaserMix * (wet - inp); } } break; }
      case 2: { const base = Math.min(40, Math.max(5, p.dblDelayMs)) * .001 * sr, amp = f => Math.min(base * .6, p.dblDetune * .000578 * sr / (TAU * f));
        const aA = amp(.27), aB = amp(.33), w = p.dblWidth;
        for (let i = 0; i < n; i++) { const m = .5 * (iL[i] + iR[i]); this.dbl[this.dw] = m; this.dlfo += 1 / sr;
          const cA = this.read(this.dbl, this.dblSize, this.dw - (base + aA * Math.sin(TAU * .27 * this.dlfo)));
          const cB = this.read(this.dbl, this.dblSize, this.dw - (base * 1.37 + aB * Math.sin(TAU * .33 * this.dlfo + 1.7)));
          const pa = .5 + .5 * w, pb = .5 - .5 * w;
          oL[i] = (iL[i] + .55 * (cA * pa + cB * pb)) * .74; oR[i] = (iR[i] + .55 * (cA * pb + cB * pa)) * .74;
          this.dw = (this.dw + 1) % this.dblSize; } break; }
      case 3: { const play = Math.max(8, Math.floor(this.slice * p.stutLength)), f = Math.max(1, Math.min(Math.floor(.0025 * sr), play / 4));
        for (let i = 0; i < n; i++) { const pos = this.stPos % this.slice; let l, r;
          if (this.stPos < this.slice) { this.capL[pos] = iL[i]; this.capR[pos] = iR[i]; l = iL[i]; r = iR[i]; } else { l = this.capL[pos]; r = this.capR[pos]; }
          let g = 0; if (pos < play) { g = 1; if (this.stPos >= this.slice && pos < f) g = pos / f; if (pos > play - f) g = Math.min(g, (play - pos) / f); }
          oL[i] = iL[i] * (1 - p.stutMix) + l * g * p.stutMix; oR[i] = iR[i] * (1 - p.stutMix) + r * g * p.stutMix;
          if (++this.stPos >= this.slice * 2) this.stPos = this.slice; } break; }
      case 4: case 5: { const per = [2, 1, .5, .25][fx === 4 ? p.chopADiv : p.chopBDiv], c = 1 - Math.exp(-1 / (Math.max(.5, p.chopSmoothMs) * .001 * sr));
        for (let i = 0; i < n; i++) { const ph = (beat0 + i * bps) / per; const tg = (ph - Math.floor(ph)) < .5 ? 1 : 1 - p.chopDepth;
          this.chopG += c * (tg - this.chopG); oL[i] = iL[i] * this.chopG; oR[i] = iR[i] * this.chopG; } break; }
      case 6: { const W = .07 * sr;
        for (let i = 0; i < n; i++) { this.psL[this.psW] = iL[i]; this.psR[this.psW] = iR[i];
          const x = Math.min(1, this.psT / Math.max(1, p.pitchTimeMs * .001 * sr)), sh = Math.pow(x, 1 + 2 * p.pitchCurve), ratio = Math.pow(2, -p.pitchRange * sh / 12);
          this.psPh += (1 - ratio) / W; this.psPh -= Math.floor(this.psPh); let l = 0, r = 0;
          for (let k = 0; k < 2; k++) { let ph = this.psPh + .5 * k; ph -= Math.floor(ph); const d = 1 + ph * W, win = Math.pow(Math.sin(Math.PI * ph), 2);
            l += this.read(this.psL, this.psSize, this.psW - d) * win; r += this.read(this.psR, this.psSize, this.psW - d) * win; }
          const dry = Math.max(0, Math.min(1, 1 - this.psT / (.02 * sr)));
          oL[i] = l * (1 - dry) + iL[i] * dry; oR[i] = r * (1 - dry) + iR[i] * dry; this.psW = (this.psW + 1) % this.psSize; this.psT++; } break; }
      case 7: { const per = [4, 2, 1, .5, .25][p.panRate], off = p.panPhaseDeg / 360;
        for (let i = 0; i < n; i++) { const pan = p.panDepth * Math.sin(TAU * ((beat0 + i * bps) / per + off)), th = (pan + 1) * Math.PI / 4;
          oL[i] = iL[i] * Math.min(1, Math.cos(th) * Math.SQRT2); oR[i] = iR[i] * Math.min(1, Math.sin(th) * Math.SQRT2); } break; }
      default: oL.set(iL.subarray(0, n)); oR.set(iR.subarray(0, n));
    }
  }
  process(inputs, outputs) {
    const inp = inputs[0], out = outputs[0]; if (!out || !out.length) return true;
    const n = out[0].length, sr = sampleRate;
    const iL = inp && inp[0] ? inp[0] : new Float32Array(n), iR = inp && inp[1] ? inp[1] : iL;
    const oL = out[0], oR = out[1] || out[0];
    const beat0 = this.beat; this.beat = (this.beat + n * this.p.bpm / 60 / sr) % 4096;
    const target = Math.max(0, Math.min(7, this.p.effect | 0));
    if (target !== this.cur) { this.prev = this.fade < 1 ? this.prev : this.cur; this.cur = target; this.fade = 0;
      this.fadeStep = 1 / (((this.cur === 6 || this.prev === 6) ? .12 : .03) * sr); this.activate(this.cur); }
    if (this.cur === 0 && this.fade >= 1) { oL.set(iL); if (oR !== oL) oR.set(iR); return true; }
    this.render(this.cur, iL, iR, this.A[0], this.A[1], n, beat0);
    if (this.fade < 1) { this.render(this.prev, iL, iR, this.B[0], this.B[1], n, beat0);
      for (let i = 0; i < n; i++) { const g = this.fade; oL[i] = this.A[0][i] * g + this.B[0][i] * (1 - g); if (oR !== oL) oR[i] = this.A[1][i] * g + this.B[1][i] * (1 - g); this.fade = Math.min(1, this.fade + this.fadeStep); } }
    else { oL.set(this.A[0].subarray(0, n)); if (oR !== oL) oR.set(this.A[1].subarray(0, n)); }
    return true;
  }
}
registerProcessor("tg-session", SessionProcessor);
