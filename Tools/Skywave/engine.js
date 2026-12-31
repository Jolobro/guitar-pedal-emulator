// Skywave's engine as it was on the listening page where the user picked its sounds, with two later changes: Bend's shorter
// delay, and no noise in Static (the pedal has a knob of its own for that, which this one doesn't know).
// Source/Pedals/Skywave.h is the same thing in C++; reference.js makes the numbers that its tests hold it to.
//
// The real part: four phase-shift stages, each steered by a photocell, with one light bulb in the middle. Capacitors,
// gains and resistances were measured on an original unit by Darabundit, Wedelich and Bischoff ("Digital grey box model
// of the Uni-Vibe effects pedal", DAFx 2019, table 1). The bulb and the way the cells lag behind it are a model of mine,
// fitted to that paper's figure 8.
{
const TAU = Math.PI * 2;
const clamp = (x, lo, hi) => x < lo ? lo : x > hi ? hi : x;

// c: the stage's capacitor. a, b: gains of its two legs. lo, dark: the cell's resistance in full light and in the dark.
// k: how fast that resistance climbs back once the light goes, in ohms per second.
const CELLS = [
  { c: 15e-9,   a: 1.01, b: 1.11, lo: 11060, dark: 2.96e6, k: 10.0e6 },
  { c: 220e-9,  a: 0.98, b: 1.09, lo:  5960, dark: 2.75e6, k:  5.1e6 },
  { c: 470e-12, a: 0.97, b: 1.10, lo:  6680, dark: 3.52e6, k:  7.1e6 },
  { c: 4.7e-9,  a: 0.95, b: 1.09, lo:  5400, dark: 4.41e6, k:  5.35e6 },
];
const C_BLOCK = 1.8e-6, R_SERIES = 4700;
const BULB = { rest: 0.422, swing: 0.545, lag: 0.0245, power: 4.3 };
const TOP_SPEED = 7.6;                       // Hz: as fast as the original goes

for (const s of CELLS) {
  const share = s.c / (s.c + C_BLOCK);
  s.low = s.a * (1 - share) - s.b * share;   // gain far below the stage's corner
  s.high = s.b;                              // and far above it, where it's upside down
  s.ce = s.c * C_BLOCK / (s.c + C_BLOCK);
}

const MORSE = { A: '.-', B: '-...', C: '-.-.', D: '-..', E: '.', F: '..-.', G: '--.', H: '....', I: '..', J: '.---',
  K: '-.-', L: '.-..', M: '--', N: '-.', O: '---', P: '.--.', Q: '--.-', R: '.-.', S: '...', T: '-', U: '..-',
  V: '...-', W: '.--', X: '-..-', Y: '-.--', Z: '--..', 0: '-----', 1: '.----', 2: '..---', 3: '...--', 4: '....-',
  5: '.....', 6: '-....', 7: '--...', 8: '---..', 9: '----.' };

/** A message as a row of ones (light) and zeros (dark), each one dot long. */
function morse (text) {
  const row = [];
  for (const word of String(text).toUpperCase().split(/\s+/)) {
    let any = false;
    for (const letter of word) {
      const code = MORSE[letter];
      if (! code) continue;
      any = true;
      for (const mark of code) { row.push(1); if (mark === '-') row.push(1, 1); row.push(0); }
      row.push(0, 0);
    }
    if (any) row.push(0, 0, 0, 0);
  }
  return row.length ? row : [1, 0];
}

function random (seed) {                     // the same "random" bulb every time, so that checks repeat
  return () => {
    seed = (seed + 0x6D2B79F5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

/** One bulb and the four cells around it. */
class Bulb {
  constructor (sr) {
    this.sr = sr;
    this.heat = BULB.rest;
    this.g = CELLS.map(() => 1 / 300000);
    this.position = 0.4;                     // 0 in the dark, 1 in full light, even steps to the ear
  }
  /** volts: what drives the bulb. hurry: above 1 for speeds no real bulb could follow. */
  step (volts, hurry) {
    const dt = hurry / this.sr;
    this.heat += (clamp(volts, 0, 1) - this.heat) * Math.min(1, dt / BULB.lag);
    const light = Math.pow(this.heat, BULB.power);
    for (let i = 0; i < 4; ++i) {
      const s = CELLS[i], wants = light / s.lo + 1 / s.dark;
      this.g[i] = (this.g[i] + dt * s.k * wants * wants) / (1 + dt * s.k * this.g[i]);
    }
    this.position = clamp(1 - Math.log(1 / (this.g[0] * CELLS[0].lo)) / Math.log(CELLS[0].dark / CELLS[0].lo), 0, 1);
  }
}

/** Shifts every frequency by the same number of hertz, as a badly tuned shortwave radio does. */
const HILBERT_A = [0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737].map(x => x * x);
const HILBERT_B = [0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278].map(x => x * x);
class AllpassRow {
  constructor (coefficients) { this.k = coefficients; this.m = new Float64Array(16); this.late = 0; }
  run (x) {
    const m = this.m;
    for (let i = 0, j = 0; i < 4; ++i, j += 4) {
      const y = this.k[i] * (x + m[j + 3]) - m[j + 1];
      m[j + 1] = m[j]; m[j] = x; m[j + 3] = m[j + 2]; m[j + 2] = y;
      x = y;
    }
    return x;
  }
  runLate (x) { const y = this.late; this.late = this.run(x); return y; }
}

/** Everything one side of the stereo picture needs. */
class Side {
  constructor (sr, seed) {
    this.sr = sr;
    this.bulb = new Bulb(sr);
    this.state = new Float64Array(32);
    this.corner = new Float64Array(4);
    this.back = 0; this.backLow = 0; this.backHigh = 0;
    this.shiftA = new AllpassRow(HILBERT_A); this.shiftB = new AllpassRow(HILBERT_B); this.shiftDry = new AllpassRow(HILBERT_A);
    this.angle = 0; this.off = 0;
    this.line = new Float32Array(Math.ceil(sr * 0.25)); this.write = 0; this.delay = 2; this.usual = 0.4; this.bending = 0;
    this.spare = 0; this.held = 2; this.jump = 0; this.jumpFrom = 0;
    this.level = 0; this.hp = 0; this.lp1 = 0; this.lp2 = 0; this.dc = 0;
    this.random = random(seed);
  }

  run (x, dryFrom, volts, p) {
    const sr = this.sr, bulb = this.bulb, st = this.state;
    bulb.step(volts, p.hurry);
    for (let i = 0; i < 4; ++i) {
      const g = Math.tan(Math.min(1.45, 0.5 / (sr * CELLS[i].ce * (1 / bulb.g[i] + R_SERIES))));
      this.corner[i] = g / (1 + g);
    }

    // The stages, with what came out of them fed back in (Howl)
    let y = x + this.back * p.howl;
    for (let set = 0, j = 0; set < p.sets; ++set)
      for (let i = 0; i < 4; ++i, ++j) {
        const v = (y - st[j]) * this.corner[i], low = v + st[j];
        st[j] = low + v;
        y = set === 0 ? CELLS[i].low * low - CELLS[i].high * (y - low) : 2 * low - y;
      }

    // Off the station (Tuning)
    let dry = dryFrom;
    this.off += ((p.shift !== 0 ? 1 : 0) - this.off) * 0.002;
    if (this.off > 0.0005) {
      this.angle += TAU * p.shift / sr;
      if (this.angle > TAU) this.angle -= TAU; else if (this.angle < 0) this.angle += TAU;
      const shifted = this.shiftA.runLate(y) * Math.cos(this.angle) - this.shiftB.run(y) * Math.sin(this.angle);
      y += (shifted - y) * this.off;
      dry += (this.shiftDry.runLate(dry) - dry) * this.off;
    }

    this.backLow += (y - this.backLow) * p.loopLow;
    this.backHigh += (this.backLow - this.backHigh) * p.loopHigh;
    this.back = Math.tanh((this.backLow - this.backHigh) * 3.4) / 3.4;

    // The pitch follows the light (Bend)
    this.line[this.write] = y;
    this.usual += (bulb.position - this.usual) * p.usual;
    this.bending += ((p.bend !== 0 ? 1 : 0) - this.bending) * 0.001;
    if (this.bending > 0.0005) {
      const middle = p.bendRoom, away = (this.delay - middle) / middle;
      if (p.bend !== 0) this.delay += 1 - Math.pow(2, p.bend * clamp((bulb.position - this.usual) * 2, -1.3, 1.3) / 12)
                  - (this.delay - middle) * p.bendHome * (1 + 6 * away * away);
      this.delay = clamp(this.delay, 2, this.line.length - 8);
      // Only as late as the movement needs: whatever this swing never uses is taken off, slowly enough that nobody hears it...
      this.spare = Math.min(this.spare + 0.0006, this.delay - 2);
      // ...and where a strum starts the bend downwards, the new chord skips the queue, under cover of its own attack
      const soon = 0.003 * sr;
      if (p.struck && p.bend < 0 && this.delay - this.spare > soon + 0.001 * sr) { this.jumpFrom = this.delay - this.spare - soon; this.jump = 1; this.spare = this.delay - soon; }
      this.held = this.delay - this.spare;
      let bent = this.read(this.held);
      if (this.jump > 0) { const f = this.jump * this.jump * (3 - 2 * this.jump); bent += (this.read(this.held + this.jumpFrom) - bent) * f; this.jump -= 1 / (0.005 * sr); }
      y += (bent - y) * this.bending;
    } else {
      this.delay = p.bendRoom; this.spare = this.delay - 2; this.held = 2; this.jump = 0;
    }
    if (++this.write === this.line.length) this.write = 0;

    let out = (y * p.wet + dry * p.dry) * p.even;

    // A weak signal (Reception). An AM radio folds the sound over whenever the station fades below it.
    if (p.weak > 0.001) {
      const size = Math.abs(out);
      this.level += (size - this.level) * (size > this.level ? p.levelUp : p.levelDown);
      const fade = clamp(1.15 - p.weak * 1.75 * (1 - bulb.position), 0, 1), carrier = 1.3 * this.level * fade;
      let r = Math.abs(carrier + out) - carrier;
      this.dc += (r - this.dc) * p.dcSpeed; r -= this.dc;
      this.hp += (r - this.hp) * p.bandLow; r -= this.hp;
      this.lp1 += (r - this.lp1) * p.bandHigh; this.lp2 += (this.lp1 - this.lp2) * p.bandHigh;
      out += (this.lp2 * p.weakGain - out) * Math.min(1, p.weak * 8);
    }
    return out;
  }

  read (delay) {                             // between the samples, with a smooth curve through four of them
    const n = this.line.length, at = this.write - delay + n * 2, i = Math.floor(at), f = at - i;
    const a = this.line[(i - 1) % n], b = this.line[i % n], c = this.line[(i + 1) % n], d = this.line[(i + 2) % n];
    return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
  }
}

const BULB_MOVES = ['throb', 'strum', 'blink', 'morse', 'loose'];

class VibeEngine {
  constructor (sampleRate) {
    this.sr = sampleRate;
    this.want = { ...VibeEngine.defaults };
    this.now = { ...VibeEngine.defaults };
    this.sides = [new Side(sampleRate, 11), new Side(sampleRate, 29)];
    this.p = {};
    this.phase = 0; this.on = 1; this.surge = 0; this.sets = 1; this.gap = 1;
    this.fuzzLow = 0;
    this.fast = 0; this.slow = 0; this.since = 1e9; this.flare = 0; this.flareTo = 0;
    this.code = morse('SOS'); this.codeText = 'SOS'; this.codeAt = 0;
    this.random = random(5); this.queue = []; this.left = 0; this.contact = null; this.wander = 0; this.wanderTo = 0;
    this.past = new Float32Array(Math.ceil(sampleRate * 9)); this.pastAt = 0;
  }

  set (values) { Object.assign(this.want, values); }

  /** Begins with these settings at once, without gliding to them. */
  start (values) { this.set(values); Object.assign(this.now, this.want); this.sets = this.want.stages; this.on = this.want.on ? 1 : 0; }

  /** What moves the bulb: -1 dark, 1 bright. */
  drive (speed, x) {
    const sr = this.sr, move = this.want.move;
    if (move === 'loose') {                  // a bulb with a bad contact
      this.wander += (this.wanderTo - this.wander) * 3 / sr;
      if (this.random() < 1.5 / sr) this.wanderTo = this.random() * 2 - 1;
      speed *= Math.pow(2, this.wander * 0.9);
      if (--this.left <= 0) {
        if (! this.queue.length) {
          const kind = this.random(), beat = sr / clamp(speed, 0.4, 8);
          this.queue.push([null, beat * (0.35 + 1.5 * this.random())]);
          if (kind < 0.6)
            for (let i = 2 + Math.floor(this.random() * 6); i > 0; --i)
              this.queue.push([-1.7, sr * (0.02 + 0.09 * this.random())], [this.random() < 0.5 ? 1 : null, sr * (0.015 + 0.07 * this.random())]);
          else if (kind < 0.85) this.queue.push([-1.7, beat * (0.25 + 0.6 * this.random())]);
          else this.queue.push([1.1, sr * (0.08 + 0.2 * this.random())]);
        }
        [this.contact, this.left] = this.queue.shift();
      }
    }

    this.phase += speed / sr;
    if (this.phase >= 1) this.phase -= Math.floor(this.phase);

    if (move === 'strum') {                  // every pick lights it, then it dies away
      const size = Math.abs(x);
      this.fast += (size - this.fast) * (size > this.fast ? 0.08 : 30 / sr);
      this.slow += (this.fast - this.slow) * 9 / sr;
      ++this.since;
      if (this.fast > 1.55 * this.slow + 0.012 && this.since > 0.11 * sr) {
        this.since = 0; this.p.struck = true; this.flareTo = clamp(0.62 + this.fast * 1.3, 0, 1);
      }
      if (this.flareTo > 0) {
        this.flare += (this.flareTo - this.flare) * 260 / sr;
        if (this.flare > this.flareTo * 0.95) this.flareTo = 0;
      } else
        this.flare -= this.flare * speed / (0.42 * sr);
      return 2 * this.flare - 1;
    }
    if (move === 'blink') return this.phase < 0.5 ? 1 : -1.3;
    if (move === 'morse') {
      this.codeAt += 2 * speed / sr;
      if (this.codeAt >= this.code.length) this.codeAt -= this.code.length;
      return this.code[Math.floor(this.codeAt) % this.code.length] ? 1 : -1.3;
    }
    const s = Math.sin(TAU * this.phase);
    return move === 'loose' && this.contact !== null ? this.contact : s;
  }

  /** input: one channel. left and right are filled. */
  process (input, left, right, n) {
    for (let from = 0; from < n; from += 32) this.block(input, left, right, from, Math.min(n, from + 32));
  }

  block (input, left, right, from, to) {
    const { sr, want, now, p } = this, count = to - from, ease = 1 - Math.exp(-count / (0.022 * sr));
    for (const name of VibeEngine.smooth) now[name] += (want[name] - now[name]) * ease;
    if (Math.abs(want.bend) < 0.02) now.bend = 0;
    if (want.message !== this.codeText) { this.codeText = want.message; this.code = morse(want.message); this.codeAt = 0; }

    // Surge: too much current through the bulb. It takes a second to run away, and half of one to calm down.
    this.surge += ((want.surge ? 1 : 0) - this.surge) * (1 - Math.exp(-count / ((want.surge ? 0.9 : 0.4) * sr)));
    const surge = this.surge < 0.001 ? 0 : this.surge;
    const speed = Math.min(now.speed * Math.pow(Math.max(3, 55 / now.speed), surge), 900);
    const depth = now.depth + (1 - now.depth) * surge, howl = now.howl + Math.max(0, 0.9 - now.howl) * surge * 0.85;

    p.hurry = Math.max(1, speed / TOP_SPEED);
    p.sets = this.sets;
    p.howl = howl * (howl > 0.9 ? 1 + (howl - 0.9) * 2.2 : 1) * 0.96 / Math.pow(this.sets, 0.12);
    p.loopLow = 1 - Math.exp(-TAU * 1700 / sr); p.loopHigh = 1 - Math.exp(-TAU * 85 / sr);
    const t = want.tuning, off = (Math.abs(t) - 0.03) / 0.97;
    p.shift = off <= 0 ? 0 : Math.sign(t) * 0.08 * Math.pow(3750, off);
    p.bend = now.bend;
    const was = p.bendRoom ?? 1; let room = sr * (0.002 + 0.0085 * Math.min(3, Math.abs(now.bend)));
    if (room < was) room = was + (room - was) * (1 - Math.exp(-count / (0.35 * sr)));
    for (const s of this.sides) { const by = Math.max(room - was, 2 - s.delay); s.delay += by; s.spare += by; }
    p.bendRoom = room; p.bendHome = 1.4 / sr; p.usual = 0.7 / sr;
    p.wet = 1 - now.mix / 2; p.dry = now.mix / 2;
    p.even = 1 / Math.sqrt(p.wet * p.wet + p.dry * p.dry) / (1 + 0.8 * howl * howl);
    p.weak = now.weak;
    p.weakGain = 1 + 0.5 * now.weak;
    p.levelUp = 1 - Math.exp(-1 / (0.002 * sr)); p.levelDown = 1 - Math.exp(-1 / (0.22 * sr));
    p.dcSpeed = TAU * 25 / sr;
    p.bandLow = 1 - Math.exp(-TAU * (20 + 330 * now.weak * now.weak) / sr);
    p.bandHigh = 1 - Math.exp(-TAU * Math.min(sr * 0.45, 15000 * Math.pow(0.24, now.weak)) / sr);

    // A change of Stages ducks the effect for a moment instead of clicking
    const change = want.stages !== this.sets;
    const push = Math.pow(10, now.fuzz * 44 / 20), fuzzed = Math.min(1, now.fuzz * 12), calm = 0.13 / Math.tanh(0.13 * push);
    const smoothFuzz = 1 - Math.exp(-TAU * 3000 / sr);
    const volume = Math.pow(10, now.volume / 20), wait = clamp(Math.round(now.spread * 0.5 * sr / speed), 0, this.past.length - 2);
    const [L, R] = this.sides;

    for (let i = from; i < to; ++i) {
      const raw = input ? input[i] : 0;
      let x = raw;
      if (fuzzed > 0) {
        this.fuzzLow += (Math.tanh(x * push) - this.fuzzLow) * smoothFuzz;
        x += (this.fuzzLow * calm * 1.25 - x) * fuzzed;
      }
      x = (Math.tanh(1.15 * x + 0.09) - 0.0897578) * 0.8768;    // the preamp's own lopsided warmth

      p.struck = false;
      const s = this.drive(speed, raw);
      this.past[this.pastAt] = s;
      let back = this.pastAt - wait; if (back < 0) back += this.past.length;
      const other = this.past[back];
      if (++this.pastAt === this.past.length) this.pastAt = 0;

      this.gap += ((change ? 0 : 1) - this.gap) * 0.01;
      if (change && this.gap < 0.02) {
        this.sets = p.sets = want.stages; L.state.fill(0, 4); R.state.fill(0, 4);
        return this.block(input, left, right, i, to);
      }
      this.on += ((want.on ? 1 : 0) - this.on) * 0.004;

      const swing = BULB.swing * depth, l = L.run(x, x, BULB.rest + swing * s, p), r = R.run(x, x, BULB.rest + swing * other, p);
      const keep = this.on * this.gap * volume, plain = 1 - this.on;
      left[i] = raw * plain + l * keep;
      right[i] = raw * plain + r * keep;
    }
  }

  /** What the page draws: the light, the four corner frequencies and how far off the station it has turned. */
  look () {
    const see = side => ({ heat: side.bulb.heat, position: side.bulb.position, angle: side.off > 0.01 ? side.angle : 0,
      corners: side.bulb.g.map((g, i) => 1 / (TAU * CELLS[i].ce * (1 / g + R_SERIES))), ohms: side.bulb.g.map(g => 1 / g) });
    return { left: see(this.sides[0]), right: see(this.sides[1]), howl: this.p.howl || 0, sets: this.sets, wet: this.p.wet ?? 1, dry: this.p.dry ?? 0,
      surge: this.surge, on: this.on };
  }
}
VibeEngine.defaults = { on: true, speed: 1.337, depth: 0.8, mix: 1, volume: 0, bend: 0, howl: 0, tuning: 0, weak: 0, fuzz: 0, spread: 0,
  stages: 1, move: 'throb', message: 'SOS', surge: false };
VibeEngine.smooth = ['speed', 'depth', 'mix', 'volume', 'bend', 'howl', 'weak', 'fuzz', 'spread'];
VibeEngine.moves = BULB_MOVES;
VibeEngine.cells = CELLS;
VibeEngine.morse = morse;

/** How loud each frequency comes through right now, for one side of look(). */
VibeEngine.response = (frequencies, look, side) => frequencies.map(f => {
  let re = 1, im = 0;
  for (let i = 0; i < 4; ++i) {
    const r = f / side.corners[i], d = 1 + r * r, s = CELLS[i];
    let a = (s.low - s.high * r * r) / d, b = -(s.low + s.high) * r / d;
    [re, im] = [re * a - im * b, re * b + im * a];
    a = (1 - r * r) / d; b = -2 * r / d;
    for (let set = 1; set < look.sets; ++set) [re, im] = [re * a - im * b, re * b + im * a];
  }
  if (side.angle) { const c = Math.cos(side.angle), s = Math.sin(side.angle); [re, im] = [re * c - im * s, re * s + im * c]; }
  if (look.howl > 0.001) {                   // round the loop, through its two filters
    const u = f / 1700, v = 85 / f, d = (1 + u * u) * (1 + v * v), a = (1 + u * v) / d, b = (v - u) / d;
    const lr = 1 - look.howl * (re * a - im * b), li = -look.howl * (re * b + im * a), m = Math.max(0.004, lr * lr + li * li);
    [re, im] = [(re * lr + im * li) / m, (im * lr - re * li) / m];
  }
  return Math.hypot(look.dry + look.wet * re, look.wet * im);
});

globalThis.VibeEngine = VibeEngine;

if (typeof registerProcessor === 'function')
  registerProcessor('vibe', class extends AudioWorkletProcessor {
    constructor (options) {
      super();
      this.engine = new VibeEngine(sampleRate);
      this.engine.start(options.processorOptions || {});
      this.blocks = 0;
      this.port.onmessage = e => this.engine.set(e.data);
    }
    process (inputs, outputs) {
      const out = outputs[0], left = out[0], right = out[1] || new Float32Array(left.length);
      this.engine.process(inputs[0][0], left, right, left.length);
      if (++this.blocks % 6 === 0) this.port.postMessage(this.engine.look());
      return true;
    }
  });
}
