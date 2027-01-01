// Three pedal ideas, as sound engines. Each takes one real thing literally:
//   FaultLine    distortion      your guitar shakes the ground, and the ground distorts it the way soil does
//   PorchLight   ring modulator  the sound passes through beating wings, those of the insects round a lamp
//   Heliopause   bit crusher     a space probe sends your guitar home, with fewer bits for it the further out it gets
// Mono in, stereo out. Rig, at the end, switches between them and does On, Mix and Volume.
// This is the engine of the listening page (https://claude.ai/artifact/9iCtPASR7AWjLYr66RBvq5) with one difference: Porch Light and Heliopause
// hear each step of 32 samples only once it's over, where the page heard it as it began. A plug-in can't listen ahead.
{
const TAU = Math.PI * 2;
const clamp = (x, lo, hi) => x < lo ? lo : x > hi ? hi : x;
const blend = (a, b, t) => a + (b - a) * t;
const pole = (hz, sr) => 1 - Math.exp(-TAU * hz / sr);          // one-pole filter speed for a frequency
const glide = (seconds, sr) => 1 - Math.exp(-1 / (seconds * sr));

function random (seed) {                                        // the same "random" every time, so that checks repeat
  return () => {
    seed = (seed + 0x6D2B79F5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

/** Reads a power-of-two ring between its samples, with a smooth curve through four of them. */
function read (line, mask, write, delay) {
  const at = write - delay, i = Math.floor(at), f = at - i;
  const b = line[i & mask], c = line[(i + 1) & mask];
  if (f === 0) return b;
  const a = line[(i - 1) & mask], d = line[(i + 2) & mask];
  return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
}

/** Hears the picking: how loud it is, the moment a string is struck, and (5 ms later) how hard. */
class Ear {
  constructor (sr) { this.sr = sr; this.fast = 0; this.slow = 0; this.since = 1e9; this.wait = 0; this.top = 0; this.struck = false; this.force = 0; }
  hear (x) {
    const sr = this.sr, size = Math.abs(x);
    this.fast += (size - this.fast) * (size > this.fast ? 0.08 : 30 / sr);
    this.slow += (this.fast - this.slow) * 9 / sr;
    ++this.since; this.struck = false; this.force = 0;
    if (this.fast > 1.55 * this.slow + 0.012 && this.since > 0.11 * sr) { this.since = 0; this.struck = true; this.wait = Math.round(0.005 * sr); this.top = 0; }
    if (this.wait > 0) { this.top = Math.max(this.top, size); if (--this.wait === 0) this.force = clamp(this.top * 2.2, 0.05, 1); }
  }
}

/** Listens for the note, the YIN way: how far does the sound have to be moved to land on itself? */
class NoteEar {
  constructor (sr) {
    this.every = Math.max(1, Math.round(sr / 11025)); this.rate = sr / this.every; this.b = new Float32Array(1024); this.at = 0; this.skip = 0; this.wait = 0; this.k = pole(950, sr); this.l1 = 0; this.l2 = 0;
    this.long = Math.floor(this.rate / 72); this.short = Math.floor(this.rate / 1050); this.w = 170; this.d = new Float32Array(this.long + 2); this.last = [0, 0, 0]; this.hz = 0; this.line = new Float32Array(this.w + this.long + 2);
  }
  push (x) {
    this.l1 += (x - this.l1) * this.k; this.l2 += (this.l1 - this.l2) * this.k;
    if (++this.skip < this.every) return;
    this.skip = 0; this.b[this.at] = this.l2; this.at = (this.at + 1) & 1023;
    if (++this.wait >= 48) { this.wait = 0; this.find(); }
  }
  find () {
    const { line, d, w, long, short } = this, n = line.length; let power = 0;
    for (let i = 0; i < n; ++i) { line[i] = this.b[(this.at - n + i) & 1023]; power += line[i] * line[i]; }
    if (power / n < 1e-6) return;
    let sum = 0, best = 0, low = 9;
    d[0] = 1;
    for (let t = 1; t <= long + 1; ++t) { let q = 0; for (let j = 0; j < w; ++j) { const e = line[j] - line[j + t]; q += e * e; } sum += q; d[t] = sum > 0 ? q * t / sum : 1; }
    for (let t = short; t <= long; ++t) {
      if (d[t] < low && t > short) { low = d[t]; best = t; }
      if (d[t] < 0.16 && d[t] <= d[t - 1] && d[t] < d[t + 1]) { best = t; low = d[t]; break; }
    }
    if (! best || low > 0.42) return;
    const a = d[best - 1], b = d[best], c = d[best + 1], bend = a - 2 * b + c, hz = this.rate / (best + (bend > 1e-9 ? clamp(0.5 * (a - c) / bend, -0.5, 0.5) : 0));
    if (low > 0.2 && this.hz > 0 && Math.abs(Math.log2(hz / this.hz)) > 0.2) return;      // not sure, and far from where we were
    this.last.shift(); this.last.push(hz);
    const [p, q, r] = this.last, middle = Math.max(Math.min(p, q), Math.min(Math.max(p, q), r)); if (middle > 0) this.hz = middle;
  }
}

/** Runs a stage at twice the rate, so that what it adds on top doesn't fold back into wrong notes. Two rows of allpass filters
    (Valenzuela and Constantinides) that let nothing through above, down to -75 dB, and hold the sound up by 1.4 samples each way. */
const HALF = [0.068204076045, 0.240270357972, 0.448676235926, 0.641122367146, 0.799997563690, 0.934482235535];
const HALF_AGAIN = [0.067013490646, 0.246876758233, 0.499129126676, 0.809598426383];                // for twice that again: 0.6 samples each way
class Twice {
  constructor (c = HALF) { this.c = c; this.u = new Float64Array(2 * c.length); this.d = new Float64Array(2 * c.length); this.a = 0; this.b = 0; }
  up (x) {
    const z = this.u, c = this.c, n = c.length; let a = x, b = x;
    for (let i = 0, k = 0; i < n; i += 2, k += 4) {
      const p = (a - z[k + 1]) * c[i] + z[k], q = (b - z[k + 3]) * c[i + 1] + z[k + 2];
      z[k] = a; z[k + 1] = p; z[k + 2] = b; z[k + 3] = q; a = p; b = q;
    }
    this.a = a; this.b = b;                                     // the first and the second of the two
  }
  down (first, second) {
    const z = this.d, c = this.c, n = c.length; let a = second, b = first;
    for (let i = 0, k = 0; i < n; i += 2, k += 4) {
      const p = (a - z[k + 1]) * c[i] + z[k], q = (b - z[k + 3]) * c[i + 1] + z[k + 2];
      z[k] = a; z[k + 1] = p; z[k + 2] = b; z[k + 3] = q; a = p; b = q;
    }
    return 0.5 * (a + b);
  }
}

/** A resonance whose pitch can be moved: what's left of a sound round one frequency, as strong as it went in. */
class Ring {
  constructor () { this.x = 0; this.y = 0; this.k = 1; this.a1 = 0; this.a2 = 0; this.a3 = 0; }
  tune (hz, q, sr) { const g = Math.tan(Math.PI * Math.min(0.45, hz / sr)), k = 1 / q; this.k = k; this.a1 = 1 / (1 + g * (g + k)); this.a2 = g * this.a1; this.a3 = g * this.a2; }
  run (v0) { const v3 = v0 - this.y, v1 = this.a1 * this.x + this.a2 * v3, v2 = this.y + this.a2 * this.x + this.a3 * v3; this.x = 2 * v1 - this.x; this.y = 2 * v2 - this.y; return v1 * this.k; }
}

/* --------------------------------------------------------------- Fault Line */

// Shaken hard, soil gives way along strain / (1 + strain), the curve engineers have used for it since Kondner (1963) and Hardin
// and Drnevich (1972). Rock stays stiff until it breaks. Each layer is averaged between one sample and the next (its integral,
// divided by the step), which keeps the hard corners from folding back.
const give = (x, rock) => (1 - rock) * x / (1 + Math.abs(x)) + rock * clamp(x, -1, 1);
const giveArea = (x, rock) => { const s = Math.abs(x); return (1 - rock) * (s - Math.log(1 + s)) + rock * (s < 1 ? 0.5 * s * s : s - 0.5); };
class Layer {
  constructor () { this.x = 0; this.f = 0; }
  turn (rock) { this.f = giveArea(this.x, rock); }              // before the first sample with another kind of ground
  run (x, rock) { const f = giveArea(x, rock), d = x - this.x, y = Math.abs(d) < 1e-5 ? give(0.5 * (x + this.x), rock) : (f - this.f) / d; this.x = x; this.f = f; return y; }
}

const SHOCKS = 12, SLABS = 10;

class FaultLine {
  constructor (sr) {
    this.sr = sr; this.ear = new Ear(sr); this.random = random(53); this.want = { ...FaultLine.defaults }; this.now = { ...FaultLine.defaults };
    this.twice = new Twice(); this.again = new Twice(HALF_AGAIN); this.first = new Layer(); this.second = new Layer(); this.four = new Float64Array(4);
    this.at = 0; this.slipping = false; this.low = 0; this.low2 = 0; this.edge = 0; this.mid = 0; this.top = 0; this.dc = 0;
    this.column = new Float64Array(8192); this.cw = 0; this.back = 0; this.span = 0; this.env = 0; this.shake = 0; this.sag = 0;
    this.boom = new Ring(); this.dip = new Ring(); this.tilt = 0;
    this.d1 = 0; this.d2 = 0; this.size = 1 << Math.ceil(Math.log2(sr * 9)); this.past = new Float32Array(this.size); this.write = 0;
    this.mudSize = 1 << Math.ceil(Math.log2(sr * 0.6)); this.mud = new Float32Array(this.mudSize); this.mudAt = 0; this.sinkAt = 0; this.pressure = 0; this.sway = 0; this.murk = 0; this.wet = 0;
    this.lag = 0; this.cut = 0; this.cutL = 0; this.cutR = 0; this.rollL = 0; this.rollR = 0; this.wave = 0;
    this.shocks = Array.from({ length: SHOCKS }, () => ({ wait: 0, left: 0, n: 0, pos: 0, step: 1, gl: 0, gr: 0, low: 0, tone: 1 }));
    this.store = new Float32Array(Math.ceil(sr * 8)); this.kept = 0; this.strain = 0; this.locked = 0; this.wasHeld = false; this.creak = 0; this.creakAt = 0; this.slam = null; this.slamAge = 0; this.sub = 0; this.subSize = 0;
    this.events = []; this.trace = []; this.peak = 0; this.count = 0; this.slips = 0;
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 64) this.block(input, left, right, from, Math.min(n, from + 64)); }

  block (input, left, right, from, to) {
    const { sr, want, now, ear, twice, again, four, first, second, column, boom, dip, past, mud, store } = this, count = to - from, dt = count / sr, sr4 = 4 * sr;
    const ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of FaultLine.smooth) now[k] += (want[k] - now[k]) * ease;

    // Magnitude is Richter's: one more is ten times the shaking
    const soft = now.ground, rock = (1 - soft) ** 1.6, power = 10 ** (now.magnitude - 4), lean = 0.1 + 0.14 * soft;
    const g1 = 1.7 * power ** 0.56, g2 = (0.95 + 0.5 * soft) * power ** (0.44 - 0.1 * soft), rest = give(lean, rock), even2 = 10 ** (clamp(5 - now.magnitude, 0, 1) * 0.22 + 0.3 * soft ** 1.5);
    if (! this.span) first.x = lean; first.turn(rock); second.turn(rock);
    const tight = pole(blend(120, 40, soft), sr4), bite = pole(850, sr4), sharp = blend(0.75, 0.05, soft), under = pole(blend(110, 28, soft), sr4), over = pole(blend(9500, 5200, soft), sr4), dcCut = pole(18, sr);

    // A layer of ground on top of the rock rings at one long note and its odd overtones, and the softer the longer. Shaken harder, it gets softer still, and sags.
    const holds = 0.1 + 0.42 * soft ** 1.3, hum = 400 * (76 / 400) ** soft, longer = 1 + 0.5 * soft * soft * this.shake, spanTo = Math.min(8000, sr4 / (2 * hum) * longer), spanStep = this.span ? (spanTo - this.span) / count : 0, dull = pole(blend(5200, 1500, soft), sr4), even = 1 - 0.4 * holds;
    if (! this.span) this.span = spanTo;
    const booms = 1.7 * soft ** 1.8; boom.tune(hum / longer, 5, sr); dip.tune(480 * 2.1 ** soft, 0.75, sr);
    const hollow = 0.26 + 0.2 * Math.sin(Math.PI * soft), shine = 0.95 * 0.4 ** soft, pivot = pole(1250, sr), sags = 0.55 * soft;

    // The fault: how much strain it takes before it slips
    const sticks = Math.max(Math.min(1, now.stick * 24), this.locked), grip = 10 ** ((-60 + 45 * now.stick) / 20) + 0.1 * this.locked, rests = grip * 0.18;
    const depth = pole(Math.min(sr * 0.45, 12500 * 0.075 ** now.depth), sr);

    // It arrives twice: first the thin, fast wave, then the slow, strong one, an eighth of a second later for every kilometre
    const gapTo = 0.5 * now.distance ** 2 * sr, gapStep = (gapTo - this.lag) * (1 - Math.exp(-count / (0.09 * sr))) / count, split = pole(950, sr), roll = pole(300, sr), mask = this.size - 1;

    // Long shaking turns soaked ground to liquid
    const stirred = Math.min(1, this.env * 2.6), liquid = now.liquefy;
    this.pressure += (stirred * (1 - this.pressure) / 1.5 - (1 - stirred) * this.pressure / 1.1) * dt; const p = clamp(this.pressure * 1.35 - 0.18, 0, 1) * liquid;
    this.sway += dt; const sink = -p * (2.6 + 1.9 * Math.sin(this.sway * 4.1) + 1.2 * Math.sin(this.sway * 7.7 + 1)), sinkStep = 1 - 2 ** (sink / 12), wetTo = Math.min(1, p * 2.4), murky = pole(12000 * 0.1 ** p, sr), grain = 0.09 * sr, mudMask = this.mudSize - 1;

    this.tension(dt);
    const quick = glide(0.004, sr), heavy = glide(0.03, sr), light = glide(0.26, sr);

    for (let i = from; i < to; ++i) {
      const x = input ? input[i] : 0; ear.hear(x);
      if (ear.force > 0) { this.events.push({ k: 'hit', v: ear.force }); if (now.after > 0.01 && ! want.hold) this.aftershocks(ear.force, now.after, 0); }
      const size = Math.abs(x); this.env += (size - this.env) * (size > this.env ? 0.02 : 5 / sr);
      this.shake += (Math.min(1, this.env * 2.4) - this.shake) * quick;

      // held, the fault is locked: nothing gets out but creaking, and everything you play is stored
      this.locked += ((want.hold ? 1 : 0) - this.locked) * quick;
      if (want.hold && this.kept < store.length) store[this.kept++] = x;
      let v = x; if (this.locked > 0.0005 || this.creak) v = x * (1 - 0.55 * this.locked) + this.groan();
      if (this.slam) v += this.rupture();

      twice.up(v); again.up(twice.a); four[0] = again.a; four[1] = again.b; again.up(twice.b); four[2] = again.a; four[3] = again.b;
      this.sag += (this.shake - this.sag) * (this.shake > this.sag ? heavy : light); const drive = g1 * (1 - sags * this.sag);
      for (let j = 0; j < 4; ++j) {
        let u = four[j];
        if (sticks > 0.0005) {                                  // stick and slip
          const s = u - this.at; if (! this.slipping && Math.abs(s) > grip) { this.slipping = true; ++this.slips; }
          if (this.slipping) { this.at += (u - Math.sign(s) * rests - this.at) * 0.24; if (Math.abs(u - this.at) <= rests * 1.25) this.slipping = false; }
          u = blend(u, this.at, sticks);
        } else this.at = u;
        this.low += (u - this.low) * tight; u -= this.low; this.edge += (u - this.edge) * bite; u += sharp * (u - this.edge);
        const y = first.run(u * drive + lean, rock) - rest;

        this.span += spanStep * 0.25; const at = this.cw - this.span, whole = Math.floor(at), f = at - whole, was = column[whole & 8191] * (1 - f) + column[(whole + 1) & 8191] * f;
        this.back += (was - this.back) * dull; const w = y - holds * this.back; column[this.cw] = w; this.cw = (this.cw + 1) & 8191;

        let z = w * even; this.low2 += (z - this.low2) * under; z -= this.low2; this.top += (z - this.top) * over; z = this.top;
        four[j] = second.run(z * g2, rock);
      }
      const early2 = again.down(four[0], four[1]); let y = twice.down(early2, again.down(four[2], four[3])); this.dc += (y - this.dc) * dcCut; y -= this.dc;

      // what each kind of ground sounds like up here: soft ones boom, all of them are a little hollow, and hard ones shine
      y += booms * boom.run(y); y -= hollow * dip.run(y); this.tilt += (y - this.tilt) * pivot; y = (this.tilt + shine * (y - this.tilt)) * even2 * (1 - 0.4 * sags * this.sag);
      this.d1 += (y - this.d1) * depth; this.d2 += (this.d1 - this.d2) * depth; y = blend(this.d1, this.d2, Math.min(1, now.depth * 1.6)) * 0.22;

      mud[this.mudAt] = y; this.wet += (wetTo - this.wet) * quick;
      if (this.wet > 0.001) {
        let q = this.sinkAt + sinkStep / grain; q -= Math.floor(q); this.sinkAt = q; const r = q < 0.5 ? q + 0.5 : q - 0.5, h = Math.sin(Math.PI * q) ** 2;
        let s = read(mud, mudMask, this.mudAt, 3 + q * grain) * h + read(mud, mudMask, this.mudAt, 3 + r * grain) * (1 - h);
        this.murk += (s - this.murk) * murky; y = blend(y, this.murk * 1.15, this.wet);
      }
      this.mudAt = (this.mudAt + 1) & mudMask;

      // the drop when the big one goes
      if (this.subSize > 0.0004) { this.subSize *= 1 - 2.1 / sr; const f = 29 + 58 * Math.exp(-this.slamAge * 3.4); this.sub += f / sr; if (this.sub >= 1) this.sub -= 1; y += Math.sin(TAU * this.sub) * this.subSize; }
      this.slamAge += 1 / sr;

      const w = this.write; past[w] = y;
      const lag = this.lag += gapStep, apart = Math.min(1, lag / (0.004 * sr)); let l = y, r = y;
      if (apart > 0.0005) {
        this.cut += (y - this.cut) * split; const early = (y - this.cut) * 0.55 * apart, keep = 1 - 0.55 * apart;
        const a = read(past, mask, w, 0.84 * lag), b = read(past, mask, w, 1.16 * lag); this.cutL += (a - this.cutL) * split; this.cutR += (b - this.cutR) * split;
        l = early + this.cutL + (a - this.cutL) * keep; r = early + this.cutR + (b - this.cutR) * keep;
        this.wave += 0.7 / sr; if (this.wave >= 1) this.wave -= 1; const s = Math.sin(TAU * this.wave) * 0.0016 * sr, far = Math.min(1, lag / (0.05 * sr)) * 0.62;
        this.rollL += (read(past, mask, w, 2.05 * lag + 0.0016 * sr + s) - this.rollL) * roll; this.rollR += (read(past, mask, w, 2.35 * lag + 0.0016 * sr - s) - this.rollR) * roll;
        l += this.rollL * far; r += this.rollR * far;
      }
      for (const k of this.shocks) {
        if (k.left <= 0) continue;
        if (k.wait > 0) { if (--k.wait === 0) this.events.push({ k: 'after', v: k.size, x: k.side }); continue; }
        const t = 1 - k.left / k.n, j = Math.floor(k.pos), f = k.pos - j, s = (past[j & mask] * (1 - f) + past[(j + 1) & mask] * f) * Math.min(1, t * k.n / (0.002 * sr)) * (1 - t) ** 1.4;
        k.pos += k.step; --k.left; k.low += (s - k.low) * k.tone; l += k.low * k.gl; r += k.low * k.gr;
      }
      this.write = (w + 1) & mask;
      const out = blend(1, 0.3 + 0.35 * this.strain, this.locked) * (1 + (this.slam ? 0.75 * (1 - this.slam.at / this.slam.n) : 0)); l *= out; r *= out; left[i] = l; right[i] = r;
      const m = 0.5 * (l + r); if (Math.abs(m) > Math.abs(this.peak)) this.peak = m; if (++this.count >= 128) { this.trace.push(this.peak); this.peak = 0; this.count = 0; }
    }
    if (this.trace.length > 64) this.trace.splice(0, this.trace.length - 64); if (this.events.length > 40) this.events.splice(0, this.events.length - 40);
  }

  /** After every shock come smaller ones, less and less often: Omori's law, 1 / (c + t). Each is a piece of what you played. */
  aftershocks (force, amount, extra) {
    const { sr, random: r, shocks } = this, n = Math.round(2 + 8 * amount + extra), start = this.write - Math.round(0.006 * sr);
    for (let i = 1; i <= n; ++i) {
      let k = shocks.find(q => q.left <= 0); if (! k) { k = shocks[0]; for (const q of shocks) if (q.wait > k.wait) k = q; if (k.wait <= 0) return; }
      const when = 0.09 + 0.17 * (Math.exp((i - 0.5 * r()) / 3.1) - 1), size = -2.5 - 1.25 * i - 5 * -Math.log(1 - r() * 0.98) * 0.6, deep = r() < 0.36, side = clamp((r() * 2 - 1) * 1.2, -1, 1), gain = Math.min(1, amount * 1.4) * 10 ** (size / 20) * (0.6 + 0.4 * force), a = (side + 1) * Math.PI / 4;
      k.wait = Math.max(1, Math.round(when * sr)); k.step = deep ? 0.5 : 1; k.n = k.left = Math.round((0.07 + 0.24 * r() * r() + (deep ? 0.1 : 0)) * sr); k.pos = start + Math.round(Math.min(when * 0.5, 0.3) * r() * sr) + this.size; k.gl = gain * Math.cos(a) * 1.414; k.gr = gain * Math.sin(a) * 1.414; k.low = 0; k.tone = pole(deep ? 1500 : 1400 + 3800 * r(), sr); k.size = gain; k.side = side;
    }
  }

  tension (dt) {
    const held = this.want.hold;
    if (held) { if (! this.wasHeld) { this.kept = 0; this.strain = 0; } this.strain += (1 - this.strain) * (1 - Math.exp(-dt / 1.5)); }
    else if (this.wasHeld && this.kept > 0) {                   // it goes, all of it at once
      const seconds = this.kept / this.sr, voices = clamp(Math.round(seconds / 0.24), 1, SLABS), length = Math.min(2.8, 0.7 + 0.55 * seconds);
      this.slam = { voices, at: 0, n: Math.round(length * this.sr), size: 1.5 / Math.sqrt(voices) * (0.5 + 0.5 * this.strain) }; this.slamAge = 0; this.subSize = 0.3 * this.strain; this.sub = 0;
      this.events.push({ k: 'slam', v: this.strain }); this.aftershocks(1, 0.45 + 0.5 * this.strain, 0);
    } else if (! held) this.strain *= Math.exp(-dt / 0.5);
    this.wasHeld = held;
  }
  groan () {                                                    // a fault under strain creaks, faster and faster
    const { sr, random: r } = this; this.creak *= 1 - 900 / sr;
    if (this.want.hold && --this.creakAt <= 0) { this.creakAt = Math.round(sr / (4 + 74 * this.strain ** 2) * (0.6 + 0.8 * r())); this.creak = (r() < 0.5 ? -1 : 1) * (0.05 + 0.16 * this.strain * r()); }
    if (Math.abs(this.creak) < 1e-5) this.creak = 0;
    return this.creak * this.locked;
  }
  rupture () {
    const s = this.slam, t = s.at / s.n; let v = 0;
    for (let k = 0; k < s.voices; ++k) { const j = Math.floor(k * this.kept / s.voices) + s.at; if (j < this.kept) v += this.store[j]; }
    if (++s.at >= s.n) this.slam = null;
    return v * s.size * (1 - t) ** 0.8;
  }

  look () {
    const { events, trace, slips } = this; this.events = []; this.trace = []; this.slips = 0;
    return { events, trace, per: 128 / this.sr, slips, shake: this.env, pressure: this.pressure * this.now.liquefy, wet: this.wet, strain: this.want.hold ? this.strain : 0, slam: this.slam ? 1 - this.slam.at / this.slam.n : 0 };
  }
}
FaultLine.defaults = { magnitude: 5.6, ground: 0.25, depth: 0.2, stick: 0.12, distance: 0.15, after: 0, liquefy: 0, hold: false };
FaultLine.smooth = ['magnitude', 'ground', 'depth', 'stick', 'distance', 'after', 'liquefy'];

/* --------------------------------------------------------------- Porch Light */

/** Two copies of a sound, a quarter turn apart at every pitch (two rows of allpass filters, Olli Niemitalo's numbers). With
    them, the note above and the note below that a ring modulator makes can be told apart. */
const TURN_A = [0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737].map(v => v * v), TURN_B = [0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278].map(v => v * v);
class Quarter {
  constructor () { this.p = new Float64Array(16); this.q = new Float64Array(16); this.late = 0; this.i = 0; this.o = 0; }
  static row (c, z, x) { for (let k = 0, j = 0; k < 4; ++k, j += 4) { const y = c[k] * (x + z[j + 3]) - z[j + 1]; z[j + 1] = z[j]; z[j] = x; z[j + 3] = z[j + 2]; z[j + 2] = y; x = y; } return x; }
  run (x) { const a = Quarter.row(TURN_A, this.p, x); this.i = this.late; this.late = a; this.o = Quarter.row(TURN_B, this.q, x); }
}

/** An octave fuzz the way of the Foxx Tone Machine: the wave is folded over in the middle, which doubles its pitch, and squashed. */
const squash = x => x / Math.sqrt(1 + x * x), squashArea = x => Math.sqrt(1 + x * x);
class Sting {
  constructor (sr) { this.sr = sr; this.twice = new Twice(); this.low = 0; this.x1 = 0; this.f1 = 1; this.x2 = 0; this.f2 = 0; this.x3 = 0; this.f3 = 1; this.fold = 0; this.top = 0; this.env = 0; this.still = 0; this.calm = pole(70, sr); const s = 2 * sr; this.deep = pole(95, s); this.slow = pole(35, s); this.bright = pole(6200, s); }
  run (x, amount, drive, fold) {
    const size = Math.abs(x); this.env += (size - this.env) * (size > this.env ? 0.05 : 12 / this.sr); const awake = clamp((this.env - 0.0016) / 0.005, 0, 1);
    this.twice.up(x * awake); let first = 0, second = 0;
    for (let half = 0; half < 2; ++half) {
      let v = half ? this.twice.b : this.twice.a; this.low += (v - this.low) * this.deep; v = (v - this.low) * 2.2;
      let f = squashArea(v), d = v - this.x1, y = Math.abs(d) < 1e-5 ? squash(0.5 * (v + this.x1)) : (f - this.f1) / d; this.x1 = v; this.f1 = f;
      f = 0.5 * y * Math.abs(y); d = y - this.x2; let o = Math.abs(d) < 1e-5 ? Math.abs(0.5 * (y + this.x2)) : (f - this.f2) / d; this.x2 = y; this.f2 = f;
      this.fold += (o - this.fold) * this.slow; o = 2.1 * (o - this.fold); v = blend(y, o, fold) * drive + 0.12;
      f = squashArea(v); d = v - this.x3; y = Math.abs(d) < 1e-5 ? squash(0.5 * (v + this.x3)) : (f - this.f3) / d; this.x3 = v; this.f3 = f;
      this.top += (y - 0.119 - this.top) * this.bright; if (half) second = this.top; else first = this.top;
    }
    const y = this.twice.down(first, second); this.still += (y - this.still) * this.calm;       // an offset would make the wings sing by themselves
    return blend(x, (y - this.still) * 0.22, amount);
  }
}

const INSECTS = 9, FLIGHT = [0, -0.62, 0.55, -0.28, 0.87, -1, 0.31, 0.71, -0.83], LANDS = [2.6, 3.4, 4.3, 2.1, 5.2, 3.8, 6.1, 2.9, 4.8];

class PorchLight {
  constructor (sr) {
    this.sr = sr; this.random = random(67); const r = this.random; this.want = { ...PorchLight.defaults }; this.now = { ...PorchLight.defaults }; this.note = new NoteEar(sr); this.ear = new Ear(sr);
    this.turn = new Quarter(); this.before = new Sting(sr); this.afterL = new Sting(sr); this.afterR = new Sting(sr); this.env = 0; this.open = false; this.dark = 0; this.loudest = 0; this.last = 0; this.snap = 0;
    this.units = FLIGHT.map((u, i) => ({ u, phase: r(), step: 0, log: 0, own: 0, dart: 0, goal: 0, wait: 0, shown: 0, gl: 0, gr: 0, orbit: r() * TAU, hz: 0, flip: i % 2 ? -1 : 1 }));
    this.dcL = 0; this.dcR = 0; this.l1 = 0; this.l2 = 0; this.r1 = 0; this.r2 = 0; this.fresh = true; this.events = []; this.below = 1; this.above = 1;
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 32) this.block(input, left, right, from, Math.min(n, from + 32)); }

  block (input, left, right, from, to) {
    const { sr, want, now, note, units, ear, turn } = this, count = to - from, dt = count / sr, ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of PorchLight.smooth) now[k] += (want[k] - now[k]) * ease;
    const top = this.loudest; this.loudest = 0;
    this.env += (top - this.env) * (1 - Math.exp(-dt / (top > this.env ? 0.004 : 0.17)));
    this.dark += ((want.hold ? 1 : 0) - this.dark) * (1 - Math.exp(-dt / (want.hold ? 0.2 : 0.14)));       // lights out: they settle

    const base = Math.log2(3) + now.wings * Math.log2(5000 / 3), many = 1 + 8 * now.swarm, wide = 0.08 + 0.62 * now.swarm, lamp = now.lamp * 3.2 * Math.min(1, this.env * 1.9), flit = now.flit * now.flit * 2.1, court = now.court;
    let power = 0;
    for (let k = 0; k < INSECTS; ++k) {
      const b = units[k], shows = clamp(many - k, 0, 1); b.shown += (shows - b.shown) * ease; power += b.shown * b.shown;
      const own = base + b.u * wide;
      // a courting pair of mosquitoes tune their wings to each other, his three beats against her two: here they go to the nearest half step of your note's own frequency
      if (note.hz > 0) { const step = note.hz / 2, near = Math.max(1, Math.round(2 ** own / step)), goal = Math.log2(near * step); b.log = b.log ? b.log + (goal - b.log) * (1 - Math.exp(-dt / 0.055)) : goal; }
      if (--b.wait <= 0) { const s = 0.09 + 0.75 * this.random() ** 1.7; b.wait = Math.round(s / dt * (1.25 - 0.75 * now.flit)); b.goal = this.random() < 0.3 ? 0 : (this.random() + this.random() - 1) * 1.35; }
      b.dart += (b.goal - b.dart) * (1 - Math.exp(-dt / 0.05));
      let log = (b.log ? blend(own, b.log, court) : own) + lamp + b.dart * flit; log = blend(log, Math.log2(LANDS[k]), this.dark); b.hz = 2 ** log;
      const step = Math.min(0.45, b.hz / sr); if (this.fresh) b.step = step; b.to = (step - b.step) / count;
      b.orbit += dt * (0.5 + 0.16 * k) * (1 + 3 * now.flit) * b.flip; const spread = now.spread * clamp((many - 1) * 0.8, 0, 1), pan = clamp(Math.sin(b.orbit) * spread, -1, 1), a = (pan + 1) * Math.PI / 4; b.pan = pan; b.l = Math.cos(a) * 1.414; b.r = Math.sin(a) * 1.414;
    }
    const each = 1 / Math.sqrt(power); for (const b of units) { b.gl1 = (b.shown * each * b.l - b.gl) / count; b.gr1 = (b.shown * each * b.r - b.gr) / count; if (this.fresh) { b.gl = b.shown * each * b.l; b.gr = b.shown * each * b.r; b.gl1 = b.gr1 = 0; b.to = 0; } }
    this.fresh = false;

    const stung = Math.min(1, now.sting * 9), drive = 10 ** ((6 + 34 * now.sting) / 20), fold = Math.min(0.96, 0.4 + 0.85 * now.sting), lastTo = want.order === 1 ? 1 : 0, snapTo = want.beat === 1 ? 1 : 0, belowTo = want.notes === 2 ? 0 : 1, aboveTo = want.notes === 0 ? 0 : 1;
    const tone = pole(Math.min(sr * 0.45, 17000 * 0.042 ** now.dusk), sr), quick = glide(0.006, sr), dc = pole(22, sr), spread = now.spread;

    for (let i = from; i < to; ++i) {
      const x = input ? input[i] : 0; note.push(x); ear.hear(x); if (ear.force > 0) this.events.push({ k: 'hit', v: ear.force }); this.loudest = Math.max(this.loudest, Math.abs(x)); this.last += (lastTo - this.last) * quick; this.snap += (snapTo - this.snap) * quick; this.below += (belowTo - this.below) * quick; this.above += (aboveTo - this.above) * quick;
      const v = stung > 0.0005 && this.last < 0.999 ? this.before.run(x, stung * (1 - this.last), drive, fold) : x; turn.run(v);
      let l = 0, r = 0;
      for (const b of units) {
        b.step += b.to; b.phase += b.step; if (b.phase >= 1) b.phase -= 1; b.gl += b.gl1; b.gr += b.gr1; if (b.shown < 0.001) continue;
        let c = Math.cos(TAU * b.phase), s = Math.sin(TAU * b.phase); if (this.snap > 0.001) { const p = 4.5 * c, q = 4.5 * s; c = blend(c, p / Math.sqrt(1 + p * p), this.snap); s = blend(s, q / Math.sqrt(1 + q * q), this.snap); }
        const down = (turn.i * c - turn.o * s) * this.below, up = (turn.i * c + turn.o * s) * this.above, apart = spread * this.below * this.above, a = b.flip > 0 ? down : up, z = b.flip > 0 ? up : down;   // the note below, and the note above
        const g = 1 / Math.sqrt(1 + (1 - apart) * (1 - apart) * this.below * this.above) ; l += (a + (1 - apart) * z) * g * b.gl; r += (z + (1 - apart) * a) * g * b.gr;
      }
      this.dcL += (l - this.dcL) * dc; this.dcR += (r - this.dcR) * dc; l -= this.dcL; r -= this.dcR;
      if (stung > 0.0005 && this.last > 0.001) { l = this.afterL.run(l, stung * this.last, drive, fold); r = this.afterR.run(r, stung * this.last, drive, fold); }
      this.l1 += (l - this.l1) * tone; this.r1 += (r - this.r1) * tone; this.l2 += (this.l1 - this.l2) * tone; this.r2 += (this.r1 - this.r2) * tone; left[i] = this.l2; right[i] = this.r2;
    }
    if (this.events.length > 40) this.events.splice(0, this.events.length - 40);
  }

  look () { const events = this.events; this.events = []; return { events, hz: this.units.map(b => b.hz), shown: this.units.map(b => b.shown), dart: this.units.map(b => b.dart), pan: this.units.map(b => b.pan || 0), lamp: Math.min(1, this.env * 1.9), dark: this.dark, note: this.env > 0.012 ? this.note.hz : 0 }; }
}
PorchLight.defaults = { wings: 0.5, court: 0, swarm: 0, flit: 0, lamp: 0, sting: 0, spread: 0, dusk: 0.2, notes: 1, beat: 0, order: 0, hold: false };
PorchLight.smooth = ['wings', 'court', 'swarm', 'flit', 'lamp', 'sting', 'spread', 'dusk'];

/* ---------------------------------------------------------------- Heliopause */

// How many bits a second there are for your guitar. Voyager had 115,200 at Jupiter and 44,800 at Saturn (JPL, Voyager
// Telecommunication, table 3-8), and has 160 now, which is too few for any sound: the knob stops at 1,200.
const LAUNCH = 705600, FARTHEST = 1200;

class Heliopause {
  constructor (sr) {
    this.sr = sr; this.random = random(71); this.want = { ...Heliopause.defaults }; this.now = { ...Heliopause.defaults }; this.note = new NoteEar(sr); this.ear = new Ear(sr);
    this.level = 0.05; this.rateLog = 0; this.before = 0; this.fade = 0; this.fadeTo = 0; this.fadeAt = 0;
    const row = () => new Float32Array(65536), side = () => ({ clock: 0, held: 0, pend: 0, round: 0, guess: 0, at: 0, length: 1, fresh: false, lost: false, row: row(), good: row(), goodLength: 0, loop: row(), loopAt: 0, l1: 0, l2: 0, bad: 0 });
    this.sides = [side(), side()]; this.recent = row(); this.recentAt = 0; this.stuck = false; this.loopLength = 1; this.two = 0;
    this.size = 1 << Math.ceil(Math.log2(sr * 1.5)); this.echo = new Float32Array(this.size); this.write = 0; this.lag = 0; this.row = []; this.events = []; this.dc = 0;
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 32) this.block(input, left, right, from, Math.min(n, from + 32)); }

  block (input, left, right, from, to) {
    const { sr, want, now, note, ear, sides, recent, echo } = this, count = to - from, dt = count / sr, ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of Heliopause.smooth) now[k] += (want[k] - now[k]) * ease;

    // so many bits a second, spent on shades (how finely each dot is measured) or on dots
    const budget = LAUNCH * (FARTHEST / LAUNCH) ** now.distance, bits = 1 + 11 * now.shades ** 1.25, free = clamp(budget / bits, 180, sr * 1.02); this.bits = bits; this.budget = budget;
    let goal = Math.log2(free); if (note.hz > 0 && now.lock > 0.004) goal = blend(goal, Math.log2(Math.max(3, Math.round(free / note.hz)) * note.hz), Math.min(1, now.lock * 1.15));
    this.rateLog = this.rateLog ? this.rateLog + (goal - this.rateLog) * (1 - Math.exp(-dt / 0.02)) : goal; const rate = Math.min(sr, 2 ** this.rateLog), step = rate / sr, whole = step >= 0.999; this.rate = rate;
    this.steps = 2 ** (bits - 1); this.bend = 3 + 70 * clamp((9 - bits) / 8, 0, 1) ** 2; this.scale = Math.log(1 + this.bend); this.tame = 1 - 0.5 * clamp((2.6 - bits) / 1.6, 0, 1);

    // the signal fades and comes back, so mistakes come in showers
    if ((this.fadeAt -= dt) <= 0) { this.fadeAt = 0.05 + 0.5 * this.random(); this.fadeTo = this.random(); } this.fade += (this.fadeTo - this.fade) * (1 - Math.exp(-dt / 0.07));
    const noise = now.noise; this.wrong = noise < 0.004 ? 0 : clamp(0.16 * noise ** 2.4 * (0.12 + 1.9 * this.fade ** 3), 0, 0.4) * Math.min(1, 9000 / rate) * clamp((this.level - 0.012) / 0.02, 0, 1); this.drops = now.lines < 0.004 ? 0 : clamp(now.lines ** 1.15 * (0.55 + 0.75 * this.fade), 0, 0.94);
    this.lineTo = Math.max(6, Math.round(0.011 * 62 ** now.line * rate));
    const lagTo = (0.055 + 0.86 * now.distance ** 1.25) * sr, reply = now.reply * 0.93, dish = pole(Math.min(sr * 0.45, 17000 * 0.05 ** (1 - now.dish)), sr), mask = this.size - 1; if (! this.lag) this.lag = lagTo; const lagStep = (lagTo - this.lag) * (1 - Math.exp(-count / (0.12 * sr))) / count;
    const rise = glide(0.0015, sr), fall = glide(1.5, sr), [a, b] = sides;

    // two transmitters: the second one sends its dots halfway between the first one's, and has its own bad luck
    const two = want.link === 1; if (two !== this.two) { this.two = two; b.clock = (a.clock + (two ? 0.5 : 0)) % 1; if (! two) { b.held = a.held; b.guess = a.guess; b.at = a.at; b.length = a.length; b.lost = a.lost; b.goodLength = a.goodLength; b.good.set(a.good); b.row.set(a.row); b.loop.set(a.loop); b.loopAt = a.loopAt; } }

    if (want.hold && ! this.stuck) {                            // the memory gives out: the last line, round and round
      this.stuck = true; const n = this.loopLength = clamp(this.lineTo, 6, 60000); for (const s of sides) { for (let k = 0; k < n; ++k) s.loop[k] = recent[(this.recentAt - n + k) & 65535]; s.loopAt = 0; } this.events.push({ k: 'stuck' });
    } else if (! want.hold) this.stuck = false;

    for (let i = from; i < to; ++i) {
      const own = input ? input[i] : 0; note.push(own); ear.hear(own); if (ear.struck) a.fresh = b.fresh = true; if (ear.force > 0) this.events.push({ k: 'hit', v: ear.force });
      const back = reply > 0.001 ? read(echo, mask, this.write, this.lag) * reply : 0, x = own + back / (1 + 0.35 * Math.abs(back)); this.lag += lagStep;
      const size = Math.abs(x); this.level += (size - this.level) * (size > this.level ? rise : fall); const full = Math.max(0.012, this.level * 1.12), v = x / full;

      const l = this.dot(a, step, whole, v, full, true), r = two ? this.dot(b, step, whole, v, full, false) : l;
      this.before = v;
      const m = 0.5 * (l + r); this.dc += (m - this.dc) * 0.0012; echo[this.write] = m - this.dc; this.write = (this.write + 1) & mask;
      a.l1 += (l - a.l1) * dish; b.l1 += (r - b.l1) * dish; a.l2 += (a.l1 - a.l2) * dish; b.l2 += (b.l1 - b.l2) * dish; left[i] = a.l2; right[i] = b.l2;
    }
    if (this.events.length > 40) this.events.splice(0, this.events.length - 40);
  }

  /** One transmitter, one sample on: measures and sends the next dot when it's time for it, and holds it until the one after. */
  dot (s, step, whole, v, full, first) {
    s.clock += step; let t = -1;
    if (whole) { s.clock = 0; t = 0; } else if (s.clock >= 1) { s.clock -= 1; t = Math.min(1, s.clock / step); }
    if (t < 0) { const out = s.pend; s.pend = s.held; return out; }
    const { steps, bend, scale } = this, exact = v + (this.before - v) * t, small = Math.abs(exact) * full < 0.0012 ? 0 : Math.sign(exact) * Math.log(1 + bend * Math.min(1, Math.abs(exact))) / scale, reach = 0.34, differences = this.want.send === 1;
    if (s.at >= s.length || s.fresh) this.nextLine(s);
    const at = s.at++, slip = this.wrong > 0 && this.random() < this.wrong; let q;
    if (differences && at > 0) { let e = clamp(Math.round((small - s.guess) / reach * steps) / steps, -1, 1); if (slip) { e = this.flip(e); ++s.bad; } q = s.guess = clamp(s.guess * 0.9985 + e * reach, -1.1, 1.1); }
    else { q = Math.round(small * steps) / steps; if (slip) { q = this.flip(q); ++s.bad; } s.guess = q; }
    let y = Math.sign(q) * ((1 + bend) ** Math.abs(q) - 1) / bend * full * this.tame; s.row[at & 65535] = y; if (s.lost) y = s.good[at % s.goodLength];
    if (this.stuck) { y = s.loop[s.loopAt]; if (++s.loopAt >= this.loopLength) { s.loopAt = 0; this.spoil(s, full); } } else if (first) { this.recent[this.recentAt] = y; this.recentAt = (this.recentAt + 1) & 65535; }
    if (first && this.row.length < 400) this.row.push(clamp(y / full / this.tame, -1, 1));
    const d = whole ? 0 : y - s.held, out = s.pend + d * t * t * 0.5; s.held = y; s.pend = y - d * (1 - t) * (1 - t) * 0.5; return out;        // a rounded step, so that only the probe's own dots make wrong notes
  }

  /** One bit arrives the wrong way round. The first is the sign, the next is worth a half, then a quarter... */
  flip (q) {
    const j = Math.floor(this.random() * (this.bits + 0.999)); if (j === 0) return q === 0 ? 1 : -q;
    const worth = 2 ** -j, size = Math.abs(q), set = Math.floor(size / worth + 1e-6) & 1; return (q < 0 ? -1 : 1) * Math.min(1, set ? size - worth : size + worth);
  }
  nextLine (s) {
    if (! s.lost && s.at > 5) { const spare = s.good; s.good = s.row; s.row = spare; s.goodLength = Math.min(s.at, 65535); }
    s.lost = ! s.fresh && this.drops > 0 && s.goodLength > 0 && this.random() < this.drops; if (s.lost) this.events.push({ k: 'lost' });
    s.fresh = false; s.at = 0; s.length = this.lineTo;
  }
  spoil (s, full) {                                             // and every time round, another few bits of it are gone
    const n = this.loopLength, worth = Math.max(0.03, full);
    for (let k = 0; k < 1 + n * 0.0045; ++k) { const j = Math.floor(this.random() * n), w = worth * 2 ** -Math.floor(this.random() * 4); s.loop[j] = this.random() < 0.3 ? -s.loop[j] : clamp(s.loop[j] + (this.random() < 0.5 ? -w : w), -1, 1); }
  }

  look () { const { events, row, sides } = this; this.events = []; this.row = []; const bad = sides[0].bad + sides[1].bad; sides[0].bad = sides[1].bad = 0; return { events, row, bad, lost: sides[0].lost || sides[1].lost, stuck: this.stuck, rate: this.rate || 0, bits: this.bits || 8, budget: this.budget || LAUNCH, level: this.level, fade: this.fade, echo: this.now.reply }; }
}
Heliopause.defaults = { distance: 0.4, shades: 0.5, lock: 0, noise: 0, lines: 0, line: 0.5, reply: 0, dish: 0.8, send: 0, link: 1, hold: false };
Heliopause.smooth = ['distance', 'shades', 'lock', 'noise', 'lines', 'line', 'reply', 'dish'];

/* ---------------------------------------------------------------------- Rig */

const KINDS = { fault: FaultLine, porch: PorchLight, helio: Heliopause };

/** One pedal at a time. Mix is all dry on the left, all effect on the right, and both in full in the middle. */
class Rig {
  constructor (sr) { this.sr = sr; this.kind = 'fault'; this.next = null; this.e = new FaultLine(sr); this.want = { on: true, mix: 0.5, volume: 0 }; this.on = 1; this.mix = 0.5; this.volume = 1; this.gap = 1; this.l = new Float32Array(128); this.r = new Float32Array(128); }
  set (values) {
    const { pedal, on, mix, volume, ...rest } = values;
    if (pedal && pedal !== (this.next?.kind || this.kind)) this.next = pedal === this.kind ? null : { kind: pedal, e: new KINDS[pedal](this.sr) };
    if (on !== undefined) this.want.on = on; if (mix !== undefined) this.want.mix = mix; if (volume !== undefined) this.want.volume = volume;
    const e = this.next?.e || this.e; Object.assign(e.want, rest); if (this.next) Object.assign(e.now, e.want);
  }
  /** Begins with these settings at once, without gliding to them. */
  start (values) { this.set(values); if (this.next) { this.kind = this.next.kind; this.e = this.next.e; this.next = null; } Object.assign(this.e.now, this.e.want); this.on = this.want.on ? 1 : 0; this.mix = this.want.mix; this.volume = 10 ** (this.want.volume / 20); }
  process (input, left, right, n) {
    const { sr } = this;
    for (let from = 0; from < n; from += 128) {
      const m = Math.min(128, n - from), x = input ? input.subarray(from, from + m) : null, { l, r } = this;
      this.e.process(x, l, r, m);
      const volume = 10 ** (this.want.volume / 20), slow = glide(0.02, sr), quick = glide(0.006, sr);
      for (let i = 0; i < m; ++i) {
        this.mix += (this.want.mix - this.mix) * slow; this.volume += (volume - this.volume) * slow; this.on += ((this.want.on ? 1 : 0) - this.on) * quick; this.gap += ((this.next ? 0 : 1) - this.gap) * quick;
        const v = x ? x[i] : 0, dry = Math.min(1, 2 - 2 * this.mix), wet = Math.min(1, 2 * this.mix) * this.gap, on = this.on * this.volume, off = 1 - this.on;
        left[from + i] = v * off + (v * dry + l[i] * wet) * on; right[from + i] = v * off + (v * dry + r[i] * wet) * on;
      }
      if (this.next && this.gap < 0.01) { this.kind = this.next.kind; this.e = this.next.e; this.next = null; }
    }
  }
  look () { return { pedal: this.kind, ...this.e.look() }; }
}

Object.assign(globalThis, { Rig, PedalKinds: KINDS });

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
