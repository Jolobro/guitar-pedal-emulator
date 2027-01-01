// Wax & Wane, a phaser that takes a lava lamp literally.
//
// A phaser turns parts of a sound round until they cancel against the sound itself, which leaves gaps in it, and then it moves the
// gaps. Every other phaser moves them all together. Here each piece of wax in the lamp carries a gap of its own: bass at the foot of
// the lamp, treble at the top. All the wax in one lump is exactly the classic circuit (so many equal stages on one sweep). In that
// circuit gaps can't pass each other, they turn back. So when the lump breaks up, each piece becomes a little phaser of its own, one
// after the other, and they rise and sink right through each other. There are two lamps, one for each ear.
// Mono in, stereo out. Rig, at the end, does On, Mix, Volume and the fuzz the page can put in front.
{
const TAU = Math.PI * 2;
const clamp = (x, lo, hi) => x < lo ? lo : x > hi ? hi : x;
const blend = (a, b, t) => a + (b - a) * t;
const pole = (hz, sr) => 1 - Math.exp(-TAU * hz / sr);          // one-pole filter speed for a frequency
const glide = (seconds, sr) => 1 - Math.exp(-1 / (seconds * sr));
const round = x => x * (27 + x * x) / (27 + 9 * x * x);          // rounds off what gets loud, much like a valve

function random (seed) {                                        // the same "random" every time, so that takes and checks repeat
  return () => {
    seed = (seed + 0x6D2B79F5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

const STEP = 32, PIECES = 8, DROPS = 16, ALL = PIECES + DROPS;
const FOOT = 65, OCTAVES = 6.9;                                  // the foot of the lamp in Hz, and how many octaves tall it is
const hzAt = p => FOOT * 2 ** (OCTAVES * p);
const periodOf = heat => 30 * (1 / 300) ** heat;                 // once up and down: half a minute down to a tenth of a second

/** One lamp: its wax, and the filters the wax stands for. */
class Lamp {
  constructor () {
    const list = n => new Float64Array(n);
    this.off = list(PIECES); this.size = list(PIECES).fill(1); this.short = list(PIECES); this.lag = list(PIECES); this.turns = list(PIECES); this.p = list(ALL).fill(0.1);
    this.a = list(PIECES); this.at = list(DROPS); this.to = list(DROPS); this.wait = list(DROPS);
    this.s1 = list(ALL); this.s2 = list(ALL); this.g = list(ALL).fill(0.01); this.dg = list(ALL); this.k = list(ALL).fill(1); this.dk = list(ALL); this.e = list(ALL); this.de = list(ALL); this.w = list(ALL); this.dw = list(ALL); this.d = list(ALL);
    this.t1 = list(ALL); this.t2 = list(ALL); this.gb = list(ALL).fill(0.01); this.dgb = list(ALL); this.kb = list(ALL).fill(0.5); this.dkb = list(ALL); this.b = list(ALL); this.db = list(ALL); this.free = list(DROPS);
    this.low = 0; this.top = 0;
  }
}

class WaxAndWane {
  constructor (sr) {
    this.sr = sr; this.dt = STEP / sr;
    this.want = { wax: 0.43, heat: 0.33, rise: 0.5, height: 0.5, apart: 0, glow: 0.3, bulb: 0, lamps: 0.3, hear: 0, hold: false }; this.now = { ...this.want }; this.inside = 0; this.through = 0;
    this.lamps = [new Lamp(), new Lamp()]; this.turn = 0; this.left = 0; this.env = 0; this.lit = 0; this.quiet = 0; this.shaken = 0; this.h = 0; this.dh = 0; this.room = 1; this.held = this.rested = false; this.settle(); this.fresh = true; this.events = []; this.slow = 0; this.since = 1e9;
    this.fall = 1 - glide(0.09, sr); this.catch = glide(0.000215, sr); this.dice = random(1968); this.loopTop = pole(6500, sr); this.loopLow = pole(70, sr); this.keep = 1;
  }

  /** A piece of wax comes back to the foot of the lamp and leaves as another: bigger or smaller, for a longer or shorter way. */
  leave (lamp, i) { const r = lamp.dice[i]; lamp.size[i] = 0.62 + 0.8 * r(); lamp.short[i] = r(); lamp.lag[i] = r(); }
  /** All of it at the foot, as it always is when you begin. */
  settle () { this.turn = 0; this.lamps.forEach((lamp, side) => { lamp.dice = Array.from({ length: PIECES }, (_, i) => random(1963 + 97 * i + 1009 * side)); for (let i = 0; i < PIECES; ++i) { this.leave(lamp, i); lamp.turns[i] = 0; lamp.off[i] = this.place(i); } }); }

  control () {
    const { now, want, dt, sr } = this, quick = this.fresh ? 1 : 1 - Math.exp(-dt / 0.03);
    for (const k of ['wax', 'heat', 'rise', 'height', 'apart', 'glow', 'bulb', 'lamps']) now[k] += (want[k] - now[k]) * quick;
    this.inside += ((want.hear === 2 ? 1 : 0) - this.inside) * quick; this.through += ((want.hear === 1 ? 1 : 0) - this.through) * quick;

    // the bulb follows how hard you play
    const loud = clamp((20 * Math.log10(this.env + 1e-7) + 44) / 38, 0, 1);
    this.lit += (loud - this.lit) * (1 - Math.exp(-dt / (loud > this.lit ? 0.018 : 0.28)));
    this.quiet = this.env < 0.0009 ? this.quiet + dt : 0;
    const warm = blend(1, 0.3 + 2.6 * this.lit * this.lit, now.bulb), lift = now.bulb * 0.62 * (this.lit - 0.42);

    // the common round. In silence the wax sinks to the foot and waits there, so that the next note always starts it from the same place
    let step = TAU * dt / periodOf(now.heat) * warm;
    const asleep = this.quiet > 1.2;
    if (! asleep) this.rested = false; else if (this.rested) step = 0;
    else { step = Math.max(step, TAU * dt / 2.5); if (this.turn + step >= TAU) { step = 0; this.rested = true; this.settle(); } }
    this.turn += step;
    if (this.turn >= TAU) { this.turn -= TAU; for (const l of this.lamps) for (let i = 0; i < PIECES; ++i) l.turns[i] -= 1; }

    // never shake a lava lamp. (Each shake scatters the drops the same way, so that a take can be repeated)
    if (want.hold && ! this.held) { this.dice = random(1968); for (const l of this.lamps) { l.wait.fill(0); if (this.shaken <= 0) for (let i = 0; i < DROPS; ++i) l.at[i] = l.p[i % Math.max(1, Math.round(1 + (PIECES - 1) * now.wax))]; } } this.held = want.hold;
    this.shaken += (want.hold ? 1 - this.shaken : 0) * (1 - Math.exp(-dt / 0.03)); if (! want.hold) this.shaken = Math.max(0, this.shaken - dt / 5);

    const many = 1 + (PIECES - 1) * now.wax, split = clamp(now.apart * 2, 0, 1), wander = clamp(now.apart * 2 - 1, 0, 1), centre = now.height + lift, { inside, through } = this;
    const low = clamp(centre - now.rise / 2, 0, 0.94), high = clamp(centre + now.rise / 2, 0.06, 1), smooth = split * split * (3 - 2 * split);
    const broke = clamp(now.apart / 0.3, 0, 1), own = broke * broke * (3 - 2 * broke), broad = blend(2, 0.95, smooth), narrow = 0.42 * (1 / 30) ** now.glow;
    this.own = own; this.dry = 0.5 * (1 - own) * (1 - through); this.up = blend(blend(1.41, 1.18, own), 1, through) * (1 + clamp(this.shaken * 1.6, 0, 1) * (0.28 * Math.max(own, through) - 0.34 * (1 - own) * (1 - through)));
    this.lamps.forEach((lamp, side) => {
      const ahead = side * now.lamps * Math.PI, other = this.lamps[0];
      for (let i = 0; i < PIECES; ++i) {
        const own = lamp.size[i], drift = wander * (own ** 1.3 - 1) * step;                       // the bigger the piece, the faster it goes
        let gap = this.place(i) - lamp.off[i]; gap -= TAU * Math.round(gap / TAU);
        lamp.off[i] += drift + gap * (1 - wander) * Math.min(1, dt * 1.6);
        if (side) { let d = other.off[i] - lamp.off[i]; d -= TAU * Math.round(d / TAU); lamp.off[i] += d * (1 - now.lamps) * Math.min(1, dt * 2); }
        const a = this.turn + lamp.off[i] + ahead, c = Math.cos(a), m = blend(0.5 - 0.5 * c, 0.5 - 0.5 * Math.sin(0.5 * Math.PI * c), smooth), t = Math.floor(a / TAU);
        if (t > lamp.turns[i]) this.leave(lamp, i); lamp.turns[i] = t; lamp.a[i] = a / TAU - t;
        const foot = low + (high - low) * 0.22 * wander * lamp.lag[i], top = high - (high - low) * 0.45 * wander * lamp.short[i];
        lamp.p[i] = foot + (top - foot) * m;
      }
      for (let i = 0; i < DROPS; ++i) {
        if ((lamp.wait[i] -= dt) <= 0) { lamp.wait[i] = (0.05 + 0.15 * this.dice()) * (1 + 3 * (1 - this.shaken)); lamp.to[i] = 0.06 + 0.9 * this.dice(); }
        lamp.at[i] += (lamp.to[i] - lamp.at[i]) * (1 - Math.exp(-dt / 0.035));
        const own = i % Math.max(1, Math.round(many)), free = clamp((this.shaken - 0.62 * i / DROPS) / 0.34, 0, 1);
        lamp.p[PIECES + i] = blend(lamp.p[own], lamp.at[i], free * free * (3 - 2 * free)); lamp.free[i] = free;
      }
      const whole = 1 - 0.85 * clamp(this.shaken * 1.5 - 0.5, 0, 1), there = n => n >= PIECES ? Math.min(1, 3 * lamp.free[n - PIECES]) : clamp(many - n, 0, 1) * whole;
      for (let j = 0; j < ALL; ++j) {
        // drops are gaps and bright spots in turn. A piece shines on its underside, where the bulb is: the sound just below its gap gets louder
        const drop = j >= PIECES, here = there(j), bright = drop && (j & 1), hz = hzAt(lamp.p[j]), size = drop ? 1 : blend(1, lamp.size[j], wander);
        const e = bright ? 0 : here * blend(drop ? 0.5 : 1 - 0.5 * own, 1, through), k = drop ? blend(0.3, narrow * 0.6, inside) : blend(broad * size, narrow * Math.sqrt(size), inside);
        let crowd = 0; if (inside > 0 || own > 0 || drop) for (let n = 0; n < ALL; ++n) { const d = (lamp.p[n] - lamp.p[j]) * OCTAVES / 0.35, en = there(n); if (en > 0) crowd += en * Math.exp(-d * d); }
        const dB = bright ? 11 * here / Math.max(1, crowd) : drop ? 0 : 17 * now.glow ** 0.8 * own * here / Math.max(1, crowd);
        const to = { g: Math.tan(Math.PI * Math.min(0.45, hz / sr)), k, e, w: here / Math.max(1, crowd), gb: Math.tan(Math.PI * Math.min(0.45, hz * (bright ? 1 : 2 ** -0.45) / sr)), kb: bright ? 0.14 : blend(0.75, 0.13, now.glow), b: (10 ** (dB / 20) - 1) * (1 - inside) };
        for (const key in to) { if (this.fresh) lamp[key][j] = to[key]; lamp['d' + key][j] = (to[key] - lamp[key][j]) / STEP; }
      }
      lamp.count = this.shaken > 0 || lamp.e[PIECES] > 0 || lamp.b[PIECES + 1] > 0 ? ALL : PIECES;
    });
    // the glow of the lump: how much goes round again. At the very top it sings by itself for as long as you play
    const h = (Math.min(0.95, 0.95 * now.glow ** 0.75) + 0.09 * clamp(now.glow * 10 - 9, 0, 1) * clamp(this.lit * 4, 0, 1)) * (1 - own) * (1 - inside); if (this.fresh) this.h = h; this.dh = (h - this.h) / STEP;
    this.room = blend(1, clamp(this.env * 1.1, 0.05, 1), clamp(now.glow * 10 - 9, 0, 1));
    this.fresh = false;
  }
  /** How far into the round a piece is when the wax is broken up evenly. */
  place (i) { return TAU * clamp(this.now.apart * 2, 0, 1) * i / (1 + (PIECES - 1) * this.now.wax); }

  /** One sample through one lamp. */
  glass (lamp, x) {
    const { s1, s2, g, dg, k, dk, e, de, w, dw, d, t1, t2, gb, dgb, kb, dkb, b, db } = lamp, n = lamp.count, { inside, h, dry } = this, a = this.loopTop; let B = 1, S = 0;
    for (let j = 0; j < n; ++j) {
      const gj = g[j] += dg[j], kj = k[j] += dk[j], ej = e[j] += de[j], dj = d[j] = 1 / (1 + gj * (gj + kj)), c = 2 * ej * kj * dj, f = 1 - c * gj;
      S = S * f - c * (s1[j] - gj * s2[j]); B *= f;
    }
    // what goes round again is worked out together with what comes in, so that it stays in tune
    const known = (1 - a) * lamp.top - a * lamp.low, y = (B * (x + h * known) + S) / (1 - h * a * B), again = known + a * y;
    lamp.top = again; let v = x * this.keep + h * this.room * round(again / this.room), bands = 0;
    for (let j = 0; j < n; ++j) {
      const to = v + (x - v) * inside, v1 = d[j] * (s1[j] + g[j] * (to - s2[j])), v2 = s2[j] + g[j] * v1;
      s1[j] = 2 * v1 - s1[j]; s2[j] = 2 * v2 - s2[j]; w[j] += dw[j];
      v -= 2 * e[j] * k[j] * v1; bands += w[j] * k[j] * v1;
    }
    lamp.low += (v - lamp.low) * this.loopLow;
    v = (v + (x - v) * dry) * this.up;
    for (let j = 0; j < n; ++j) {                                // the lit undersides
      const gj = gb[j] += dgb[j], kj = kb[j] += dkb[j], up = b[j] += db[j]; if (up < 1e-6) { t1[j] = t2[j] = 0; continue; }
      const v1 = (t1[j] + gj * (v - t2[j])) / (1 + gj * (gj + kj)), v2 = t2[j] + gj * v1; t1[j] = 2 * v1 - t1[j]; t2[j] = 2 * v2 - t2[j]; v += up * kj * v1;
    }
    v = v * (1 - inside) + bands * inside * 3.2; return 1.7 * round(v / 1.7);
  }

  process (x, l, r, n) {
    const [a, b] = this.lamps, { sr } = this;
    for (let i = 0; i < n; ++i) {
      if (--this.left < 0) { this.control(); this.left = STEP - 1; }
      const v = x ? x[i] : 0, size = Math.abs(v); this.env = size > this.env ? this.env + (size - this.env) * this.catch : this.env * this.fall;
      this.slow += (this.env - this.slow) * 9 / sr; if (++this.since > 0.11 * sr && this.env > 1.55 * this.slow + 0.012) { this.since = 0; this.events.push({ strum: 1, force: clamp(this.env * 2.2, 0.1, 1) }); if (this.events.length > 20) this.events.shift(); }
      this.h += this.dh; this.keep = (1 - Math.min(0.95, this.h * this.h)) ** 0.3;
      l[i] = this.glass(a, v); r[i] = this.glass(b, v);
    }
  }

  look () {
    const of = lamp => ({ p: Array.from(lamp.p), a: Array.from(lamp.a), e: Array.from(lamp.e), size: Array.from(lamp.size), free: Array.from(lamp.free) });
    const out = { lamps: this.lamps.map(of), turn: this.turn / TAU, lit: this.lit, shaken: this.shaken, many: 1 + (PIECES - 1) * this.now.wax, period: periodOf(this.now.heat), events: this.events.length ? this.events : undefined }; this.events = []; return out;
  }
}

/* ---------------------------------------------------------------------- Rig */

/** On, Mix (all dry on the left, all effect on the right, both in full in the middle) and Volume, with a fuzz in front if the page wants one. */
class Rig {
  constructor (sr) { this.sr = sr; this.e = new WaxAndWane(sr); this.want = { on: true, mix: 1, volume: 0, fuzz: 0 }; this.on = 1; this.mix = 1; this.volume = 1; this.fuzz = 0; this.l = new Float32Array(128); this.r = new Float32Array(128); this.x = new Float32Array(128); this.f = { h: 0, v: 0, l1: 0, l2: 0 }; }
  set (values) { const { on, mix, volume, fuzz, ...rest } = values; for (const [k, v] of Object.entries({ on, mix, volume, fuzz })) if (v !== undefined) this.want[k] = v; Object.assign(this.e.want, rest); }
  /** Begins with these settings at once, without gliding to them. */
  start (values) { this.set(values); const { e } = this; Object.assign(e.now, e.want); e.fresh = true; e.settle(); this.on = this.want.on ? 1 : 0; this.mix = this.want.mix; this.volume = 10 ** (this.want.volume / 20); this.fuzz = this.want.fuzz; }
  process (input, left, right, n) {
    const { sr, f } = this, high = pole(110, sr), dull = pole(3600, sr), area = v => { const s = Math.abs(v); return s + Math.log1p(Math.exp(-2 * s)) - Math.LN2; };
    for (let from = 0; from < n; from += 128) {
      const m = Math.min(128, n - from), { l, r, x } = this, slow = glide(0.02, sr), quick = glide(0.006, sr), volume = 10 ** (this.want.volume / 20);
      for (let i = 0; i < m; ++i) {
        let v = input ? input[from + i] : 0; this.fuzz += ((this.want.fuzz ? 1 : 0) - this.fuzz) * quick;
        f.h += (v - f.h) * high; const into = 34 * (v - f.h) + 0.12, way = into - f.v, hot = Math.abs(way) < 1e-5 ? Math.tanh(into) : (area(into) - area(f.v)) / way; f.v = into;
        f.l1 += (hot - 0.1194 - f.l1) * dull; f.l2 += (f.l1 - f.l2) * dull; x[i] = v + (0.097 * f.l2 - v) * this.fuzz;
      }
      this.e.process(x, l, r, m);
      for (let i = 0; i < m; ++i) {
        this.mix += (this.want.mix - this.mix) * slow; this.volume += (volume - this.volume) * slow; this.on += ((this.want.on ? 1 : 0) - this.on) * quick;
        const v = x[i], dry = Math.min(1, 2 - 2 * this.mix), wet = Math.min(1, 2 * this.mix), on = this.on * this.volume, off = 1 - this.on;
        left[from + i] = v * off + (v * dry + l[i] * wet) * on; right[from + i] = v * off + (v * dry + r[i] * wet) * on;
      }
    }
  }
  look () { return this.e.look(); }
}

Object.assign(globalThis, { Rig, WaxAndWane, waxHz: hzAt, waxPeriod: periodOf });

if (typeof registerProcessor === 'function')
  registerProcessor('rig', class extends AudioWorkletProcessor {
    constructor (options) { super(); this.rig = new Rig(sampleRate); this.rig.start(options.processorOptions || {}); this.blocks = 0; this.port.onmessage = e => this.rig.set(e.data); }
    process (inputs, outputs) {
      const [left, right] = outputs[0];
      this.rig.process(inputs[0][0], left, right || new Float32Array(left.length), left.length);
      if (++this.blocks % 6 === 0) this.port.postMessage(this.rig.look());
      return true;
    }
  });
}
