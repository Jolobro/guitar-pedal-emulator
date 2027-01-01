// The three living pictures. Each one draws what its pedal's engine reports, so what moves is what you hear.
// back(q, W, H, floor, font) paints what stands still, once per size. draw(g, look, s) paints the rest, every frame.
{
const TAU = Math.PI * 2, clamp = (x, a, b) => Math.min(b, Math.max(a, x)), blend = (a, b, t) => a + (b - a) * t;
const dice = seed => () => (seed = (seed * 16807) % 2147483647) / 2147483647;
const wash = (q, x0, y0, x1, y1, stops) => { const s = q.createLinearGradient(x0, y0, x1, y1); stops.forEach(([p, c]) => s.addColorStop(p, c)); return s; };
const glowOf = (stops, size = 128) => { const c = document.createElement('canvas'); c.width = c.height = size; const q = c.getContext('2d'), s = q.createRadialGradient(size / 2, size / 2, 1, size / 2, size / 2, size / 2); stops.forEach(([p, v]) => s.addColorStop(p, v)); q.fillStyle = s; q.fillRect(0, 0, size, size); return c; };
const lit = (g, image, x, y, r, a) => { if (a <= 0.004 || r <= 0) return; g.globalAlpha = Math.min(1, a); g.drawImage(image, x - r, y - r, 2 * r, 2 * r); g.globalAlpha = 1; };
const mixed = (a, b, t) => { const p = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16)), x = p(a), y = p(b); return '#' + x.map((v, i) => Math.round(blend(v, y[i], t)).toString(16).padStart(2, '0')).join(''); };
const layer = (W, H, ratio, paint) => { const c = document.createElement('canvas'); c.width = Math.ceil(W * ratio); c.height = Math.ceil(H * ratio); const q = c.getContext('2d'); q.scale(ratio, ratio); paint(q); return c; };
const sharp = () => Math.min(2, devicePixelRatio || 1);

/* ------------------------------------------------ Fault Line: a slice through the ground */
const HOUSES = [[0.045, 'house', 0], [0.12, 'tree', 1], [0.19, 'church', 0], [0.27, 'house', 2], [0.335, 'tree', 0], [0.41, 'house', 1], [0.5, 'tree', 2], [0.735, 'house', 0], [0.8, 'tree', 1], [0.865, 'house', 2], [0.94, 'tree', 0]];

class FaultScene {
  constructor () {
    this.raw = new Float32Array(4096); this.env = new Float32Array(4096); this.at = 0; this.total = 4096; this.e = 0; this.per = 128 / 44100; this.clock = 0; this.slip = 0; this.bent = 0; this.gone = 0; this.wet = 0; this.rings = []; this.flashes = []; this.dust = []; this.dice = dice(31); this.heat = 0;
    this.glow = glowOf([[0, '#fff3cf'], [0.2, '#ffc061cc'], [0.55, '#ff6a2a44'], [1, '#ff6a2a00']]);
  }
  back (q, W, H, floor) {
    this.W = W; this.H = H; this.floor = floor; const r = dice(8), small = this.small = W < 620, top = this.top = Math.round(H * (small ? 0.5 : 0.43)); this.k = clamp(W / 1100, 0.6, 1.2);
    q.fillStyle = wash(q, 0, 0, 0, top + 30, [[0, '#0f5257'], [0.45, '#2f8a86'], [0.8, '#a9cba7'], [1, '#f2dfa8']]); q.fillRect(0, 0, W, H);
    const sx = W * (small ? 0.84 : 0.77), sy = top * 0.5; lit(q, glowOf([[0, '#fff6d6'], [0.18, '#ffeebf88'], [1, '#ffeebf00']], 256), sx, sy, 150, 1); q.fillStyle = '#fff9e3'; q.beginPath(); q.arc(sx, sy, 21, 0, TAU); q.fill();
    for (let i = 0; i < 7; ++i) { const x = r() * W, y = top * (0.42 + 0.34 * r()), w = 60 + 130 * r(); q.fillStyle = '#ffffff'; q.globalAlpha = 0.12 + 0.12 * r(); for (let k = 0; k < 4; ++k) { q.beginPath(); q.ellipse(x + (r() - 0.5) * w, y + (r() - 0.5) * 7, w * (0.2 + 0.2 * r()), 4 + 5 * r(), 0, 0, TAU); q.fill(); } } q.globalAlpha = 1;
    const hills = (h, c, p, l) => { q.fillStyle = c; q.beginPath(); q.moveTo(0, top + 60); for (let x = 0; x <= W + 8; x += 8) q.lineTo(x, top + 14 - h * (0.55 + 0.3 * Math.sin(x / l + p) + 0.15 * Math.sin(x / l * 2.7 + p * 3))); q.lineTo(W, top + 60); q.fill(); };
    hills(top * 0.3, '#6fa79a', 0.4, 170); hills(top * 0.18, '#4c8577', 2.2, 120);
    // the ground: what each band is made of, from the turf down
    const speck = (draw, size = 70) => { const c = document.createElement('canvas'); c.width = c.height = size * 2; const t = c.getContext('2d'); t.scale(2, 2); const d = dice(size + 5); draw(t, d, size); const p = q.createPattern(c, 'repeat'); p.setTransform(new DOMMatrix().scale(0.5)); return p; };
    const dots = (c, n, a, b) => speck((t, d, s) => { t.fillStyle = c; for (let i = 0; i < n; ++i) { t.beginPath(); t.ellipse(d() * s, d() * s, a + b * d(), (a + b * d()) * 0.7, d() * 3, 0, TAU); t.fill(); } }), dashes = (c, n, l) => speck((t, d, s) => { t.strokeStyle = c; t.lineWidth = 1.3; t.lineCap = 'round'; for (let i = 0; i < n; ++i) { const x = d() * s, y = d() * s; t.beginPath(); t.moveTo(x, y); t.lineTo(x + l * (0.5 + d()), y + (d() - 0.5) * 2); t.stroke(); } });
    const bricks = speck((t, d, s) => { t.strokeStyle = '#8d743f77'; t.lineWidth = 1.2; for (let j = 0; j < 3; ++j) { const y = j * s / 3 + 4; t.beginPath(); t.moveTo(0, y); t.lineTo(s, y); t.stroke(); for (let i = 0; i < 2; ++i) { const x = (i * 0.5 + (j % 2) * 0.25 + 0.1) * s; t.beginPath(); t.moveTo(x, y); t.lineTo(x - 2, y + s / 3); t.stroke(); } } });
    this.bands = [['#7f9c3f', 0.018, null], ['#4b2a1e', 0.06, dots('#7b4a33', 18, 1, 1.6)], ['ground', 0.24, dots('#00000030', 16, 2, 4)], ['#e6ac4c', 0.1, dots('#b97d2b', 34, 0.7, 0.8)], ['#efdfb4', 0.11, bricks], ['#b04a2d', 0.14, dashes('#7e2f1c', 16, 9)], ['#744653', 0.1, dashes('#4f2c39', 14, 14)], ['#443a50', 0.12, dots('#5b5069', 12, 2, 5)], ['#1f1a28', 1, dots('#312a3e', 14, 2, 6)]];
  }
  /** Where the fault runs, at a height. */
  fault (y) { return this.W * (this.small ? 0.6 : 0.63) + (y - this.top) * 0.3; }
  /** How loud it was, some seconds ago. */
  ago (t) { const i = Math.floor(t / this.per); return i < 4090 ? this.env[(this.at - 1 - i) & 4095] : 0; }
  /** How far a point of a band has moved. */
  shift (x, y, side) {
    const { k, W } = this, far = Math.hypot(x - this.fx, y - this.fy), late = far / (W * 1.5), swing = Math.min(20 * k, this.ago(late) * 62 * k) * Math.exp(-far / (W * 1.1));
    const near = 1 - Math.exp(-Math.abs(x - this.fault(y)) / (W * 0.16)), bend = this.bent * 44 * k * near;
    return Math.sin((this.clock - late) * 34) * swing + (side ? 1 : -1) * (bend + this.gone + this.slip) + (side ? 24 * k : 0);
  }
  relief (x, j) { j = Math.max(0, j - 1); return (7 * Math.sin(x / 210 + j * 1.3) + 4.5 * Math.sin(x / 83 + j * 2.1)) * (j ? 1 : 0.7) * this.k; }
  draw (g, look, s) {
    const { W, H, top, floor, k, small } = this, r = this.dice, dt = s.dt, now = s.now; this.clock += dt; this.per = look.per || this.per;
    for (const v of look.trace || []) { this.e = Math.max(Math.abs(v), this.e * Math.exp(-this.per / 0.1)); this.raw[this.at] = Math.abs(v) * (0.45 + 0.55 * r()); ++this.total; this.env[this.at] = this.e; this.at = (this.at + 1) & 4095; }
    const deep = blend(0.2, 0.82, now.depth ?? 0.2), base = floor - 74 * k; this.fy = blend(top + 60 * k, base, deep); this.fx = this.fault(this.fy);
    for (const e of s.events) {
      if (e.k === 'hit') { this.slip = Math.min(16 * k, this.slip + 9 * k * e.v); this.rings.push({ age: 0, v: e.v, x: this.fx, y: this.fy }); this.heat = Math.min(1, this.heat + e.v); }
      else if (e.k === 'after') this.flashes.push({ age: 0, v: clamp(e.v * 1.6, 0.25, 1), x: this.fx + e.x * W * 0.24, y: blend(top + 50, base, 0.15 + 0.75 * r()) });
      else if (e.k === 'slam') { this.gone = this.bent * 44 * k; this.bent = 0; this.heat = 1; for (let i = 0; i < 4; ++i) this.rings.push({ age: -0.07 * i, v: 1, x: this.fx, y: blend(top + 50, base, 0.2 + 0.2 * i) }); for (let i = 0; i < 46; ++i) this.dust.push({ x: this.fault(top) + (r() - 0.5) * 30, y: top, u: (r() - 0.5) * 190, v: -60 - 190 * r(), age: 0, s: 3 + 9 * r() }); }
    }
    this.bent = look.strain ? blend(this.bent, look.strain, 0.2) : this.bent * Math.exp(-dt * 6); this.gone *= Math.exp(-dt * 0.8); this.slip *= Math.exp(-dt * 3); this.heat *= Math.exp(-dt * 2.6); this.wet = blend(this.wet, look.wet || 0, 0.08);
    if (this.rings.length > 14) this.rings.splice(0, this.rings.length - 14); if (this.flashes.length > 12) this.flashes.shift();

    const depth = floor + 40 - top, step = Math.max(9, W / 100), soft = now.ground ?? 0.25, ground = soft < 0.5 ? mixed('#8f8a80', '#c48f4e', soft * 2) : mixed('#c48f4e', '#3f7d79', soft * 2 - 1), surface = [];
    for (const side of [0, 1]) {
      g.save(); g.beginPath(); const a = this.fault(top - 60), b = this.fault(H); if (side) { g.moveTo(a, top - 60); g.lineTo(W + 9, top - 60); g.lineTo(W + 9, H); g.lineTo(b, H); } else { g.moveTo(-9, top - 60); g.lineTo(a, top - 60); g.lineTo(b, H); g.lineTo(-9, H); } g.clip();
      const from = side ? this.fault(top - 60) - 8 : -9, to = side ? W + 9 : this.fault(H) + 8; let y0 = 0;
      this.bands.forEach(([colour, thick, pattern], j) => {
        const y = top + y0 * depth; y0 += thick * (j === 2 ? 0.7 + 0.6 * soft : 1); if (y > H) return;
        g.beginPath(); let first = true; for (let x = from; x <= to + step; x += step) { const v = y + this.relief(x, j) + this.shift(x, y, side) + (j < 3 ? this.wet * 7 * k * Math.sin(x / 38 + this.clock * 3.1 + j) : 0); first ? g.moveTo(x, v) : g.lineTo(x, v); first = false; } g.lineTo(to + step, H); g.lineTo(from, H); g.closePath();
        g.fillStyle = colour === 'ground' ? ground : j === 1 && this.wet > 0.02 ? mixed('#4b2a1e', '#2b4a4d', this.wet) : colour; g.fill(); if (pattern) { g.fillStyle = pattern; g.fill(); }
      });
      g.restore();
    }
    // waves, from the place where it slips: the fast thin one and the slow strong one
    g.save(); g.beginPath(); g.moveTo(-9, H); for (let x = -9; x <= W + step; x += step) g.lineTo(x, this.ground(x) + 4); g.lineTo(W + 9, H); g.clip();
    g.lineCap = 'round'; for (const o of this.rings) { o.age += dt; if (o.age < 0) continue; const fade = clamp(1 - o.age / 1.15, 0, 1) ** 1.5 * o.v; if (fade < 0.02) continue; g.strokeStyle = '#fff6da'; g.globalAlpha = fade * 0.75; g.lineWidth = 1.8 * k; g.beginPath(); g.arc(o.x, o.y, o.age * W * 0.95, 0, TAU); g.stroke(); g.strokeStyle = '#ffb347'; g.globalAlpha = fade * 0.6; g.lineWidth = 9 * k; g.beginPath(); g.arc(o.x, o.y, o.age * W * 0.55, 0, TAU); g.stroke(); }
    this.rings = this.rings.filter(o => o.age < 1.15);
    for (const o of this.flashes) { o.age += dt; const f = clamp(1 - o.age / 0.7, 0, 1); lit(g, this.glow, o.x, o.y, (26 + 60 * o.v) * k, f * o.v); g.globalAlpha = f * o.v; g.strokeStyle = '#fff0c4'; g.lineWidth = 2; g.beginPath(); g.arc(o.x, o.y, o.age * 150 * k, 0, TAU); g.stroke(); } this.flashes = this.flashes.filter(o => o.age < 0.7);
    // the fault itself, hot where it slips
    g.globalAlpha = 1; g.strokeStyle = '#17111c'; g.lineWidth = 3.4 * k; g.beginPath(); g.moveTo(this.fault(top - 30), top - 30); g.lineTo(this.fault(H), H); g.stroke(); const hot = clamp(this.heat + this.bent * 0.6, 0, 1); if (hot > 0.02) { g.globalAlpha = hot; g.strokeStyle = '#ffa14a'; g.lineWidth = (1.5 + 2.5 * hot) * k; g.beginPath(); g.moveTo(this.fault(top + 10), top + 10); g.lineTo(this.fault(base + 30), base + 30); g.stroke(); }
    if (this.bent > 0.02) { g.globalAlpha = this.bent; g.strokeStyle = '#fff0c4'; g.lineWidth = 1.4; const d = dice(3); for (let i = 0; i < 16 * this.bent; ++i) { const y = blend(top + 20, base, d()), w = d() < 0.5 ? -1 : 1, l = (8 + 26 * d()) * k; g.beginPath(); g.moveTo(this.fault(y), y); g.lineTo(this.fault(y) + w * l, y + (d() - 0.5) * l); g.lineTo(this.fault(y) + w * l * 1.7, y + (d() - 0.5) * l * 1.6); g.stroke(); } }
    lit(g, this.glow, this.fx, this.fy, (34 + 60 * this.heat) * k, 0.55 + 0.45 * this.heat); g.restore(); g.globalAlpha = 1;
    // who lives there
    HOUSES.forEach(([x, kind, v], i) => { if (small && i % 2) return; const px = x * W; this.building(g, px, this.ground(px), kind, v, k * (small ? 0.95 : 1), Math.sin(i * 2.4) * this.wet * 0.42 + Math.atan2(this.ground(px + 12) - this.ground(px - 12), 24), this.wet * (12 + 9 * Math.sin(i * 1.7)) * k, i); });
    for (const d of this.dust) { d.age += dt; d.x += d.u * dt; d.y += d.v * dt; d.v += 230 * dt; g.globalAlpha = clamp(1 - d.age / 1.1, 0, 1) * 0.7; g.fillStyle = '#d9b98a'; g.beginPath(); g.arc(d.x, d.y, d.s * (1 + d.age * 2) * k, 0, TAU); g.fill(); } this.dust = this.dust.filter(d => d.age < 1.1);
    // and what the seismograph makes of it
    const y = floor - 34 * k, left = W * 0.03, wide = W * 0.94, n = Math.min(3600, Math.round(4.2 / this.per)); g.globalAlpha = 0.5; g.strokeStyle = '#fff3d6'; g.lineWidth = 1; g.beginPath(); g.moveTo(left, y); g.lineTo(left + wide, y); g.stroke();
    g.globalAlpha = 1; g.lineWidth = small ? 1.1 : 1.4; g.lineJoin = 'round'; g.beginPath(); const skip = Math.max(1, Math.floor(n / wide * 1.4)), from = Math.ceil((this.total - n) / skip); let up = 0; for (let a = from; a * skip < this.total; ++a) { const v = this.raw[(a * skip) & 4095], x = left + wide * (a * skip - this.total + n) / n; up = (a % 2 ? 1 : -1) * Math.min(32, v * 88); a > from ? g.lineTo(x, y - up * k) : g.moveTo(x, y); } g.stroke();
    g.fillStyle = '#ff7a3d'; g.beginPath(); g.arc(left + wide, y - up * k, 5 * k, 0, TAU); g.fill();
  }
  ground (x) { const y = this.top, side = x > this.fault(y) ? 1 : 0; return y + this.relief(x, 0) + this.shift(x, y, side) + this.wet * 7 * this.k * Math.sin(x / 38 + this.clock * 3.1); }
  building (g, x, y, kind, v, k, lean, sunk, i) {
    g.save(); g.beginPath(); g.rect(x - 60 * k, y - 120 * k, 120 * k, 122 * k); g.clip(); g.translate(x, y + 2 + sunk); g.rotate(lean); g.scale(k, k);
    if (kind === 'tree') { g.fillStyle = '#4b2f22'; g.fillRect(-2.5, -24, 5, 26); const c = ['#3f6d3a', '#567f3b', '#2f5f4a'][v]; g.fillStyle = c; for (const [a, b, q] of [[0, -40, 16], [-10, -30, 12], [10, -29, 12]]) { g.beginPath(); g.arc(a, b, q, 0, TAU); g.fill(); } g.fillStyle = '#ffffff22'; g.beginPath(); g.arc(-5, -45, 8, 0, TAU); g.fill(); }
    else {
      const wall = ['#f7ead0', '#e9c79a', '#dfe3d6'][v], roof = ['#b2442c', '#5a3145', '#3d5a63'][v];
      if (kind === 'church') { g.fillStyle = '#f7ead0'; g.fillRect(-14, -44, 18, 46); g.fillRect(0, -25, 32, 27); g.fillStyle = '#5a3145'; g.beginPath(); g.moveTo(-17, -43); g.lineTo(-5, -78); g.lineTo(7, -43); g.fill(); g.beginPath(); g.moveTo(-1, -24); g.lineTo(8, -39); g.lineTo(30, -39); g.lineTo(36, -24); g.fill(); g.fillStyle = '#ffcf6b'; g.fillRect(-8, -34, 6, 9); g.fillRect(9, -18, 5, 9); g.fillRect(20, -18, 5, 9); }
      else { g.fillStyle = wall; g.fillRect(-19, -25, 38, 27); g.fillStyle = '#00000018'; g.fillRect(6, -25, 13, 27); g.fillStyle = roof; g.beginPath(); g.moveTo(-24, -24); g.lineTo(-9, -42); g.lineTo(12, -42); g.lineTo(24, -24); g.fill(); g.fillRect(9, -52, 6, 14); g.fillStyle = '#ffcf6b'; g.fillRect(-13, -19, 8, 9); g.fillStyle = '#6b3b2a'; g.fillRect(3, -16, 8, 18); }
    }
    g.restore();
  }
}

/* ------------------------------------------------ Porch Light: insects round a lamp */
const KINDS = [[14, 'butterfly'], [45, 'dragonfly'], [100, 'moth'], [190, 'bumblebee'], [330, 'housefly'], [750, 'mosquito'], [1700, 'midge'], [1e9, 'cricket']];
const kindOf = hz => KINDS.find(k => hz < k[0])[1];

class PorchScene {
  constructor () { this.clock = 0; this.light = 0.4; this.trails = []; this.spots = []; this.mate = 0; this.phase = new Float64Array(9); this.kinds = []; this.glow = glowOf([[0, '#fff7d8'], [0.12, '#ffe39acc'], [0.4, '#ffc45a44'], [1, '#ffb84a00']], 256); this.spark = glowOf([[0, '#f4ffb8'], [0.3, '#cdf06a99'], [1, '#cdf06a00']], 64); this.flies = Array.from({ length: 16 }, (_, i) => ({ x: (i * 0.618) % 1, y: (i * 0.37) % 1, p: i * 1.7 })); }
  back (q, W, H, floor) {
    this.W = W; this.H = H; this.floor = floor; const small = this.small = W < 620, k = this.k = clamp(Math.min(W / 1150, H / 700), 0.62, 1.15), r = dice(12), ratio = sharp(); this.lamp = [W * (small ? 0.62 : 0.655), H * (small ? 0.44 : 0.36)]; const [lx, ly] = this.lamp;
    q.fillStyle = wash(q, 0, 0, 0, H, [[0, '#071a24'], [0.42, '#123a3f'], [0.68, '#2a5b50'], [1, '#0d2a22']]); q.fillRect(0, 0, W, H);
    for (let i = 0; i < W / 7; ++i) { q.globalAlpha = 0.2 + 0.7 * r() ** 2; q.fillStyle = '#fff'; const s = 0.8 + 1.1 * r(); q.fillRect(r() * W, r() * H * 0.5, s, s); } q.globalAlpha = 1;
    const mx = W * (small ? 0.2 : 0.47), my = H * (small ? 0.36 : 0.25); lit(q, glowOf([[0, '#dcefe0aa'], [1, '#dcefe000']]), mx, my, 80 * k, 0.6); q.drawImage(layer(60 * k, 60 * k, ratio, t => { t.fillStyle = '#f3f6de'; t.beginPath(); t.arc(30 * k, 30 * k, 20 * k, 0, TAU); t.fill(); t.globalCompositeOperation = 'destination-out'; t.beginPath(); t.arc(39 * k, 25 * k, 18 * k, 0, TAU); t.fill(); }), mx - 30 * k, my - 30 * k, 60 * k, 60 * k);
    const land = floor - H * 0.13, trees = (base, c, n, size) => { q.fillStyle = c; for (let i = 0; i < n; ++i) { const x = W * (i + r()) / n, h = size * (0.55 + 0.6 * r()); for (let j = 0; j < 5; ++j) { q.beginPath(); q.arc(x + (r() - 0.5) * h, base - h * (0.2 + 0.6 * r()), h * (0.26 + 0.2 * r()), 0, TAU); q.fill(); } } q.fillRect(0, base - size * 0.3, W, H); };
    trees(land, '#143c37', 16, 74 * k); trees(land + 20 * k, '#0f3029', 11, 58 * k);
    q.fillStyle = '#c9d8bd'; q.globalAlpha = 0.22; for (let x = -4; x < W * 0.6; x += 17 * k) { q.beginPath(); q.moveTo(x, land + 62 * k); q.lineTo(x, land + 24 * k); q.lineTo(x + 4.5 * k, land + 17 * k); q.lineTo(x + 9 * k, land + 24 * k); q.lineTo(x + 9 * k, land + 62 * k); q.fill(); } q.fillRect(0, land + 30 * k, W * 0.6, 4 * k); q.fillRect(0, land + 47 * k, W * 0.6, 4 * k); q.globalAlpha = 1;
    // the porch twice: in the dark, and in the light of the lamp
    const porch = (t, warm) => {
      const c = (dark, light) => warm ? light : dark, x0 = W * (small ? 0.4 : 0.575), y0 = H * (small ? 0.31 : 0.1), foot = floor - 10 * k; t.fillStyle = c('#12332f', '#c98a4b'); t.fillRect(x0, y0, W, foot - y0);
      for (let y = y0; y < foot; y += 13 * k) { t.fillStyle = c('#0d2926', '#8f5a2c'); t.fillRect(x0, y, W, 1.8); t.fillStyle = c('#183f39', '#e2a863'); t.fillRect(x0, y + 2, W, 1.6); }
      const wx = W * (small ? 0.84 : 0.85), wy = ly - 24 * k, ww = 92 * k, wh = 132 * k; t.fillStyle = c('#1d4a43', '#f6e2b8'); t.fillRect(wx - ww / 2 - 8 * k, wy - 8 * k, ww + 16 * k, wh + 20 * k); t.fillStyle = c('#2c4b3b', '#7d5b34'); t.fillRect(wx - ww / 2, wy, ww, wh); t.fillStyle = c('#3a5a41', '#b98c4d'); t.beginPath(); t.moveTo(wx - ww / 2, wy); t.quadraticCurveTo(wx - ww * 0.3, wy + wh * 0.5, wx - ww / 2, wy + wh); t.lineTo(wx - ww / 2, wy); t.fill(); t.beginPath(); t.moveTo(wx + ww / 2, wy); t.quadraticCurveTo(wx + ww * 0.3, wy + wh * 0.5, wx + ww / 2, wy + wh); t.fill(); t.fillStyle = c('#1d4a43', '#f6e2b8'); t.fillRect(wx - 2.5 * k, wy, 5 * k, wh); t.fillRect(wx - ww / 2, wy + wh * 0.48, ww, 5 * k);
      t.fillStyle = c('#0a211e', '#5c3517'); t.fillRect(x0 - 30 * k, foot, W, H); t.fillStyle = c('#173c36', '#b67a3e'); t.fillRect(x0 - 30 * k, foot, W, 9 * k); for (let x = x0 - 20 * k; x < W; x += 46 * k) { t.fillStyle = c('#0a211e', '#5c3517'); t.fillRect(x, foot, 2, 9 * k); }
      // somebody's guitar, leaning on the wall
      t.save(); t.translate(W * (small ? 0.62 : 0.735), foot - 2 * k); t.rotate(0.13); t.scale(k * 1.06, k * 1.06); t.fillStyle = c('#241c16', '#4a2a14'); t.fillRect(-4.5, -166, 9, 104); t.beginPath(); t.moveTo(-6, -164); t.lineTo(-9, -190); t.lineTo(3, -196); t.lineTo(6, -164); t.fill(); t.fillStyle = c('#244f4a', '#5fb3a4'); t.beginPath(); t.moveTo(-8, -78); t.bezierCurveTo(-34, -92, -38, -62, -25, -48); t.bezierCurveTo(-20, -38, -36, -30, -33, -12); t.bezierCurveTo(-30, 6, 24, 8, 32, -10); t.bezierCurveTo(38, -26, 20, -36, 24, -48); t.bezierCurveTo(30, -64, 28, -84, 9, -76); t.fill(); t.fillStyle = c('#4a6158', '#fbf2dc'); t.beginPath(); t.moveTo(-7, -68); t.bezierCurveTo(-26, -66, -20, -46, -12, -40); t.lineTo(20, -20); t.bezierCurveTo(26, -34, 14, -40, 16, -52); t.lineTo(8, -68); t.fill(); t.fillStyle = c('#101816', '#241a12'); t.fillRect(-9, -56, 18, 6); t.fillRect(-9, -36, 18, 6); t.fillStyle = c('#38524b', '#d8d3c4'); t.fillRect(-10, -20, 20, 5); t.restore();
      // the post and the roof
      const px = x0 - 14 * k; t.fillStyle = c('#1f4b44', '#f3dfb6'); t.fillRect(px - 9 * k, y0, 18 * k, foot - y0); t.fillStyle = c('#163a35', '#c8a469'); t.fillRect(px + 3 * k, y0, 6 * k, foot - y0); for (const y of [y0 + 26 * k, foot - 26 * k]) { t.fillStyle = c('#26574e', '#fff0cc'); t.fillRect(px - 13 * k, y, 26 * k, 8 * k); }
      t.fillStyle = c('#0a2320', '#7c4d22'); t.beginPath(); t.moveTo(px - 46 * k, y0 + 22 * k); t.lineTo(W, y0 + 22 * k); t.lineTo(W, y0 - 40 * k); t.lineTo(px - 22 * k, y0 - 8 * k); t.fill(); t.fillStyle = c('#173c36', '#c98d4c'); t.fillRect(px - 46 * k, y0 + 17 * k, W, 6 * k);
    };
    porch(q, false); this.warm = layer(W, H, ratio, t => { porch(t, true); t.globalCompositeOperation = 'destination-in'; const m = t.createRadialGradient(lx, ly, 10, lx, ly, Math.max(W * 0.42, 380 * k)); m.addColorStop(0, '#000'); m.addColorStop(0.35, '#000000c0'); m.addColorStop(1, '#00000000'); t.fillStyle = m; t.fillRect(0, 0, W, H); });
    // the garden in front
    const g2 = this.garden = layer(W, H, ratio, t => { const d = dice(4), y = H - 4; for (let i = 0; i < W / 3.2; ++i) { const x = d() * W, h = (18 + 46 * d()) * k * (0.6 + 0.4 * Math.sin(x / 80)); t.strokeStyle = d() < 0.5 ? '#0b241d' : '#113327'; t.lineWidth = 1.4 + 1.6 * d(); t.beginPath(); t.moveTo(x, floor + 60); t.quadraticCurveTo(x + (d() - 0.5) * 8, floor + 30 - h * 0.5, x + (d() - 0.5) * 26, floor + 22 - h); t.stroke(); } for (let i = 0; i < 26; ++i) { const x = d() * W * 0.62, h = (30 + 40 * d()) * k, u = floor + 22 - h; t.strokeStyle = '#113327'; t.lineWidth = 2; t.beginPath(); t.moveTo(x, floor + 40); t.lineTo(x + 3, u); t.stroke(); t.fillStyle = ['#e7d7f2', '#f2a8b8', '#f7eec4'][i % 3]; t.globalAlpha = 0.75; for (let j = 0; j < 5; ++j) { t.beginPath(); t.arc(x + 3 + 4.4 * k * Math.cos(j * 1.257), u + 4.4 * k * Math.sin(j * 1.257), 3 * k, 0, TAU); t.fill(); } t.globalAlpha = 1; } });
    const s = this.spots = []; const wall = small ? 0.68 : 0.7; for (let i = 0; i < 9; ++i) s.push([lx + (i === 0 ? 46 : (i * 0.618 % 1 - 0.36) * (small ? 210 : 300)) * k, ly + (i === 0 ? 66 : 46 + (i * 0.755 % 1) * 215) * k]);
  }
  draw (g, look, s) {
    const { W, H, k, lamp: [lx, ly], small } = this, dt = s.dt, now = s.now; this.clock += dt; const t = this.clock, dark = look.dark || 0;
    const bright = (0.42 + 0.58 * clamp(look.lamp * 1.5, 0, 1)) * (1 - dark) * (0.97 + 0.03 * Math.sin(t * 31)); this.light = blend(this.light, bright, 0.35); const L = this.light;
    g.globalAlpha = clamp(L * 1.05, 0, 1); g.drawImage(this.warm, 0, 0, W, H); g.globalAlpha = 1;
    g.globalCompositeOperation = 'lighter'; lit(g, this.glow, lx, ly, (140 + 230 * L) * k, L * 0.68); g.globalCompositeOperation = 'source-over';
    // the lamp
    g.strokeStyle = '#0b1f1c'; g.lineWidth = 4 * k; g.beginPath(); g.moveTo(lx, ly - 24 * k); g.lineTo(lx, H * (small ? 0.31 : 0.1) + 20 * k); g.stroke(); g.fillStyle = '#0b1f1c'; g.beginPath(); g.moveTo(lx - 34 * k, ly - 6 * k); g.quadraticCurveTo(lx - 22 * k, ly - 28 * k, lx, ly - 30 * k); g.quadraticCurveTo(lx + 22 * k, ly - 28 * k, lx + 34 * k, ly - 6 * k); g.fill(); g.fillStyle = mixed('#29453a', '#fff6d2', clamp(L * 1.2, 0, 1)); g.beginPath(); g.arc(lx, ly + 3 * k, 14 * k, 0, TAU); g.fill();
    for (const f of this.flies) { const x = f.x * W * (small ? 1 : 0.56) + 26 * Math.sin(t * 0.7 + f.p), y = this.floor - H * 0.05 - f.y * H * 0.24 + 14 * Math.sin(t * 0.9 + f.p * 2), a = Math.max(0, Math.sin(t * 1.3 + f.p * 3)) ** 3; lit(g, this.spark, x, y, 11 * k, a * 0.9); }
    // where everybody is
    const n = look.shown.filter(v => v > 0.05).length, alone = n < 2, flit = now.flit || 0, list = [];
    for (let i = 0; i < 9; ++i) {
      if (look.shown[i] < 0.03) { this.trails[i] = null; continue; } const hz = look.hz[i]; if (dark < 0.06 || ! this.kinds[i]) this.kinds[i] = kindOf(hz); const speed = (0.75 + 0.11 * i) * (1 + 1.3 * flit) * (1 - dark), a = this['a' + i] = (this['a' + i] ?? i * 2.2 + 0.6) + dt * speed * (i % 2 ? -1 : 1), jump = look.dart[i] * flit;
      const R = (alone ? 104 : 78 + 24 * (i % 4)) * k * (small ? 0.72 : 1), z = Math.sin(a + 0.6 * i), wob = Math.sin(t * 2.3 + i * 1.9) * 12 * k; let x = lx + (Math.cos(a) * R * 1.65 + wob + jump * 70 * k) + (alone ? -34 * k : 0), y = ly + (Math.sin(a * 1.31 + i) * R * 0.72 - jump * 60 * k + Math.cos(t * 3.1 + i) * 6 * k) + 18 * k;
      const [sx, sy] = this.spots[i]; x = blend(x, sx, dark); y = blend(y, sy, dark); const size = k * (alone ? 2.15 : n < 5 ? 1.7 : 1.45) * (1 + 0.24 * z) * (small ? 0.85 : 1);
      const old = this.trails[i] ??= []; const way = old.length ? Math.atan2(y - old[old.length - 1][1], x - old[old.length - 1][0]) : 0; old.push([x, y]); if (old.length > 22) old.shift(); list.push({ i, x, y, z, size, hz, way, a, shown: look.shown[i] });
    }
    g.lineCap = 'round'; for (const b of list) { const o = this.trails[b.i]; for (let j = 1; j < o.length; ++j) { if (Math.hypot(o[j][0] - o[j - 1][0], o[j][1] - o[j - 1][1]) > 90 * k) continue; g.globalAlpha = 0.28 * j / o.length * b.shown * (1 - dark); g.strokeStyle = '#ffe9a8'; g.lineWidth = 1.5; g.beginPath(); g.moveTo(...o[j - 1]); g.lineTo(...o[j]); g.stroke(); } } g.globalAlpha = 1;
    // courting: your note is the other one, and they circle each other
    const court = now.court || 0; this.mate = blend(this.mate, court > 0.02 && look.note > 0 && dark < 0.5 ? 1 : 0, 0.08);
    if (this.mate > 0.02 && list.length) { const b = list[0], turn = t * 2.4 * (1.4 - 0.4 * court), d = blend(74, 40, court) * k, x = b.x - Math.cos(turn) * d, y = b.y - Math.sin(turn) * d * 0.7; g.globalAlpha = this.mate * 0.6; g.setLineDash([2, 6]); g.strokeStyle = '#ffb3a0'; g.lineWidth = 1.8; g.beginPath(); g.ellipse((b.x + x) / 2, (b.y + y) / 2, d / 2, d * 0.35, turn, 0, TAU); g.stroke(); g.setLineDash([]); g.globalAlpha = this.mate; this.insect(g, 'mosquito', x, y, b.size * 0.8, turn + Math.PI / 2, look.note, t, L, '#ff9d8a'); g.globalAlpha = 1; }
    for (const b of list.sort((p, q) => p.z - q.z)) { this.phase[b.i] = (this.phase[b.i] + b.hz * dt) % 1; g.globalAlpha = Math.min(1, b.shown); this.insect(g, this.kinds[b.i], b.x, b.y, b.size, dark > 0.6 ? -Math.PI / 2 + (b.i % 3 - 1) * 0.5 : b.way * 0.35, b.hz, this.phase[b.i], L); } g.globalAlpha = 1;
    g.drawImage(this.garden, 0, 0, W, H);
  }
  /** One insect. Slow wings are drawn where they are, fast ones as the blur the eye sees. */
  insect (g, kind, x, y, s, turn, hz, phase, light, tint) {
    g.save(); g.translate(x, y); g.rotate(turn); g.scale(s, s); g.lineCap = 'round'; const slow = hz < 20, up = slow ? Math.sin(phase * TAU) : 0, blur = clamp((hz - 14) / 60, 0, 1), dusk = 0.55 + 0.45 * clamp(light * 1.4, 0, 1), ink = tint || mixed('#0a1210', '#2a1c14', light), body = (a, b) => mixed(a, b, clamp(light * 1.3, 0, 1));
    // a wing is a leaf shape from the shoulder; a blurred one is a fan of them
    const wing = (l, w, at, fill, edge, px = 0, py = 0) => { for (const side of [-1, 1]) for (const [o, a] of slow ? [[up * 0.75, 1]] : blur < 1 ? [[-0.5, 0.4], [0, 0.5], [0.5, 0.4]] : [[-0.8, 0.2], [-0.45, 0.28], [-0.1, 0.32], [0.25, 0.28], [0.6, 0.2]]) { g.save(); g.translate(px, side * py); g.scale(1, side); g.rotate(at + (slow ? 0 : o * 0.62)); const open = slow ? 0.25 + 0.75 * Math.abs(Math.cos(phase * Math.PI)) : 1; g.scale(1, open); g.globalAlpha *= a * (slow ? 1 : 0.9); g.fillStyle = fill; g.beginPath(); g.moveTo(0, 0); g.bezierCurveTo(l * 0.35, -w, l, -w * 0.9, l, 0); g.bezierCurveTo(l, w * 0.5, l * 0.4, w * 0.6, 0, 0); g.fill(); if (edge) { g.strokeStyle = edge; g.lineWidth = 0.7; g.stroke(); } g.restore(); } };
    const oval = (cx, cy, a, b, c) => { g.fillStyle = c; g.beginPath(); g.ellipse(cx, cy, a, b, 0, 0, TAU); g.fill(); }, line = (c, w, ...p) => { g.strokeStyle = c; g.lineWidth = w; g.beginPath(); p.forEach(([a, b], i) => i ? g.lineTo(a, b) : g.moveTo(a, b)); g.stroke(); };
    if (kind === 'butterfly') { wing(27, 15, 1.05, body('#7f8f86', '#fff4d8'), null, 1, 1); wing(19, 13, 2.15, body('#74857b', '#ffe3ae'), null, -2, 1); for (const side of [-1, 1]) oval(9, side * 17 * (0.25 + 0.75 * Math.abs(Math.cos(phase * Math.PI))), 2.6, 2, ink); oval(0, 0, 8, 1.8, ink); line(ink, 0.8, [7, 0], [14, -4]); line(ink, 0.8, [7, 0], [14, 4]); }
    else if (kind === 'dragonfly') { wing(31, 4.2, 1.28, '#d8fff0', '#ffffff66', 6, 1); wing(29, 4.6, 1.75, '#c5f7e6', '#ffffff66', 2, 1); line(tint || body('#1f6b66', '#2fb3a0'), 3, [2, 0], [-32, 0]); for (let i = 0; i < 6; ++i) line(ink, 0.8, [-5 - i * 5, -1.4], [-5 - i * 5, 1.4]); oval(5, 0, 6.5, 4, body('#1b5a57', '#3cc7ae')); oval(12, -2, 2.8, 2.6, body('#7a3b2a', '#e06a3f')); oval(12, 2, 2.8, 2.6, body('#7a3b2a', '#e06a3f')); }
    else if (kind === 'moth') { wing(23, 14, 1.35, body('#5b5144', '#d9b98a'), null, 3, 1); wing(16, 12, 2.25, body('#4d463b', '#c39b68'), null, -2, 1); oval(-2, 0, 10, 4, body('#4a4034', '#a57c4f')); oval(8, 0, 4.4, 3.8, body('#5d5344', '#e7cda3')); line(ink, 1.5, [10, -1.6], [19, -8]); line(ink, 1.5, [10, 1.6], [19, 8]); }
    else if (kind === 'bumblebee') { wing(17, 6, 1.45, body('#6b8a80', '#ffffff'), null, 2, 3); oval(-4, 0, 13, 8.6, '#1b150f'); g.save(); g.beginPath(); g.ellipse(-4, 0, 13, 8.6, 0, 0, TAU); g.clip(); g.fillStyle = body('#8f7a2c', '#ffcf3f'); g.fillRect(-1, -9, 5, 18); g.fillRect(-11, -9, 4.4, 18); g.fillStyle = body('#93998f', '#fff'); g.fillRect(-18, -9, 4.4, 18); g.restore(); oval(10, 0, 4.6, 4.6, '#1b150f'); line(ink, 0.9, [13, -2], [18, -5]); line(ink, 0.9, [13, 2], [18, 5]); }
    else if (kind === 'housefly') { wing(17, 6.4, 2.35, body('#54736c', '#eaf6ff'), '#ffffff40', 1, 2); oval(-5, 0, 8.6, 5.6, body('#1f2d33', '#5b6a70')); oval(4, 0, 6, 5, body('#18242a', '#40525a')); oval(10.5, -3, 3.4, 3, body('#5d1d18', '#d3402c')); oval(10.5, 3, 3.4, 3, body('#5d1d18', '#d3402c')); for (const v of [-1, 1]) for (const a of [-4, 1, 6]) line(ink, 0.8, [a, v * 4], [a - 1, v * 10], [a - 4, v * 13]); }
    else if (kind === 'mosquito') { wing(19, 3.6, 1.7, body('#54736c', '#f3f7ff'), '#ffffff40', 2, 1); line(tint || ink, 2.8, [0, 0], [-17, 0]); for (let i = 0; i < 4; ++i) line('#ffffff88', 0.8, [-3.6 - i * 3.6, -1.1], [-3.6 - i * 3.6, 1.1]); oval(3, 0, 4.6, 3.4, tint || ink); oval(9, 0, 2.3, 2.3, tint || ink); line(tint || ink, 0.9, [11, 0], [21, 0]); for (const v of [-1, 1]) for (const [a, b] of [[7, 13], [1, 4], [-5, -9]]) line(tint || ink, 0.8, [3, v * 2], [a, v * 11], [b, v * 19]); }
    else if (kind === 'midge') { wing(13, 3.2, 1.6, body('#54736c', '#f3fff4'), null, 1, 1); line(ink, 2, [0, 0], [-11, 0]); oval(2.4, 0, 3.6, 2.8, ink); for (const v of [-1, 1]) { line(ink, 0.8, [5, v], [12, v * 6]); for (let i = 1; i < 5; ++i) line(ink, 0.5, [5 + i * 1.6, v * (1 + i * 1.2)], [5.6 + i * 1.6, v * (4.4 + i * 1.2)]); for (const a of [4, 0, -4]) line(ink, 0.6, [1, v * 2], [a, v * 8], [a - 2, v * 13]); } }
    else { const c = body('#1f3a22', '#6fae4a'); for (const v of [-1, 1]) { line(c, 3.4, [-6, v * 4], [-13, v * 13]); line(c, 1.4, [-13, v * 13], [-24, v * 7]); line(c, 1, [4, v * 4], [9, v * 11]); line(c, 1, [0, v * 4], [0, v * 12]); line(ink, 0.7, [13, v * 2], [24, v * 7], [36, v * 4]); } oval(-4, 0, 15, 5.6, c); oval(11, 0, 5, 4.6, body('#264a28', '#8cc65a')); const j = Math.sin(this.clock * 52) * 1.4; g.globalAlpha *= 0.9; oval(-5, -1.6 + j, 12, 3.4, body('#5a7a45', '#cfe58e')); oval(-5, 1.6 - j, 12, 3.4, body('#4d6c3c', '#b9d678')); }
    g.restore();
  }
}

/* ------------------------------------------------ Heliopause: a probe, and the picture it's sending */
const PLACES = [[5e5, 'Earth'], [3e5, 'Moon'], [1.5e5, 'Mars'], [7e4, 'Jupiter'], [3.6e4, 'Saturn'], [2.5e4, 'Uranus'], [1.4e4, 'Neptune'], [5000, 'Pluto'], [2200, 'Heliopause'], [0, 'Beyond']];
const SIZE = 200;

/** What the camera sees out there. */
function view (name) {
  const c = document.createElement('canvas'); c.width = c.height = SIZE; const q = c.getContext('2d', { willReadFrequently: true }), r = dice(name.length * 977 + name.charCodeAt(1)), M = SIZE / 2; q.fillStyle = '#05050d'; q.fillRect(0, 0, SIZE, SIZE);
  for (let i = 0; i < 46; ++i) { q.fillStyle = '#ffffff'; q.globalAlpha = 0.2 + 0.7 * r(); q.fillRect(r() * SIZE, r() * SIZE, 1.3, 1.3); } q.globalAlpha = 1;
  const ball = (x, y, R, stops, inside) => { q.save(); q.beginPath(); q.arc(x, y, R, 0, TAU); q.clip(); q.fillStyle = wash(q, x, y - R, x, y + R, stops); q.fillRect(x - R, y - R, 2 * R, 2 * R); inside?.(); const s = q.createRadialGradient(x - R * 0.42, y - R * 0.4, R * 0.2, x - R * 0.1, y - R * 0.1, R * 1.25); s.addColorStop(0, '#ffffff30'); s.addColorStop(0.45, '#00000000'); s.addColorStop(0.95, '#000000d8'); q.fillStyle = s; q.fillRect(x - R, y - R, 2 * R, 2 * R); q.restore(); };
  const blob = (x, y, a, b, colour, turn = 0) => { q.fillStyle = colour; q.beginPath(); q.ellipse(x, y, a, b, turn, 0, TAU); q.fill(); };
  if (name === 'Earth') ball(M, M, 86, [[0, '#dfeef7'], [0.14, '#2c77c4'], [0.85, '#1f5fae'], [1, '#eef6fa']], () => { for (const [x, y, a, b, t] of [[72, 78, 30, 20, 0.5], [92, 118, 15, 32, 0.3], [140, 74, 25, 17, -0.4], [150, 116, 18, 24, 0.2], [58, 60, 17, 10, 0]]) blob(x, y, a, b, '#6f9a4c', t); blob(140, 84, 16, 9, '#c9a765', 0.2); for (let i = 0; i < 20; ++i) blob(20 + 160 * r(), 24 + 150 * r(), 14 + 24 * r(), 2.5 + 5 * r(), '#ffffffb8', (r() - 0.5) * 0.7); });
  else if (name === 'Moon') ball(M, M, 82, [[0, '#e8e6e0'], [1, '#c9c6bd']], () => { for (const [x, y, a, b] of [[74, 76, 26, 20], [110, 66, 20, 16], [128, 96, 18, 22], [80, 114, 22, 14]]) blob(x, y, a, b, '#9b988f'); for (let i = 0; i < 40; ++i) { const x = 20 + 160 * r(), y = 20 + 160 * r(), a = 2 + 7 * r(); blob(x, y, a, a, '#8d8a82'); blob(x + a * 0.2, y + a * 0.25, a * 0.8, a * 0.8, '#d9d6cd'); } });
  else if (name === 'Mars') ball(M, M, 80, [[0, '#f0d9c4'], [0.1, '#d98352'], [0.6, '#c65f33'], [1, '#a5492a']], () => { for (const [x, y, a, b, t] of [[80, 116, 40, 12, 0.2], [134, 104, 26, 10, -0.3], [96, 78, 22, 8, 0.1], [118, 136, 30, 9, 0]]) blob(x, y, a, b, '#7a3a28', t); blob(M, 24, 34, 9, '#fff4ea'); q.strokeStyle = '#6b2d1e'; q.lineWidth = 3; q.beginPath(); q.moveTo(64, 98); q.quadraticCurveTo(100, 90, 142, 97); q.stroke(); });
  else if (name === 'Jupiter') ball(M, M, 92, [[0, '#a98f7a'], [0.12, '#d9c3a4'], [0.22, '#efe2c8'], [0.32, '#b5714a'], [0.4, '#d9a06f'], [0.47, '#f6ead3'], [0.55, '#f3dfbd'], [0.6, '#a9603c'], [0.68, '#d08f60'], [0.76, '#ecd9b8'], [0.88, '#b98f70'], [1, '#8d7564']], () => { for (let i = 0; i < 70; ++i) blob(200 * r(), 20 + 160 * r(), 8 + 26 * r(), 1 + 2 * r(), r() < 0.5 ? '#ffffff38' : '#7a3f2538', (r() - 0.5) * 0.12); blob(132, 126, 21, 12, '#f4dfc2'); blob(132, 126, 17, 9, '#c8472b'); blob(130, 125, 9, 4, '#e07a52'); });
  else if (name === 'Saturn') { const ring = (front) => { q.save(); q.translate(M, M); q.rotate(-0.34); q.beginPath(); q.rect(-110, front ? 0 : -110, 220, 110); q.clip(); for (const [a, w, col] of [[92, 9, '#cdb78f'], [80, 13, '#efdcb2'], [66, 9, '#a08a66'], [55, 4, '#6d5f49']]) { q.strokeStyle = col; q.lineWidth = w; q.beginPath(); q.ellipse(0, 0, a, a * 0.29, 0, 0, TAU); q.stroke(); } q.restore(); }; ring(false); ball(M, M, 47, [[0, '#b99a68'], [0.25, '#ecd29a'], [0.45, '#f6e6bd'], [0.62, '#dcb979'], [0.8, '#eed7a4'], [1, '#a98b5c']]); ring(true); }
  else if (name === 'Uranus') { ball(M, M, 74, [[0, '#c9f4f2'], [0.5, '#9fe3e4'], [1, '#6fc3cb']], () => blob(84, 80, 50, 44, '#d6fbf622')); q.strokeStyle = '#e8ffff66'; q.lineWidth = 1.6; q.save(); q.translate(M, M); q.rotate(1.35); q.beginPath(); q.ellipse(0, 0, 97, 22, 0, 0, TAU); q.stroke(); q.restore(); }
  else if (name === 'Neptune') ball(M, M, 82, [[0, '#6f9dff'], [0.4, '#2f62e0'], [0.7, '#2450c8'], [1, '#1a3a9b']], () => { for (let i = 0; i < 24; ++i) blob(200 * r(), 30 + 140 * r(), 16 + 30 * r(), 1.5 + 2 * r(), r() < 0.5 ? '#9fc0ff44' : '#12277544', 0.08); blob(82, 110, 21, 11, '#122a78', 0.12); blob(84, 124, 24, 3, '#ffffffcc', 0.1); blob(128, 74, 16, 2.4, '#ffffffa0', -0.1); blob(122, 146, 7, 4, '#ffffff99'); });
  else if (name === 'Pluto') ball(M, M, 72, [[0, '#8f6a52'], [0.35, '#c9a583'], [0.75, '#d9bd9c'], [1, '#7a4d38']], () => { blob(70, 128, 40, 15, '#5b2f22', -0.1); q.fillStyle = '#fdf3e2'; q.beginPath(); q.moveTo(112, 150); q.bezierCurveTo(66, 116, 84, 84, 110, 104); q.bezierCurveTo(134, 82, 158, 108, 112, 150); q.fill(); for (let i = 0; i < 18; ++i) { const a = 1.5 + 4 * r(); blob(40 + 110 * r(), 40 + 70 * r(), a, a, '#7c573f88'); } });
  else if (name === 'Heliopause') { for (let i = 9; i > 0; --i) { q.globalAlpha = 0.16; q.fillStyle = ['#ff8a4a', '#ffb45a', '#ffe08a'][i % 3]; q.beginPath(); q.ellipse(66 - i * 5, M, 24 + i * 11, 18 + i * 9.5, 0, 0, TAU); q.fill(); } q.globalAlpha = 1; q.strokeStyle = '#8fb4ff'; for (let i = 0; i < 7; ++i) { q.globalAlpha = 0.85 - i * 0.11; q.lineWidth = 3.4 - i * 0.3; q.beginPath(); q.ellipse(40 - i * 4, M, 110 + i * 8, 92 + i * 9, 0, -1.25, 1.25); q.stroke(); } q.globalAlpha = 1; blob(66, M, 5, 5, '#fffbe6'); lit(q, glowOf([[0, '#fff3c0'], [1, '#ffcf6a00']]), 66, M, 34, 1); }
  else { q.save(); q.translate(20, -30); q.rotate(0.24); for (const [x, w, a, col] of [[70, 22, 0.32, '#c98a5a'], [104, 15, 0.4, '#8fae7a'], [128, 24, 0.24, '#b0715f'], [36, 16, 0.18, '#7d8fb8']]) { q.globalAlpha = a; q.fillStyle = wash(q, x - w / 2, 0, x + w / 2, 0, [[0, '#00000000'], [0.5, col], [1, '#00000000']]); q.fillRect(x - w / 2, -40, w, 330); } q.restore(); q.globalAlpha = 1; q.fillStyle = '#cfe4ff'; q.fillRect(112, 104, 3, 3); }
  return q.getImageData(0, 0, SIZE, SIZE).data;
}

class HelioScene {
  constructor () { this.clock = 0; this.views = {}; this.line = 0; this.last = null; this.bits = []; this.loud = 0; this.photo = document.createElement('canvas'); this.photo.width = SIZE * 2; this.photo.height = SIZE; const q = this.p = this.photo.getContext('2d'); q.fillStyle = '#05050d'; q.fillRect(0, 0, SIZE * 2, SIZE); this.dice = dice(19); this.owed = 0; this.dots = []; this.sun = glowOf([[0, '#fffdf2'], [0.1, '#fff0b8ee'], [0.35, '#ffd98444'], [1, '#ffd98400']], 256); this.primed = false; }
  back (q, W, H, floor) {
    this.W = W; this.H = H; this.floor = floor; const small = this.small = W < 620, r = dice(40);
    q.fillStyle = wash(q, 0, 0, W, H, [[0, '#04040b'], [0.55, '#0a0c24'], [1, '#141a4a']]); q.fillRect(0, 0, W, H);
    const mist = ['#8fa4ff', '#ffc9a0', '#c9d4ff'].map(c => glowOf([[0, c + '55'], [0.5, c + '22'], [1, c + '00']])); q.save(); q.translate(W * 0.12, H * 0.98); q.rotate(-0.42); q.scale(1, 0.34); for (let i = 0; i < 70; ++i) lit(q, mist[i % 3], W * 1.1 * r(), (r() - 0.5) * 260, 60 + 150 * r(), 0.1 + 0.16 * r()); q.restore();
    for (let i = 0; i < W * H / 2600; ++i) { q.globalAlpha = 0.15 + 0.85 * r() ** 3; q.fillStyle = r() < 0.15 ? '#ffd9b0' : '#ffffff'; const s = 0.7 + 1.5 * r() ** 4; q.fillRect(r() * W, r() * H, s, s); } q.globalAlpha = 1;
    const side = this.side = Math.round(small ? Math.min(W * 0.62, floor - H * 0.36) : Math.min(floor - 120, W * 0.37)), x = this.x = Math.round(small ? W - side - 16 : W * 0.95 - side), y = this.y = Math.round(small ? floor - side - 44 : 92);
    q.fillStyle = '#eef0fa'; q.fillRect(x - 7, y - 7, side + 14, side + 14); q.fillStyle = '#05050d'; q.fillRect(x, y, side, side);
  }
  place (b) { return PLACES.find(p => b > p[0])[1]; }
  /** One line of the photograph: as many dots as the sound had in that time, in as many shades. */
  scan (row, look, name) {
    const { p } = this, data = this.views[name] ??= view(name), y = this.line, r = this.dice, n = Math.min(SIZE, Math.max(2, row.length)), levels = Math.max(1, Math.round(2 ** Math.min(8, look.bits)) - 1), out = [];
    if (look.lost && this.last && ! look.stuck) out.push(...this.last);
    else for (let j = 0; j < n; ++j) {
      const a = row[Math.floor(j * row.length / n)] || 0, at = 4 * (Math.min(SIZE - 1, y) * SIZE + Math.min(SIZE - 1, Math.floor((j + 0.5) / n * SIZE))), c = [0, 1, 2].map(i => { const v = look.stuck ? 128 + 127 * Math.sign(a) * Math.min(1, Math.abs(a) * 3) : data[at + i] * (1 + 0.85 * a) + 34 * a; return Math.round(clamp(v / 255, 0, 1) * levels) / levels * 255; }); out.push(c);
    }
    for (let i = 0; i < Math.min(12, look.bad || 0) * (this.first ? 0 : 1); ++i) out[Math.floor(r() * out.length)] = r() < 0.5 ? [255, 255, 255] : r() < 0.5 ? [0, 0, 0] : [255, 106, 61];
    if (! look.lost) this.last = out; const w = SIZE * 2 / out.length; out.forEach((c, j) => { p.fillStyle = `rgb(${c[0] | 0} ${c[1] | 0} ${c[2] | 0})`; p.fillRect(Math.floor(j * w), y, Math.ceil(w) + 1, 2); }); this.line = (y + 2) % SIZE;
  }
  draw (g, look, s) {
    const { W, H, floor, x, y, side, small } = this, now = s.now; this.clock += s.dt; const t = this.clock, name = this.place(look.budget), per = clamp(Math.round(look.rate * 0.0174), 2, SIZE);
    if (! this.primed || this.name !== name) { if (! this.primed) { this.line = 0; const quiet = { ...look, lost: false, bad: 0, stuck: false }; for (let i = 0; i < SIZE / 2; ++i) this.scan(Array.from({ length: per }, (_, j) => 0.16 * Math.sin(j * 0.7 + i * 1.9)), quiet, name); this.primed = true; } this.name = name; }
    // the dots of the last moment, cut into lines
    this.dots.push(...(look.row || [])); let guard = 0; while (this.dots.length >= per && guard++ < 8) this.scan(this.dots.splice(0, per), look, name); if (this.dots.length > per * 6) this.dots.length = 0;
    for (const e of s.events) if (e.k === 'hit') this.loud = Math.min(1, this.loud + e.v); this.loud *= Math.exp(-s.dt * 3);
    g.imageSmoothingEnabled = false; g.drawImage(this.photo, x, y, side, side); g.imageSmoothingEnabled = true;
    g.fillStyle = '#05050dcc'; for (let j = 1; j < 6; ++j) for (let i = 1; i < 6; ++i) g.fillRect(x + side * i / 6 - 1.5, y + side * j / 6 - 1.5, 3, 3);            // the marks that Voyager's cameras had in every picture
    const ly = y + this.line / SIZE * side; g.fillStyle = '#ffffff'; g.globalAlpha = 0.85; g.fillRect(x, ly, side, 2); g.globalAlpha = 0.2; g.fillRect(x, ly, side, Math.min(14, y + side - ly)); g.globalAlpha = 1;
    g.fillStyle = '#eef0fa'; g.font = '500 15px Figtree, system-ui, sans-serif'; g.textBaseline = 'top'; const cap = look.stuck ? 'Stuck' : name === 'Beyond' ? 'Past the edge' : name, dots = Math.round(look.rate).toLocaleString('en-US'); g.fillText(small ? `${cap}, ${dots} dots a second` : `${cap}: ${dots} dots a second, ${look.bits.toFixed(1)} bits each`, x - 6, y + side + 13);
    // the sun gets smaller behind it
    const far = now.distance ?? 0.4, sx = W * (small ? 0.12 : 0.07), sy = H * (small ? 0.42 : 0.5); g.globalCompositeOperation = 'lighter'; lit(g, this.sun, sx, sy, blend(210, 26, far ** 0.7), 1); g.globalCompositeOperation = 'source-over';
    const k = (small ? 0.62 : clamp(W / 1200, 0.72, 1.2)) * blend(1.12, 0.66, far), px = W * (small ? 0.2 : 0.29) + 7 * Math.sin(t * 0.31), py = (small ? floor - side * 0.45 : H * 0.58) + 8 * Math.sin(t * 0.23 + 1), turn = -0.12 + 0.05 * Math.sin(t * 0.17);
    // its signal: as thick with dots as the sound is
    const count = clamp(Math.log2(look.budget / 900) * 2.1, 1, 20), ax = px + 44 * k, ay = py - 40 * k; this.owed += s.dt * count * 1.6 * (0.35 + 0.9 * Math.min(1, look.level * 4)); while (this.owed > 1) { this.owed -= 1; this.bits.push({ t: 0, bad: Math.random() < clamp((look.bad || 0) / 14, 0, 0.6), w: Math.random() * TAU }); }
    for (const b of this.bits) { b.t += s.dt * 0.85; const u = b.t, bx = blend(ax, x - 10, u), by = blend(ay, blend(y + side * 0.5, ly, 0.6), u) - Math.sin(u * Math.PI) * 26 + Math.sin(b.w + u * 9) * 3, sz = blend(2.2, 5, u) * (small ? 0.8 : 1); g.globalAlpha = clamp(Math.min(u * 8, (1 - u) * 8), 0, 1); g.fillStyle = b.bad ? '#ff6a3d' : '#ffe7a8'; g.fillRect(bx - sz / 2, by - sz / 2, sz, sz); } g.globalAlpha = 1; this.bits = this.bits.filter(b => b.t < 1 && this.bits.length < 220);
    this.probe(g, px, py, k, turn, look);
  }
  probe (g, x, y, k, turn, look) {
    g.save(); g.translate(x, y); g.rotate(turn); g.scale(k, k); g.lineCap = 'round'; g.lineJoin = 'round';
    const bar = (a, b, c, d, w, col) => { g.strokeStyle = col; g.lineWidth = w; g.beginPath(); g.moveTo(a, b); g.lineTo(c, d); g.stroke(); };
    // the long boom, with its zigzag
    for (const o of [-4, 4]) bar(-20, 34 + o, -196, 128 + o * 0.7, 1.6, '#aeb6d6'); for (let i = 0; i < 15; ++i) { const a = i / 15, b = (i + 1) / 15; bar(blend(-20, -196, a), blend(34, 128, a) + (i % 2 ? 4 : -4), blend(-20, -196, b), blend(34, 128, b) + (i % 2 ? -4 : 4), 1, '#8890b4'); }
    g.fillStyle = '#dfe4f5'; g.fillRect(-206, 122, 14, 12); g.fillRect(-128, 84, 9, 10);
    // the camera arm, and the power packs
    bar(14, 32, 96, 74, 5, '#8890b4'); g.fillStyle = '#2b3052'; g.fillRect(84, 62, 34, 22); g.fillStyle = '#c9d1ee'; g.fillRect(114, 65, 15, 8); g.fillRect(114, 76, 11, 6);
    bar(-8, 42, -44, 100, 4, '#8890b4'); for (let i = 0; i < 3; ++i) { g.save(); g.translate(-42 - i * 9, 98 + i * 19); g.rotate(0.44); g.fillStyle = '#3a3f63'; g.fillRect(-9, -9, 18, 17); g.fillStyle = '#5b628f'; for (let j = -7; j < 8; j += 4) g.fillRect(j, -9, 1.6, 17); g.restore(); }
    bar(24, 40, 70, 120, 1.6, '#aeb6d6'); bar(24, 40, 118, 118, 1.6, '#aeb6d6');
    // the body, wrapped in foil, with the golden record
    g.fillStyle = wash(g, -34, 10, 34, 56, [[0, '#8f6a24'], [0.35, '#f0c763'], [0.6, '#b98a33'], [1, '#5f4417']]); g.beginPath(); g.moveTo(-36, 22); g.lineTo(-24, 12); g.lineTo(26, 12); g.lineTo(38, 22); g.lineTo(38, 44); g.lineTo(26, 54); g.lineTo(-24, 54); g.lineTo(-36, 44); g.fill(); g.strokeStyle = '#00000038'; g.lineWidth = 1; for (const a of [-24, -4, 12, 26]) { g.beginPath(); g.moveTo(a, 12); g.lineTo(a, 54); g.stroke(); }
    g.fillStyle = '#ffe28a'; g.beginPath(); g.ellipse(4, 34, 11, 12, 0, 0, TAU); g.fill(); g.strokeStyle = '#a87a22'; for (const a of [8, 5, 2]) { g.beginPath(); g.ellipse(4, 34, a, a * 1.09, 0, 0, TAU); g.stroke(); }
    // the dish
    g.save(); g.translate(8, -16); g.rotate(0.62); g.fillStyle = '#7f88ad'; g.beginPath(); g.ellipse(0, 5, 66, 27, 0, 0, TAU); g.fill(); const d = g.createRadialGradient(-18, -8, 4, 0, 0, 68); d.addColorStop(0, '#ffffff'); d.addColorStop(0.6, '#dfe4f3'); d.addColorStop(1, '#a4adcd'); g.fillStyle = d; g.beginPath(); g.ellipse(0, 0, 66, 25, 0, 0, TAU); g.fill(); g.strokeStyle = '#ffffff'; g.lineWidth = 1.6; g.stroke(); g.fillStyle = '#c3cae2'; g.beginPath(); g.ellipse(0, 4, 40, 13, 0, 0, TAU); g.fill();
    for (const a of [-30, 0, 30]) bar(a, a ? 2 : 14, 0, -40, 1.8, '#8890b4'); g.fillStyle = '#eef0fa'; g.beginPath(); g.ellipse(0, -42, 11, 5, 0, 0, TAU); g.fill(); g.restore();
    const beat = clamp(look.level * 3, 0, 1); lit(g, this.sun, 46, -48, 30 + 26 * beat, 0.35 + 0.5 * beat); if (look.stuck) { g.fillStyle = Math.sin(this.clock * 22) > 0 ? '#ff6a3d' : '#5b1a12'; g.beginPath(); g.arc(-28, 28, 4.5, 0, TAU); g.fill(); }
    g.restore();
  }
}

globalThis.SCENES = { fault: FaultScene, porch: PorchScene, helio: HelioScene };
}
