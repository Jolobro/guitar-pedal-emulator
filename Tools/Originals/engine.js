// Four pedal ideas, as sound engines. Each takes one real thing literally:
//   ThinIce       reverb    a pick is a stone skimming over a frozen lake, where high notes travel faster than low ones
//   Murmuration   delay     every echo is a bird, and the flock really flies
//   TwelveClocks  tremolo   twelve pendulums, each opening and closing its own slice of the sound
//   AllClear      synth     an air raid siren whose heavy motor chases the note you play
// Mono in, stereo out, no oversampling. Rig, at the end, switches between them and does On, Mix and Volume.
//
// This is the engine of the listening page where the user kept all four with every sound (2026-12-31). The pedals in Source/Pedals are the
// same thing in C++, and reference.js makes the numbers that their tests hold them to. One thing is different from the page:
// All Clear hears each step of 32 samples only once it's over, so that what it does can't depend on the size of a host's blocks.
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

/* ------------------------------------------------------------------ Thin Ice */

// On floating ice, bending waves obey w^2 = D k^5 / rho (Cryosphere 15, 2939, equation 12, without gravity), so a
// frequency's travel time goes with f^-0.6. A long row of allpass filters has the same travel times when their corners
// are spread the right way.
const EARLY = 420, LOOP = 96, ICE_LOW = 140, ICE_HIGH = 3200;
const LAKE = [0.74, 0.91, 1.09, 1.31], GRAIN = [0.171, 0.203, 0.235, 0.269];

class ThinIce {
  constructor (sr) {
    this.sr = sr; this.ear = new Ear(sr); this.random = random(17);
    this.want = { ...ThinIce.defaults }; this.now = { ...ThinIce.defaults };
    this.cL = new Float64Array(EARLY); this.cR = new Float64Array(EARLY); this.sL = new Float64Array(EARLY); this.sR = new Float64Array(EARLY);
    this.cLoop = new Float64Array(LOOP); this.s = [0, 1, 2, 3].map(() => new Float64Array(LOOP));
    this.size = 1 << Math.ceil(Math.log2(sr * 1.6)); this.lines = [0, 1, 2, 3].map(() => new Float32Array(this.size)); this.write = 0;
    this.d = new Float64Array(4); this.at = new Float64Array([0, 0.3, 0.55, 0.8]); this.low = new Float64Array(4); this.sub = new Float64Array(4);
    this.g = new Float64Array(4); this.snowL = 0; this.snowR = 0; this.chirp = -1; this.frozen = 0; this.melting = 0; this.energy = 0; this.keep = 0; this.lift = 1;
    this.pushL = new Float64Array(64); this.pushR = new Float64Array(64); this.strain = 0; this.cracks = []; this.stone = null; this.click = 1; this.clickSize = 0; this.clickSide = 0; this.clickLow = 0; this.burst = 0; this.burstSide = 0; this.burstLow = 0; this.events = []; this.loud = 0; this.first = true;
  }

  tune (chirp) {
    const up = 2 ** (6 * (1 - chirp)), a = ICE_LOW ** 0.4, b = ICE_HIGH ** 0.4;
    const c = hz => { const t = Math.tan(Math.min(1.5, Math.PI * hz / this.sr)); return (t - 1) / (t + 1); };
    for (let i = 0; i < EARLY; ++i) {
      const hz = (a + (b - a) * (i + 0.5) / EARLY) ** 2.5 * up;
      this.cL[i] = c(hz); this.cR[i] = c(hz * 1.045);
    }
    for (let i = 0; i < LOOP; ++i) this.cLoop[i] = c((a + (b - a) * (i + 0.5) / LOOP) ** 2.5 * up);
    this.chirp = chirp;
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 64) this.block(input, left, right, from, Math.min(n, from + 64)); }

  block (input, left, right, from, to) {
    const { sr, want, now, lines, d, at, g, low, sub, cL, cR, sL, sR, cLoop, size } = this, mask = size - 1, count = to - from;
    const ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of ThinIce.smooth) now[k] += (want[k] - now[k]) * ease;
    if (Math.abs(now.chirp - this.chirp) > 0.0008 || this.first) this.tune(now.chirp);

    const crossing = 0.045 * 18 ** now.lake, seconds = 0.4 * 75 ** now.decay;
    let sum = 0;
    for (let k = 0; k < 4; ++k) {
      const wants = Math.round(crossing * LAKE[k] * sr);
      if (this.first) d[k] = wants; else { d[k] += (wants - d[k]) * (1 - Math.exp(-count / (0.18 * sr))); if (Math.abs(d[k] - wants) < 0.02) d[k] = wants; }
      g[k] = 10 ** (-3 * crossing * LAKE[k] / seconds); sum += g[k] * g[k];
    }
    this.first = false;
    this.frozen += ((want.hold ? 1 : 0) - this.frozen) * (1 - Math.exp(-count / (0.05 * sr)));
    if (this.frozen < 0.0005) this.frozen = 0;
    const frozen = this.frozen, open = 1 - frozen, into = Math.sqrt(Math.max(0.02, 1 - sum / 4)) * open, clear = frozen * (1 - this.melting), cut = 1 - clear;

    // Frozen solid: whatever a crossing costs or adds is evened out, so it holds for as long as the switch does
    if (! want.hold) { this.keep = this.energy; this.lift = 1; }
    else if (this.energy > 1e-9) this.lift = clamp((this.keep / this.energy) ** 0.35, 0.35, 1.5);

    const st = Math.abs(now.melt) < 0.04 ? 0 : now.melt, step = 1 - 2 ** (st / 12);
    this.melting += ((st !== 0 ? 1 : 0) - this.melting) * (1 - Math.exp(-count / (0.06 * sr)));
    const melting = this.melting < 0.001 ? 0 : this.melting;
    // while frozen, the chord itself stays and only a shifted copy is laid over it each time round
    const still = blend(1 - melting, 1, frozen), moved = melting * blend(1, 0.34, frozen);
    const snow = pole(Math.min(sr * 0.45, 15000 * 0.045 ** now.snow), sr), snowEarly = pole(Math.min(sr * 0.45, 19000 * 0.09 ** now.snow), sr), rumble = pole(55 + 110 * clamp(-now.melt / 12, 0, 1), sr);
    const [s0, s1, s2, s3] = this.s, gathers = glide(0.25, sr), { pushL, pushR } = this;
    let square = 0;
    this.play(input, from, count);

    for (let i = from; i < to; ++i) {
      // the first crossing, straight from the pick
      let a = pushL[i - from], b = pushR[i - from];
      for (let j = 0; j < EARLY; ++j) {
        const ca = cL[j], cb = cR[j], ya = ca * a + sL[j], yb = cb * b + sR[j];
        sL[j] = a - ca * ya; sR[j] = b - cb * yb; a = ya; b = yb;
      }
      this.snowL += (a - this.snowL) * snowEarly; this.snowR += (b - this.snowR) * snowEarly; a = this.snowL; b = this.snowR;

      // and back from the far shore, again and again
      const w = this.write;
      let y0 = 0, y1 = 0, y2 = 0, y3 = 0;
      for (let k = 0; k < 4; ++k) {
        const line = lines[k];
        let v = still > 0 ? read(line, mask, w, d[k]) * still : 0;
        if (melting > 0) {
          const span = GRAIN[k] * sr; let p = at[k] + step / span; p -= Math.floor(p); at[k] = p;
          const q = p < 0.5 ? p + 0.5 : p - 0.5, u = Math.sin(Math.PI * p), h = u * u;
          v += (read(line, mask, w, d[k] + p * span) * h + read(line, mask, w, d[k] + q * span) * (1 - h)) * moved;
        }
        if (k === 0) y0 = v; else if (k === 1) y1 = v; else if (k === 2) y2 = v; else y3 = v;
      }
      for (let j = 0; j < LOOP; ++j) {
        const c = cLoop[j], a0 = c * y0 + s0[j], a1 = c * y1 + s1[j], a2 = c * y2 + s2[j], a3 = c * y3 + s3[j];
        s0[j] = y0 - c * a0; s1[j] = y1 - c * a1; s2[j] = y2 - c * a2; s3[j] = y3 - c * a3; y0 = a0; y1 = a1; y2 = a2; y3 = a3;
      }
      low[0] += (y0 - low[0]) * snow; low[1] += (y1 - low[1]) * snow; low[2] += (y2 - low[2]) * snow; low[3] += (y3 - low[3]) * snow;
      y0 = low[0] + (y0 - low[0]) * clear; y1 = low[1] + (y1 - low[1]) * clear; y2 = low[2] + (y2 - low[2]) * clear; y3 = low[3] + (y3 - low[3]) * clear;
      sub[0] += (y0 - sub[0]) * rumble; sub[1] += (y1 - sub[1]) * rumble; sub[2] += (y2 - sub[2]) * rumble; sub[3] += (y3 - sub[3]) * rumble;
      y0 -= sub[0] * cut; y1 -= sub[1] * cut; y2 -= sub[2] * cut; y3 -= sub[3] * cut;
      square += y0 * y0 + y1 * y1 + y2 * y2 + y3 * y3;

      const p = 0.5 * (y0 + y1), q = 0.5 * (y0 - y1), r = 0.5 * (y2 + y3), t = 0.5 * (y2 - y3), hold = frozen * this.lift;
      lines[0][w] = a * into + (p + r) * (g[0] * open + hold);
      lines[1][w] = b * into + (q + t) * (g[1] * open + hold);
      lines[2][w] = b * into + (p - r) * (g[2] * open + hold);
      lines[3][w] = a * into + (q - t) * (g[3] * open + hold);
      this.write = (w + 1) & mask;
      left[i] = 0.95 * a + 0.85 * (y0 + y2); right[i] = 0.95 * b + 0.85 * (y1 + y3);
    }
    this.energy += (square / count - this.energy) * (1 - (1 - gathers) ** count);
    this.loud = Math.sqrt(this.energy);
    if (this.events.length > 40) this.events.splice(0, this.events.length - 40);
  }

  /** What lands on the ice in this block: the guitar, and any cracks it causes. */
  play (input, from, count) {
    const { sr, now, ear, pushL, pushR } = this, tone = pole(2600, sr), loud = (0.35 + 2.1 * now.chirp) * 1.9, thud = pole(170, sr);
    for (let i = 0; i < count; ++i) {
      const x = input ? input[from + i] : 0;
      ear.hear(x); pushL[i] = pushR[i] = x * 0.9;
      if (ear.force > 0) {
        this.events.push({ k: 'hit', v: ear.force });
        if (now.stone > 0.01) this.stone = { left: 1 + Math.round(ear.force * (1 + 6 * now.stone)), wait: 1, gap: (0.07 + 0.17 * ear.force) * sr, size: 0.35 + 0.65 * ear.force, side: 0, way: (this.random() < 0.5 ? -1 : 1) * (0.2 + 0.25 * this.random()) };
        this.strain += now.crack * (0.18 + 0.95 * ear.force);
        if (now.crack > 0.01 && this.strain > 0.3 + 0.75 * this.random()) this.crack(ear.force);
      }
      if (this.cracks.length) {
        for (const c of this.cracks) if (--c.wait === 0) { this.burst = c.size; this.burstSide = c.side; this.events.push({ k: 'crack', v: c.size, x: c.side }); }
        if (this.cracks[0].wait <= 0) this.cracks.shift();
      }
      if (this.burst > 0.0005) {                                // a crack is a few milliseconds of splintering
        this.burstLow += ((this.random() * 2 - 1) * this.burst * loud - this.burstLow) * tone; this.burst *= 1 - 260 / sr;
        pushL[i] += this.burstLow * (0.5 - 0.5 * this.burstSide); pushR[i] += this.burstLow * (0.5 + 0.5 * this.burstSide);
      }
      // a stone: one clean tick for every time it touches the ice, closer and closer together
      const stone = this.stone;
      if (stone && --stone.wait <= 0) {
        this.click = 0; this.clickSize = stone.size; this.clickSide = stone.side; this.events.push({ k: 'stone', v: stone.size, x: stone.side });
        stone.wait = Math.round(stone.gap); stone.gap *= 0.76; stone.size *= 0.8; stone.side = clamp(stone.side + stone.way, -1, 1);
        if (--stone.left <= 0) this.stone = null;
      }
      const tick = this.click < 1 ? Math.sin(Math.PI * this.click) * this.clickSize * now.stone * loud * 1.05 : 0;
      if (this.click < 1) this.click += 1 / (0.00045 * sr);
      this.clickLow += (tick - this.clickLow) * thud; const t = tick - this.clickLow;
      pushL[i] += t * (0.7 - 0.5 * this.clickSide); pushR[i] += t * (0.7 + 0.5 * this.clickSide);
    }
  }

  crack (force) {
    this.strain = 0;
    let wait = 1, size = 0.55 + 0.6 * force; const side = this.random() * 2 - 1, more = Math.floor(this.random() * (1 + 6 * this.now.crack));
    for (let i = 0; i <= more; ++i) {
      this.cracks.push({ wait: Math.round(wait), size, side: clamp(side + (this.random() - 0.5) * i * 0.6, -1, 1) });
      wait += this.sr * (0.018 + 0.17 * this.random() ** 1.6); size *= 0.45 + 0.5 * this.random();
    }
  }

  look () { const events = this.events; this.events = []; return { events, loud: this.loud, frozen: this.frozen, strain: this.strain }; }
}
ThinIce.defaults = { chirp: 0.8, stone: 0.4, lake: 0.35, decay: 0.45, melt: 0, crack: 0, snow: 0.3, hold: false };
ThinIce.smooth = ['chirp', 'stone', 'lake', 'decay', 'melt', 'crack', 'snow'];

/* --------------------------------------------------------------- Murmuration */

const FLOCK = 48, NEAREST = 7;                                  // starlings keep track of six or seven neighbours (Ballerini 2008)

class Murmuration {
  constructor (sr) {
    this.sr = sr; this.ear = new Ear(sr); this.random = random(23); const r = this.random;
    this.want = { ...Murmuration.defaults }; this.now = { ...Murmuration.defaults };
    this.size = 1 << Math.ceil(Math.log2(sr * 4)); this.line = new Float32Array(this.size); this.high = new Float32Array(this.size); this.write = 0;
    this.p = new Float32Array(FLOCK * 3); this.v = new Float32Array(FLOCK * 3); this.flee = new Float32Array(FLOCK * 3); this.near = new Int16Array(FLOCK * NEAREST);
    for (let i = 0; i < FLOCK * 3; ++i) { this.p[i] = (r() - 0.5) * 1.1; this.v[i] = (r() - 0.5) * 0.8; }
    const each = f => Float64Array.from({ length: FLOCK }, f);
    this.own = each((_, i) => (i * 0.618034 + 0.13) % 1); this.wing = each(() => r() * TAU); this.rate = each(() => 4 + 5 * r()); this.sings = each((_, i) => (i * 0.381966 + 0.5) % 1 * 0.84 + 0.04);
    this.kick = each(() => r() * 2 - 1); this.fear = each(() => 0); this.nerves = each(() => 0); this.delay = each(() => 0); this.speed = each(() => 0); this.shown = each(() => 0); this.here = each(() => 1); this.leaving = new Uint8Array(FLOCK);
    this.head = each(() => 2); this.gl = each(() => 0); this.gr = each(() => 0); this.dark = each(() => 0); this.voice = each(() => 0);
    this.up = 0.2; this.back = 0; this.backLow = 0; this.backHigh = 0; this.clock = 0; this.steps = 0; this.alarm = 0; this.hawk = new Float32Array([2.2, 1.4, 0]); this.first = true; this.loud = 0; this.waves = [];
  }

  neighbours () {
    const { p, near } = this, far = new Float32Array(NEAREST);
    for (let i = 0; i < FLOCK; ++i) {
      far.fill(1e9);
      for (let j = 0; j < FLOCK; ++j) {
        if (i === j) continue;
        const x = p[3 * i] - p[3 * j], y = p[3 * i + 1] - p[3 * j + 1], z = p[3 * i + 2] - p[3 * j + 2], q = x * x + y * y + z * z;
        if (q >= far[NEAREST - 1]) continue;
        let k = NEAREST - 1; while (k > 0 && far[k - 1] > q) { far[k] = far[k - 1]; near[i * NEAREST + k] = near[i * NEAREST + k - 1]; --k; }
        far[k] = q; near[i * NEAREST + k] = j;
      }
    }
  }

  /** One moment of flying: stay with the neighbours, go their way, don't touch, don't leave the roost. */
  fly (dt, wind, startle) {
    const { p, v, near, fear, flee, hawk } = this;
    if (this.steps++ % 10 === 0) this.neighbours();
    this.clock += dt * wind;
    const t = this.clock, home = [0.42 * Math.sin(t * 0.31), 0.24 * Math.sin(t * 0.47 + 1), 0.45 * Math.sin(t * 0.23 + 2)];
    const hunted = this.want.hold;
    let cx = 0, cy = 0, cz = 0; for (let i = 0; i < FLOCK; ++i) { cx += p[3 * i]; cy += p[3 * i + 1]; cz += p[3 * i + 2]; } cx /= FLOCK; cy /= FLOCK; cz /= FLOCK; this.middle = cx;
    if (hunted) { const s = this.steps * dt * 5, k = 1 - Math.exp(-dt * 5); hawk[0] += (cx + 0.75 * Math.sin(s) - hawk[0]) * k; hawk[1] += (cy + 0.45 * Math.sin(s * 1.3 + 1) - hawk[1]) * k; hawk[2] += (cz + 0.7 * Math.cos(s) - hawk[2]) * k; }
    else { const k = 1 - Math.exp(-dt * 1.3); hawk[0] += (2.4 - hawk[0]) * k; hawk[1] += (1.5 - hawk[1]) * k; }

    for (let i = 0; i < FLOCK; ++i) {
      const a = 3 * i; let mx = 0, my = 0, mz = 0, ux = 0, uy = 0, uz = 0, sx = 0, sy = 0, sz = 0;
      for (let k = 0; k < NEAREST; ++k) {
        const b = 3 * near[i * NEAREST + k], x = p[b] - p[a], y = p[b + 1] - p[a + 1], z = p[b + 2] - p[a + 2];
        mx += x; my += y; mz += z; ux += v[b]; uy += v[b + 1]; uz += v[b + 2];
        const q = x * x + y * y + z * z + 1e-4, s = q < 0.05 ? (0.05 - q) / q * 0.05 : 0; sx -= x * s; sy -= y * s; sz -= z * s;
      }
      const f = fear[i], calm = 1 - 0.8 * f;
      let ax = mx * 0.42 * calm + (ux / NEAREST - v[a]) * 2.6 * calm + sx * 16 + (home[0] - p[a]) * 0.7;
      let ay = my * 0.42 * calm + (uy / NEAREST - v[a + 1]) * 2.6 * calm + sy * 16 + (home[1] - p[a + 1]) * 1.7;
      let az = mz * 0.42 * calm + (uz / NEAREST - v[a + 2]) * 2.6 * calm + sz * 16 + (home[2] - p[a + 2]) * 0.7;
      ax += flee[a] * f * 9; ay += flee[a + 1] * f * 7; az += flee[a + 2] * f * 9;
      if (hunted) {
        const x = p[a] - hawk[0], y = p[a + 1] - hawk[1], z = p[a + 2] - hawk[2], q = Math.sqrt(x * x + y * y + z * z) + 0.05;
        if (q < 0.75) { fear[i] = Math.max(f, 1 - q * 0.55); flee[a] = x / q; flee[a + 1] = y / q; flee[a + 2] = z / q; if (this.random() < dt * 5) this.kick[i] = this.random() * 2 - 1; }
      }
      const h = dt * wind * (1 + 1.6 * f);
      v[a] += ax * h; v[a + 1] += ay * h; v[a + 2] += az * h;
      const s = Math.sqrt(v[a] ** 2 + v[a + 1] ** 2 + v[a + 2] ** 2) + 1e-6, go = 0.62 * (1 + 1.7 * f), k = 1 + (go / s - 1) * Math.min(1, h * 3);
      v[a] *= k; v[a + 1] *= k; v[a + 2] *= k; p[a] += v[a] * h; p[a + 1] += v[a + 1] * h; p[a + 2] += v[a + 2] * h;
      this.nerves[i] = Math.max(this.nerves[i] * Math.exp(-dt / 1.1), fear[i]); fear[i] *= Math.exp(-dt / 0.38);
    }
    // an alarm runs through the flock from one side to the other
    for (const w of this.waves) {
      w.r += dt * 9;
      for (let i = 0; i < FLOCK; ++i) {
        const a = 3 * i, x = p[a] - w.x, y = p[a + 1] - w.y, z = p[a + 2] - w.z, q = Math.sqrt(x * x + y * y + z * z);
        if (q < w.r && ! w.told[i]) { w.told[i] = 1; fear[i] = Math.max(fear[i], w.v); flee[a] = x / q; flee[a + 1] = y / q; flee[a + 2] = z / q; this.kick[i] = this.random() * 2 - 1; }
      }
    }
    if (this.waves.length && this.waves[0].r > 5) this.waves.shift();
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 64) this.block(input, left, right, from, Math.min(n, from + 64)); }

  block (input, left, right, from, to) {
    const { sr, want, now, ear, line, high, size, own, fear, delay, speed, shown, here, leaving, head, gl, gr, dark, voice, p } = this, mask = size - 1, count = to - from, dt = count / sr;
    const ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of Murmuration.smooth) now[k] += (want[k] - now[k]) * ease;
    const wind = 0.12 * 32 ** now.wind; this.fly(dt, wind, now.startle);

    const birds = 1 + 47 * now.birds ** 1.7, away = 0.9 * now.distance ** 1.6, room = 0.0025 * 480 ** now.scatter, flutter = now.flutter;
    const vibrato = (2 ** (1.3 * flutter * flutter / 12) - 1) / TAU, roam = 0.2 + 0.5 * flutter;
    const same = Math.exp(-room / 0.006), even = 1 / Math.sqrt(birds + birds * (birds - 1) * same);
    const calls = clamp(now.song * 1.02, 0, 1), panic = want.hold ? Math.max(now.startle, 0.75) : now.startle;
    const D1 = this.d1 ??= new Float64Array(FLOCK), L1 = this.l1 ??= new Float64Array(FLOCK), R1 = this.r1 ??= new Float64Array(FLOCK);
    const list = this.list ??= new Int16Array(FLOCK); let m = 0;
    for (let i = 0; i < FLOCK; ++i) {
      const x = p[3 * i], y = p[3 * i + 1], z = p[3 * i + 2], u = clamp(0.5 + 0.42 * z, 0, 1), place = own[i] * (1 - roam) + u * roam;
      const f = fear[i] * panic; this.nerves[i] = Math.max(this.nerves[i], fear[i]); const target = away + room * place + 0.0015 + f * 0.33 * Math.max(0, this.kick[i] + 0.25);
      const n = this.nerves[i] * panic, cap = Math.min(24, 0.12 + 5 * flutter * flutter + 14 * f + 9 * n), down = 1 - 2 ** (-cap / 12), up = 2 ** (cap / 12) - 1;
      if (this.first) delay[i] = target;
      // a bird that's far from where it should be goes silent, and turns up there: a turned knob doesn't sweep for half a minute
      const gap = target - delay[i]; if (! leaving[i] && f < 0.02 && n < 0.12 && Math.abs(gap) > 0.03 + 0.3 * room) leaving[i] = 1;
      if (leaving[i]) { here[i] -= dt / 0.03; if (here[i] <= 0) { here[i] = 0; leaving[i] = 0; delay[i] = target; speed[i] = 0; } } else here[i] = Math.min(1, here[i] + dt / 0.03);
      speed[i] += (clamp(gap * (3 + 9 * f + 5 * n), -up, down) - speed[i]) * (1 - Math.exp(-dt / 0.028));
      delay[i] = Math.max(0.0012, delay[i] + speed[i] * dt);
      this.wing[i] += TAU * this.rate[i] * (1 + 1.2 * f) * dt; if (this.wing[i] > TAU) this.wing[i] -= TAU;
      D1[i] = Math.max(2.5, (delay[i] + vibrato / this.rate[i] * (1 + Math.sin(this.wing[i]))) * sr);

      const shows = clamp(birds - i, 0, 1); shown[i] += (shows - shown[i]) * (1 - Math.exp(-dt / 0.05));
      const g = shown[i] * here[i] * even * (1.12 - 0.5 * u), pan = birds < 1.5 ? 0.35 * x : clamp((x - 0.92 * this.middle) * 1.25, -1, 1), a = (pan + 1) * Math.PI / 4;
      L1[i] = g * Math.cos(a) * 1.414; R1[i] = g * Math.sin(a) * 1.414;
      if (this.first) { head[i] = D1[i]; gl[i] = L1[i]; gr[i] = R1[i]; }
      if (shown[i] > 0.001) { list[m++] = i; D1[i] = (D1[i] - head[i]) / count; L1[i] = (L1[i] - gl[i]) / count; R1[i] = (R1[i] - gr[i]) / count; } else { head[i] = D1[i]; gl[i] = gr[i] = 0; }
      if (here[i] === 0) { head[i] = delay[i] * sr + 2.5; D1[i] = 0; }
      voice[i] += (clamp((calls - this.sings[i]) * 8, 0, 1) - voice[i]) * ease;
      this.tone ??= new Float64Array(FLOCK); this.tone[i] = pole(9500 * 0.27 ** u, sr);
    }
    this.first = false;
    const tone = this.tone, leaders = Math.min(4, Math.max(1, birds)), span = 0.05 * sr, returns = now.back ** 0.8 * 1.02, bright = pole(4200, sr), deep = pole(95, sr);
    let square = 0;

    for (let i = from; i < to; ++i) {
      const x = input ? input[i] : 0, w = this.write;
      ear.hear(x);
      if (ear.force > 0) {
        this.struckAt = ear.force;
        const a = this.random() * TAU, v = clamp(0.25 + ear.force * 1.1, 0, 1) * Math.min(1, now.startle * 2);
        if (now.startle > 0.01) this.waves.push({ x: 1.3 * Math.cos(a), y: -0.5, z: 1.3 * Math.sin(a), r: 0, v, told: new Uint8Array(FLOCK) });
      }
      line[w] = x + this.back;
      let q = this.up - 1 / span; if (q < 0) q += 1; this.up = q;                      // the ones that sing: an octave up
      const q2 = q < 0.5 ? q + 0.5 : q - 0.5, h = Math.sin(Math.PI * q) ** 2;
      high[w] = calls > 0 ? read(line, mask, w, q * span + 2) * h + read(line, mask, w, q2 * span + 2) * (1 - h) : 0;

      let l = 0, r = 0, lead = 0;
      for (let k = 0; k < m; ++k) {
        const b = list[k], D = head[b] += D1[b], sing = voice[b];
        let s = sing < 1 ? read(line, mask, w, D) : 0;
        if (sing > 0) s += (read(high, mask, w, D) * 1.15 - s) * sing;
        s = dark[b] += (s - dark[b]) * tone[b];
        if (b < 4) lead += s * shown[b] * here[b];
        l += s * (gl[b] += L1[b]); r += s * (gr[b] += R1[b]);
      }
      lead = lead / leaders * (1 + 0.35 * (leaders - 1) / 3);
      this.backLow += (lead - this.backLow) * bright; this.backHigh += (this.backLow - this.backHigh) * deep;
      const f = (this.backLow - this.backHigh) * returns; this.back = f / (1 + Math.abs(f) * 0.9) ;
      this.write = (w + 1) & mask; left[i] = l; right[i] = r; square += l * l + r * r;
    }
    this.loud += (Math.sqrt(square / count / 2) - this.loud) * 0.02;
  }

  look () {
    const out = { p: this.p.slice(), v: this.v.slice(), shown: Array.from(this.shown), fear: Array.from(this.fear), sing: Array.from(this.voice), hawk: Array.from(this.hawk), hunted: this.want.hold, loud: this.loud, hit: this.struckAt || 0 };
    this.struckAt = 0; return out;
  }
}
Murmuration.defaults = { birds: 0.6, distance: 0, scatter: 0.4, wind: 0.45, flutter: 0.2, startle: 0, song: 0, back: 0, hold: false };
Murmuration.smooth = ['birds', 'distance', 'scatter', 'wind', 'flutter', 'startle', 'song', 'back'];

/* ------------------------------------------------------------- Twelve Clocks */

const CLOCKS = 12, CLOCK_LOW = 119, CLOCK_HIGH = 4120, GENTLE = 4;

/** A row of second-order filters that are run one after another. */
class Chain {
  constructor () { this.c = []; this.z = null; }
  add (kind, hz, q, sr) {
    const w = TAU * hz / sr, cos = Math.cos(w), k = Math.sin(w) / (2 * q), a0 = 1 + k, a1 = -2 * cos / a0, a2 = (1 - k) / a0;
    if (kind === 'low') this.c.push((1 - cos) / 2 / a0, (1 - cos) / a0, (1 - cos) / 2 / a0, a1, a2);
    else if (kind === 'high') this.c.push((1 + cos) / 2 / a0, -(1 + cos) / a0, (1 + cos) / 2 / a0, a1, a2);
    else this.c.push(a2, a1, 1, a1, a2);                        // all: only turns the phase
    return this;
  }
  done () { this.c = Float64Array.from(this.c); this.n = this.c.length / 5; this.z = new Float64Array(2 * this.n); return this; }
  run (x) {
    const { c, z, n } = this;
    for (let i = 0, j = 0, k = 0; i < n; ++i, j += 5, k += 2) { const y = c[j] * x + z[k]; z[k] = c[j + 1] * x - c[j + 3] * y + z[k + 1]; z[k + 1] = c[j + 2] * x - c[j + 4] * y; x = y; }
    return x;
  }
}

class TwelveClocks {
  constructor (sr) {
    this.sr = sr; this.ear = new Ear(sr); this.random = random(31);
    this.want = { ...TwelveClocks.defaults }; this.now = { ...TwelveClocks.defaults };
    const ratio = (CLOCK_HIGH / CLOCK_LOW) ** (1 / (CLOCKS - 1)), make = f => Float64Array.from({ length: CLOCKS }, f), steep = [0.541196, 1.306563], gentle = [Math.SQRT1_2];
    this.hz = make((_, i) => CLOCK_LOW * ratio ** i);
    // Eleven crossovers (Linkwitz-Riley) of 48 dB an octave, the four lowest of 24: steep ones there would hold low notes back. Each one leaves its two sides in phase, and the slices below it are
    // turned by the same amount, so with every gate open the slices add up to a flat response again.
    const cuts = Array.from({ length: CLOCKS - 1 }, (_, i) => this.hz[i] * Math.sqrt(ratio)), row = (kind, times) => cuts.map((hz, i) => { const c = new Chain(); for (let t = 0; t < times; ++t) for (const q of i < GENTLE ? gentle : steep) c.add(kind, hz, q, sr); return c.done(); });
    this.lows = row('low', 2); this.highs = row('high', 2);
    this.turnL = row('all', 1); this.turnR = row('all', 1); this.turnDry = row('all', 1); this.dry = new Float32Array(128); this.at = 0;
    this.env = make(() => 0); this.gate = make(() => 1); this.goal = make(() => 1); this.gl = make(() => 1); this.gr = make(() => 1);
    this.phase = make(() => 0); this.owed = make(() => 0); this.level = 0; this.tick = make(() => 0); this.even = make(() => 1);
    this.size = 1 << Math.ceil(Math.log2(sr * 2)); this.past = new Float32Array(this.size); this.write = 0; this.frozen = 0; this.grains = [0, 1, 2, 3].map(i => ({ at: 0, age: i / 4, on: false })); this.order = 0;
  }

  /** How open a clock's gate is. swing: 0 once a turn, at the tick. strike: 1 hits and dies away, -1 swells and is cut off, 0 swings. */
  static shape (phase, strike) {
    const p = phase / TAU, s = Math.abs(strike), soft = 0.5 + 0.5 * Math.cos(phase);
    if (s < 0.001) return soft * 1.633;
    const k = 1.5 + 6 * s, hard = Math.exp(-k * (strike > 0 ? p : 1 - p)) * Math.min(2.2, Math.sqrt(2 * k / (1 - Math.exp(-2 * k))));
    const t = Math.min(1, s * 2.5); return soft * 1.633 * (1 - t) + hard * t;
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 16) this.block(input, left, right, from, Math.min(n, from + 16)); }

  block (input, left, right, from, to) {
    const { sr, want, now, ear, phase, owed, gate, goal, gl, gr, lows, highs, turnL, turnR, turnDry, env, even, past, grains } = this, count = to - from, mask = this.size - 1;
    const ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of TwelveClocks.smooth) now[k] += (want[k] - now[k]) * ease;

    // Swinging. Each clock is a little faster than the one before, so that after Meet seconds they've all come round together.
    // They hang from one beam: Pull is how much of each swing the beam passes on (Kuramoto's equation).
    const speed = 0.15 * 400 ** now.speed, meet = 2 * 45 ** now.meet, pull = now.pull * 80 / meet, dt = count / sr;
    let re = 0, im = 0; for (let i = 0; i < CLOCKS; ++i) { re += Math.cos(phase[i]); im += Math.sin(phase[i]); } re /= CLOCKS; im /= CLOCKS; this.order = Math.hypot(re, im);
    const catchUp = 1 - Math.exp(-count / (0.0035 * sr));
    for (let i = 0; i < CLOCKS; ++i) {
      const step = owed[i] * catchUp; owed[i] -= step;
      let p = phase[i] + (TAU * (speed + i / meet) + pull * (im * Math.cos(phase[i]) - re * Math.sin(phase[i]))) * dt + step;
      if (p >= TAU) { p -= TAU * Math.floor(p / TAU); this.tick[i] = 1; } else if (p < 0) p += TAU;
      phase[i] = p;
      goal[i] = 1 - now.depth + now.depth * TwelveClocks.shape(p, now.strike);
      const side = now.spread * Math.min(1, 0.2 + 0.2 * i) * ((i % 2 ? 0.72 : -0.72) + 0.28 * Math.sin(p)), a = (side + 1) * Math.PI / 4;
      gl[i] = Math.cos(a) * 1.414; gr[i] = Math.sin(a) * 1.414;
      const wants = clamp((0.34 * this.level + 1e-5) / (env[i] + 0.035 * this.level + 1e-5), 0.45, 7);
      even[i] = blend(1, wants ** 0.62, now.depth);
    }
    this.frozen += ((want.hold ? 1 : 0) - this.frozen) * (1 - Math.exp(-count / (0.02 * sr))); if (this.frozen < 0.0005 && ! want.hold) this.frozen = 0;
    const frozen = this.frozen, quick = pole(110, sr), rise = glide(0.006, sr), fall = glide(0.3, sr), grain = 0.42 * sr;

    for (let n = from; n < to; ++n) {
      const x = input ? input[n] : 0;
      ear.hear(x);
      if (ear.struck && now.knock > 0.01) for (let i = 0; i < CLOCKS; ++i) owed[i] = (phase[i] > Math.PI ? TAU - phase[i] : -phase[i]) * now.knock;   // a strum knocks them all back to the top
      let y = x;
      if (! want.hold) { past[this.write] = x; this.write = (this.write + 1) & mask; }
      if (frozen > 0) {                                         // time stands still: the last chord, over and over in long overlapping breaths
        let s = 0;
        for (const g of grains) {
          g.age += 1 / grain; if (g.age >= 1) { g.age -= 1; g.on = false; }
          if (! g.on) { g.on = true; g.at = this.write - Math.round(sr * (0.45 + 0.4 * this.random())) + this.size; }
          const h = Math.sin(Math.PI * g.age); s += past[Math.floor(g.at + g.age * grain) & mask] * h * h;
        }
        y = x * (1 - frozen) + s * 0.82 * frozen;
      }
      const size = Math.abs(y); this.level += (size - this.level) * (size > this.level ? rise : fall);
      let l = 0, r = 0, d = 0, rest = y;
      for (let i = 0; i < CLOCKS; ++i) {
        let band = rest; if (i < CLOCKS - 1) { band = lows[i].run(rest); rest = highs[i].run(rest); }
        const a = Math.abs(band); env[i] += (a - env[i]) * (a > env[i] ? rise : fall);
        gate[i] += (goal[i] - gate[i]) * quick;
        const s = band * gate[i] * even[i];
        if (i > 0 && i < CLOCKS - 1) { l = turnL[i].run(l); r = turnR[i].run(r); d = turnDry[i].run(d); }
        l += s * gl[i]; r += s * gr[i]; d += band;
      }
      l += x * frozen; r += x * frozen; this.dry[n & 127] = d * (1 - frozen) + x * frozen;
      left[n] = l; right[n] = r;
    }
  }

  look () {
    const tick = Array.from(this.tick); this.tick.fill(0);
    return { phase: Array.from(this.phase), gate: Array.from(this.gate), env: Array.from(this.env), tick, order: this.order, frozen: this.frozen, level: this.level };
  }
}
TwelveClocks.defaults = { speed: 0.45, meet: 0.5, depth: 1, strike: 0, pull: 0, knock: 0, spread: 0.7, hold: false };
TwelveClocks.smooth = ['speed', 'meet', 'depth', 'strike', 'pull', 'knock', 'spread'];

/* ----------------------------------------------------------------- All Clear */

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

class Band {                                                    // a resonance
  constructor (hz, q, sr) { const g = Math.tan(Math.PI * hz / sr), k = 1 / q; this.k = k; this.a1 = 1 / (1 + g * (g + k)); this.a2 = g * this.a1; this.a3 = g * this.a2; this.x = 0; this.y = 0; }
  run (v0) { const v3 = v0 - this.y, v1 = this.a1 * this.x + this.a2 * v3, v2 = this.y + this.a2 * this.x + this.a3 * v3; this.x = 2 * v1 - this.x; this.y = 2 * v2 - this.y; return v1 * this.k; }
}

const SIRENS = 6;
const TOWN = [                                                  // weight, delay before it's switched on, tuning in cents, side, how far away
  { weight: 1, late: 0, cents: 0, side: 0, far: 0 }, { weight: 1.7, late: 0.22, cents: 8, side: -0.75, far: 0.45 }, { weight: 0.75, late: 0.41, cents: -11, side: 0.8, far: 0.6 },
  { weight: 2.4, late: 0.13, cents: 15, side: 0.4, far: 0.8 }, { weight: 1.3, late: 0.63, cents: -18, side: -0.4, far: 0.95 }, { weight: 3.2, late: 0.35, cents: 5, side: 0.95, far: 1 },
];
const ROWS = [0, 6 / 5, 5 / 4, 4 / 3, 3 / 2, 2];                // the second row of holes: none, or an interval above the first

class AllClear {
  constructor (sr) {
    this.sr = sr; this.want = { ...AllClear.defaults }; this.now = { ...AllClear.defaults }; this.note = new NoteEar(sr); this.random = random(41);
    this.units = TOWN.map((t, i) => ({ ...t, hz: 0, was: 0, a: 0.37 * i % 1, b: 0.71 * i % 1, on: 0, shown: 0, angle: i * 1.9, low: 0, low2: 0, wind: 1, windTo: 1, gl: 0, gr: 0, amp: 0 }));
    this.env = 0; this.top = 0; this.open = false; this.blow = 0; this.row = 0; this.rowTo = 6 / 5; this.past = new Float32Array(512); this.pastAt = 0; this.since = 0; this.wanted = 0;
    this.horns = [0, 1].map(() => [new Band(470, 1.5, sr), new Band(1230, 2, sr), new Band(2700, 1.8, sr)]); this.sub = [0, 0]; this.flow = [0, 0];
    this.size = 1 << Math.ceil(Math.log2(sr * 1.2)); this.echoL = new Float32Array(this.size); this.echoR = new Float32Array(this.size); this.write = 0; this.el = 0; this.er = 0; this.breathing = 0;
  }

  process (input, left, right, n) { for (let from = 0; from < n; from += 32) this.block(input, left, right, from, Math.min(n, from + 32)); }

  block (input, left, right, from, to) {
    const { sr, want, now, note, units } = this, count = to - from, dt = count / sr, mask = this.size - 1, ease = 1 - Math.exp(-count / (0.03 * sr));
    for (const k of AllClear.smooth) now[k] += (want[k] - now[k]) * ease;
    const top = this.top; this.top = 0;                         // of the step before
    this.env += (top - this.env) * (1 - Math.exp(-dt / (top > this.env ? 0.004 : 0.16)));
    if (this.env > 0.022) this.open = true; else if (this.env < 0.009) this.open = false;

    // the switch: is the power on, and which note does the motor want?
    const crank = want.hold, power = (this.open && note.hz > 0) || crank, weight = 0.012 * 300 ** now.weight;
    this.since += dt; while (this.since >= 0.7 / 512) { this.since -= 0.7 / 512; this.pastAt = (this.pastAt + 1) & 511; this.past[this.pastAt] = this.wanted; }
    this.wanted = this.past[this.pastAt] = power ? (crank ? -1 : note.hz) : 0;                // 0.7 s of notes, for the sirens that react late
    const blowTo = power ? (crank ? 0.8 : 0.3 + 0.7 * Math.min(1, this.env * 2.6)) : 0;
    this.blow += (blowTo - this.blow) * (1 - Math.exp(-dt / (blowTo > this.blow ? 0.012 + 0.05 * now.weight : 0.09 + 1.3 * now.weight)));

    const ratio = ROWS[want.row]; if (ratio !== this.rowTo) { this.row -= dt / 0.02; if (this.row <= 0) { this.row = 0; this.rowTo = ratio; } } else this.row = Math.min(1, this.row + dt / 0.02);
    const second = ratio === 0 && this.rowTo === 0 ? 0 : this.row, step2 = this.rowTo || 1;
    const turn = now.turn * now.turn * 9, turning = Math.min(1, now.turn * 7), many = 1 + 5 * now.town, near = now.distance;
    const sharp = 1.25 + 5 * now.grit, drive = 1 + 9 * now.grit * now.grit, calm = 1 / Math.tanh(0.62 * drive) * 0.62, breath = now.breath;
    let power2 = 0;
    for (let k = 0; k < SIRENS; ++k) {
      const u = units[k], shows = clamp(many - k, 0, 1); u.shown += (shows - u.shown) * ease; power2 += u.shown * u.shown;
      const spread = Math.min(1, now.town * 3), old = this.past[(this.pastAt - Math.round(u.late * spread * (0.25 + 0.75 * now.weight) / 0.7 * 511)) & 511];
      const heavy = weight * blend(1, u.weight, spread), wants = old < 0 ? 1150 * (1 + 0.09 * Math.sin(k * 2.4)) : old * 2 ** (want.octave + u.cents * spread / 1200);
      if (old !== 0) { u.goal = wants; u.hz += (wants - u.hz) * (1 - Math.exp(-dt / (old < 0 ? Math.max(0.7, heavy * 0.6) : heavy))); u.on += (1 - u.on) * (1 - Math.exp(-dt / 0.03)); }
      else { u.hz *= Math.exp(-dt / (0.25 + heavy * 1.6)); u.on *= Math.exp(-dt / (0.1 + heavy * 1.1)); }      // the power's off: it coasts down
      if (u.hz < 0.01) u.hz = 0;
      if (this.random() < dt * 0.9) u.windTo = this.random(); u.wind += (u.windTo - u.wind) * (1 - Math.exp(-dt / 0.6));
      u.angle += TAU * turn * (1 + 0.13 * Math.sin(k * 3.1)) * dt; if (u.angle > TAU) u.angle -= TAU;
      const facing = (0.5 + 0.5 * Math.cos(u.angle)) ** 1.6, beam = blend(1, 0.12 + 1.5 * facing, turning), away = near * (0.45 + 0.55 * u.far * spread);
      const spun = u.goal > 0 ? Math.min(1, u.hz / u.goal) : 0, amp = u.shown * u.on * spun * spun * this.blow * beam * Math.sqrt(420 / Math.max(420, u.hz)) * (1 - 0.55 * away * (1 - u.wind)) * blend(1, 1 - 0.5 * u.far, spread);
      const pan = clamp(u.side * spread + 0.75 * Math.sin(u.angle) * turning, -1, 1), a = (pan + 1) * Math.PI / 4;
      u.l1 = (amp * Math.cos(a) * 1.414 - u.gl) / count; u.r1 = (amp * Math.sin(a) * 1.414 - u.gr) / count; u.tone = pole(8500 * 0.075 ** away, sr);
      u.s1 = (u.hz / sr - u.was) / count; u.amp = amp; u.facing = facing;
    }
    const even = 1 / Math.sqrt(Math.max(1, power2)), send = near * 0.62, back = 0.42 * near, dull = pole(2300 - 1100 * near, sr), deep = pole(70, sr), change = pole(650, sr);

    for (let i = from; i < to; ++i) {
      const x = input ? input[i] : 0; let l = 0, r = 0;
      note.push(x); this.top = Math.max(this.top, Math.abs(x));
      for (let k = 0; k < SIRENS; ++k) {
        const u = units[k]; if (u.shown < 0.001) { u.was += u.s1; u.gl += u.l1; u.gr += u.r1; continue; }
        const step = u.was += u.s1; u.a += step; if (u.a >= 1) u.a -= 1; u.b += step * step2; if (u.b >= 1) u.b -= 1;
        // how far the holes line up: a rounded trapezoid, not a perfect wave
        let p = clamp(sharp * (4 * Math.abs(u.a - 0.5) - 1.3), -1, 1), q = clamp(sharp * (4 * Math.abs(u.b - 0.5) - 1.3), -1, 1); p *= 1.5 - 0.5 * p * p; q *= (1.5 - 0.5 * q * q) * second;
        const air = 0.2 * (p + 0.85 * q + 0.3 * now.grit * p * q), blown = x * (0.2 + 1.15 * (p + 0.7 * q));
        let s = air * (1 - breath) + blown * breath * 0.95;
        if (now.grit > 0.004) s = Math.tanh(s * drive * 3.1) * calm * 0.33;
        u.low += (s - u.low) * u.tone; u.low2 += (u.low - u.low2) * u.tone;
        l += u.low2 * (u.gl += u.l1); r += u.low2 * (u.gr += u.r1);
      }
      l *= even; r *= even;
      this.flow[0] += (l - this.flow[0]) * change; this.flow[1] += (r - this.flow[1]) * change; l = 0.45 * l + 1.5 * (l - this.flow[0]); r = 0.45 * r + 1.5 * (r - this.flow[1]);     // sound is the change in the flow
      const [hl, hr] = this.horns; l = 0.5 * l + 0.8 * hl[0].run(l) + 0.95 * hl[1].run(l) + 0.6 * hl[2].run(l); r = 0.5 * r + 0.8 * hr[0].run(r) + 0.95 * hr[1].run(r) + 0.6 * hr[2].run(r);
      this.sub[0] += (l - this.sub[0]) * deep; this.sub[1] += (r - this.sub[1]) * deep; l -= this.sub[0]; r -= this.sub[1];

      // and off the walls of the town
      const w = this.write, L = this.echoL, R = this.echoR, tap = (b, s) => b[(w - Math.round(s * sr)) & mask];
      const el = tap(L, 0.137) * 0.7 + tap(R, 0.241) * 0.55 + tap(L, 0.419) * 0.5 + tap(R, 0.663) * 0.36, er = tap(R, 0.163) * 0.7 + tap(L, 0.283) * 0.55 + tap(R, 0.367) * 0.5 + tap(L, 0.727) * 0.36;
      this.el += (el - this.el) * dull; this.er += (er - this.er) * dull;
      L[w] = l * send + this.er * back; R[w] = r * send + this.el * back; this.write = (w + 1) & mask;
      left[i] = l * (1 - 0.35 * near) + this.el; right[i] = r * (1 - 0.35 * near) + this.er;
    }
  }

  look () { return { hz: this.units.map(u => u.hz), amp: this.units.map(u => u.amp), goal: this.units.map(u => u.goal || 0), angle: this.units.map(u => u.angle), facing: this.units.map(u => u.facing || 0), shown: this.units.map(u => u.shown), note: this.open ? this.note.hz : 0, crank: this.want.hold }; }
}
AllClear.defaults = { weight: 0.4, row: 1, octave: 0, town: 0, breath: 0.35, distance: 0.15, turn: 0, grit: 0.1, hold: false };
AllClear.smooth = ['weight', 'town', 'breath', 'distance', 'turn', 'grit'];

/* ---------------------------------------------------------------------- Rig */

const KINDS = { ice: ThinIce, flock: Murmuration, clocks: TwelveClocks, siren: AllClear };

/** One pedal at a time. Mix is all dry on the left, all effect on the right, and both in full in the middle. */
class Rig {
  constructor (sr) { this.sr = sr; this.kind = 'ice'; this.next = null; this.e = new ThinIce(sr); this.want = { on: true, mix: 0.5, volume: 0 }; this.on = 1; this.mix = 0.5; this.volume = 1; this.gap = 1; this.l = new Float32Array(128); this.r = new Float32Array(128); }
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
      this.e.process(x, l, r, m); const plain = this.e.dry || x;
      const volume = 10 ** (this.want.volume / 20), slow = glide(0.02, sr), quick = glide(0.006, sr);
      for (let i = 0; i < m; ++i) {
        this.mix += (this.want.mix - this.mix) * slow; this.volume += (volume - this.volume) * slow; this.on += ((this.want.on ? 1 : 0) - this.on) * quick; this.gap += ((this.next ? 0 : 1) - this.gap) * quick;
        const v = x ? x[i] : 0, dry = Math.min(1, 2 - 2 * this.mix), wet = Math.min(1, 2 * this.mix) * this.gap, on = this.on * this.volume, off = 1 - this.on;
        const w = (plain ? plain[i] : 0) * dry; left[from + i] = v * off + (w + l[i] * wet) * on; right[from + i] = v * off + (w + r[i] * wet) * on;
      }
      if (this.next && this.gap < 0.01) { this.kind = this.next.kind; this.e = this.next.e; this.next = null; }
    }
  }
  look () { return { pedal: this.kind, ...this.e.look() }; }
}

Object.assign(globalThis, { Rig, PedalKinds: KINDS, ClockHz: new TwelveClocks(44100).hz });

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
