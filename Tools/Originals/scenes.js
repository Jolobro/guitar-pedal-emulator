// The four living pictures. Each one draws what its pedal's engine reports, so what moves is what you hear.
// back(q, W, H, floor, font) paints what stands still, once per size. draw(g, look, s) paints the rest, every frame.
{
const TAU = Math.PI * 2, clamp = (x, a, b) => Math.min(b, Math.max(a, x)), blend = (a, b, t) => a + (b - a) * t;
const dice = seed => () => (seed = (seed * 16807) % 2147483647) / 2147483647;
const wash = (q, x0, y0, x1, y1, stops) => { const s = q.createLinearGradient(x0, y0, x1, y1); stops.forEach(([p, c]) => s.addColorStop(p, c)); return s; };
const glowOf = (stops, size = 128) => { const c = document.createElement('canvas'); c.width = c.height = size; const q = c.getContext('2d'), s = q.createRadialGradient(size / 2, size / 2, 1, size / 2, size / 2, size / 2); stops.forEach(([p, v]) => s.addColorStop(p, v)); q.fillStyle = s; q.fillRect(0, 0, size, size); return c; };
const lit = (g, image, x, y, r, a) => { if (a <= 0.004 || r <= 0) return; g.globalAlpha = Math.min(1, a); g.drawImage(image, x - r, y - r, 2 * r, 2 * r); g.globalAlpha = 1; };

/* ------------------------------------------------ Thin Ice: a frozen lake at dusk */
class IceScene {
  constructor () { this.rings = []; this.cracks = []; this.dice = dice(77); this.stone = 0.08; this.glow = glowOf([[0, '#d8f8ffcc'], [0.4, '#9fe0f566'], [1, '#9fe0f500']]); }
  at (x, z) { const p = 1 / (1 + 3.4 * Math.max(-0.16, z)); return [this.W / 2 + x * this.W * 0.86 * p, this.hz + (this.H - this.hz) * p, p]; }
  split (x, z, size) {                                          // a crack: a few jagged arms, each with twigs
    const r = this.dice, arms = [], from = r() * TAU, n = 2 + Math.floor(r() * 2);
    const arm = (x, z, way, length, deep) => { const line = [[x, z]]; let a = way; for (let i = 0; i < length; ++i) { a += (r() - 0.5) * 1.1; const s = 0.03 + 0.05 * r(); x += Math.cos(a) * s * 1.6; z += Math.sin(a) * s; if (z < -0.12) break; line.push([x, z]); if (deep && r() < 0.3) arm(x, z, a + (r() < 0.5 ? -1 : 1) * (0.5 + 0.6 * r()), 2 + r() * 5, false); } arms.push(line); };
    for (let i = 0; i < n; ++i) arm(x, z, from + i * TAU / n + (r() - 0.5) * 0.6, 5 + size * 10, true);
    return arms;
  }
  trace (g, arms, part, thick) {
    for (const line of arms) { const n = Math.max(1, Math.ceil((line.length - 1) * part)); g.beginPath(); let p = 1; line.slice(0, n + 1).forEach(([x, z], i) => { const [sx, sy, sp] = this.at(x, z); p = sp; i ? g.lineTo(sx, sy) : g.moveTo(sx, sy); }); g.lineWidth = Math.max(0.6, thick * p); g.stroke(); }
  }
  keep (c) {
    let x1 = 1e9, y1 = 1e9, x2 = -1e9, y2 = -1e9; for (const line of c.arms) for (const [x, z] of line) { const [a, b] = this.at(x, z); x1 = Math.min(x1, a); x2 = Math.max(x2, a); y1 = Math.min(y1, b); y2 = Math.max(y2, b); }
    x1 = Math.max(-4, Math.floor(x1 - 4)); y1 = Math.max(0, Math.floor(y1 - 4)); x2 = Math.min(this.W + 4, x2 + 4); y2 = Math.min(this.H + 4, y2 + 4); const w = Math.ceil(x2 - x1), h = Math.ceil(y2 - y1); if (w < 2 || h < 2) return null;
    const image = document.createElement('canvas'), q = image.getContext('2d'); image.width = w * 1.5; image.height = h * 1.5; q.scale(1.5, 1.5); q.translate(-x1, -y1); q.strokeStyle = '#fff'; q.lineCap = 'round'; this.trace(q, c.arms, 1, 1.2 + 1.7 * c.v); return { image, x: x1, y: y1, w, h };
  }
  back (q, W, H, floor) {
    for (const c of this.cracks) c.picture = null;
    this.W = W; this.H = H; const small = W < 620, hz = this.hz = Math.round(H * (small ? 0.53 : 0.45)), r = dice(5);
    q.fillStyle = wash(q, 0, 0, 0, hz, [[0, '#132b44'], [0.5, '#35587a'], [0.8, '#b98a98'], [1, '#f6c3a2']]); q.fillRect(0, 0, W, hz + 1);
    for (let i = 0; i < W / 12; ++i) { q.globalAlpha = 0.15 + 0.5 * r(); q.fillStyle = '#fff'; q.fillRect(r() * W, r() * hz * 0.5, 1.2, 1.2); } q.globalAlpha = 1;
    const ridge = (h, w, p, c, snow) => {
      const y = x => hz - h * (0.42 + 0.34 * Math.sin(x / w + p) + 0.2 * Math.sin(x / w * 2.3 + p * 2) + 0.08 * Math.sin(x / w * 7.1 + p));
      q.fillStyle = c; q.beginPath(); q.moveTo(0, hz); for (let x = 0; x <= W + 6; x += 6) q.lineTo(x, y(x)); q.lineTo(W, hz); q.fill();
      if (snow) { q.fillStyle = snow; q.beginPath(); for (let x = 0; x <= W + 6; x += 6) q.lineTo(x, y(x)); for (let x = W + 6; x >= 0; x -= 6) q.lineTo(x, Math.min(hz, y(x) + h * (0.1 + 0.09 * Math.sin(x / 9) + 0.06 * Math.sin(x / 3.7)))); q.fill(); }
    };
    ridge(hz * (small ? 0.24 : 0.36), 190, 0.6, '#6f87a0', '#d9e6ee'); ridge(hz * (small ? 0.14 : 0.2), 120, 3.3, '#3d5d77', '#a9c3d3');
    q.fillStyle = '#123247'; for (let x = -4; x < W + 8; x += 5 + 6 * r()) { const h = 7 + 15 * r() * (0.55 + 0.45 * Math.sin(x / 90)); q.beginPath(); q.moveTo(x - 4.5, hz + 1); q.lineTo(x, hz - h); q.lineTo(x + 4.5, hz + 1); q.fill(); }
    q.fillRect(0, hz - 2, W, 4);
    q.fillStyle = wash(q, 0, hz, 0, H, [[0, '#d5e4ea'], [0.08, '#94bccb'], [0.32, '#3f7c98'], [0.7, '#174660'], [1, '#0d2b3f']]); q.fillRect(0, hz + 1, W, H - hz);
    const sun = q.createRadialGradient(W * 0.6, hz, 4, W * 0.6, hz, W * 0.42); sun.addColorStop(0, '#ffc79e99'); sun.addColorStop(1, '#ffc79e00'); q.save(); q.beginPath(); q.rect(0, hz + 1, W, H); q.clip(); q.translate(0, hz); q.scale(1, 0.34); q.translate(0, -hz); q.fillStyle = sun; q.fillRect(0, hz, W, H * 3); q.restore();
    q.strokeStyle = '#fff'; for (let i = 0; i < 120; ++i) { const z = r() ** 0.6 * 1.6, [x, y, p] = this.at(r() * 3 - 1.5, z); q.globalAlpha = 0.05 + 0.1 * r(); q.lineWidth = 1 + 2 * p * r(); q.beginPath(); q.moveTo(x, y); q.lineTo(x + (40 + 240 * r()) * p, y + (r() - 0.5) * 5 * p); q.stroke(); }
    q.globalAlpha = 0.24; for (const [x, z] of [[-0.75, 0.25], [0.7, 0.5], [0.1, 1.1]]) this.trace(q, this.split(x, z, 0.5), 1, 1.6); q.globalAlpha = 1;
    const x = W * (W < 620 ? 0.8 : 0.79), y = hz + 7, s = W < 620 ? 0.8 : 1.1;                    // a fishing hut, with somebody in
    q.save(); q.translate(x, y); q.scale(s, s); q.fillStyle = '#3a1d1c'; q.fillRect(-17, -24, 34, 24); q.fillStyle = '#f2f7fa'; q.beginPath(); q.moveTo(-22, -22); q.lineTo(0, -39); q.lineTo(22, -22); q.lineTo(18, -21); q.lineTo(0, -34); q.lineTo(-18, -21); q.fill(); q.fillStyle = '#3a1d1c'; q.beginPath(); q.moveTo(-17, -23); q.lineTo(0, -34); q.lineTo(17, -23); q.fill();
    q.fillStyle = '#ffd98a'; q.fillRect(-10, -17, 9, 9); q.fillStyle = '#5c302c'; q.fillRect(4, -16, 8, 16); q.restore(); lit(q, glowOf([[0, '#ffc97acc'], [1, '#ffc97a00']]), x - 6 * s, y - 12 * s, 34 * s, 0.6);
    const f = this.frost = document.createElement('canvas'); f.width = W; f.height = H; const e = f.getContext('2d'), v = e.createRadialGradient(W / 2, H * 0.6, Math.min(W, H) * 0.2, W / 2, H * 0.6, Math.max(W, H) * 0.68); v.addColorStop(0, '#eafaff00'); v.addColorStop(1, '#eafaffb8'); e.fillStyle = v; e.fillRect(0, 0, W, H); e.strokeStyle = '#ffffff';
    for (let i = 0; i < 70; ++i) { const side = Math.floor(r() * 3); let x = side === 0 ? 0 : side === 1 ? W : r() * W, y = side < 2 ? H * (0.35 + 0.65 * r()) : H, a = side === 0 ? (r() - 0.5) * 1.6 : side === 1 ? Math.PI + (r() - 0.5) * 1.6 : -Math.PI / 2 + (r() - 0.5) * 1.6; e.globalAlpha = 0.25 + 0.4 * r(); e.lineWidth = 1; for (let k = 0; k < 9; ++k) { const l = 7 + 8 * r(), nx = x + Math.cos(a) * l, ny = y + Math.sin(a) * l; e.beginPath(); e.moveTo(x, y); e.lineTo(nx, ny); for (const b of [-1.05, 1.05]) { e.moveTo(nx, ny); e.lineTo(nx + Math.cos(a + b) * l * 0.9 * (1 - k / 10), ny + Math.sin(a + b) * l * 0.9 * (1 - k / 10)); } e.stroke(); x = nx; y = ny; } }
  }
  draw (g, look, s) {
    const r = this.dice, still = look.frozen || 0;
    for (const e of s.events) {
      if (e.k === 'hit') this.rings.push({ x: -0.12 + 0.24 * r(), z: 0.16 + 0.1 * r(), age: 0, v: 0.45 + 0.55 * e.v, life: 2.6, far: 1 });
      else if (e.k === 'stone') { if (e.x === 0) this.stone = 0.1; else this.stone += 0.13 + 0.1 * e.v; this.rings.push({ x: 0.05 + e.x * 0.62, z: this.stone, age: 0, v: 0.5 + 0.5 * e.v, life: 1.5, far: 0.6 }); }
      else this.cracks.push({ arms: this.split((e.x || 0) * 0.72, 0.1 + 0.6 * r(), e.v), age: 0, v: e.v });
    }
    if (this.rings.length > 26) this.rings.splice(0, this.rings.length - 26); while (this.cracks.length > 12) this.cracks.shift();
    lit(g, this.glow, this.W / 2, this.hz + (this.H - this.hz) * 0.6, this.W * 0.5, (look.loud || 0) * 2.6);
    const run = s.dt * (1 - still * 0.97);
    g.save(); g.beginPath(); g.rect(0, this.hz + 2, this.W, this.H); g.clip(); g.strokeStyle = '#fff';
    for (const c of this.cracks) { c.age += run; g.globalAlpha = 0.75 * clamp(1 - c.age / 8, 0, 1) ** 1.6 + 0.25 * clamp(1 - c.age, 0, 1); if (c.age < 0.22) this.trace(g, c.arms, clamp(c.age / 0.22, 0.05, 1), 1.2 + 1.7 * c.v); else { const p = c.picture ??= this.keep(c); if (p) g.drawImage(p.image, p.x, p.y, p.w, p.h); } }
    this.cracks = this.cracks.filter(c => c.age < 8);
    const chirp = s.now.chirp ?? 0.8;
    for (const o of this.rings) {
      o.age += run; const fade = clamp(1 - o.age / o.life, 0, 1) ** 1.4 * o.v, N = o.far < 1 ? 4 : 7; if (fade < 0.03) continue;
      for (let i = 0; i < N; ++i) {                             // white: high notes, way ahead. blue: low notes
        const t = i / (N - 1), R = 0.7 * o.far * (0.16 ** (t * 0.6)) ** (chirp * 1.6) * o.age + 0.004, [x, , p] = this.at(o.x, o.z), y1 = this.at(o.x, o.z - R / 3.1)[1], y2 = this.at(o.x, o.z + R / 3.1)[1];
        g.globalAlpha = fade * (0.95 - 0.3 * t); g.strokeStyle = `rgb(${blend(255, 64, t)} ${blend(255, 178, t)} ${blend(255, 255, t)})`; g.lineWidth = Math.max(0.7, (3 - 1.2 * t) * p * 1.25);
        g.beginPath(); g.ellipse(x, (y1 + y2) / 2, R * this.W * 0.86 * p, (y1 - y2) / 2, 0, 0, TAU); g.stroke();
      }
    }
    this.rings = this.rings.filter(o => o.age < o.life); g.restore(); g.globalAlpha = 1;
    if (still > 0.01) { g.globalAlpha = still; g.drawImage(this.frost, 0, 0, this.W, this.H); g.globalAlpha = 1; }
  }
}

/* ------------------------------------------------ Murmuration: starlings over a marsh */
class FlockScene {
  constructor () { this.trail = []; this.clock = 0; this.sun = glowOf([[0, '#fff6c8'], [0.16, '#ffe79ecc'], [0.45, '#ffb45f55'], [1, '#ff8a4a00']], 256); }
  back (q, W, H, floor) {
    this.W = W; this.H = H; const r = dice(9), hz = this.hz = Math.round(Math.min(floor - 34, H * 0.8));
    q.fillStyle = wash(q, 0, 0, 0, hz, [[0, '#38203a'], [0.34, '#7c3454'], [0.66, '#dd6552'], [0.88, '#ffae62'], [1, '#ffd98c']]); q.fillRect(0, 0, W, hz + 1);
    const sx = W * (W < 620 ? 0.72 : 0.68), sy = hz - 22; this.at = [sx, sy]; lit(q, this.sun, sx, sy, Math.min(W * 0.46, 330), 1); q.fillStyle = '#fff4c4'; q.beginPath(); q.arc(sx, sy, 27, 0, TAU); q.fill();
    for (let i = 0; i < 26; ++i) { const y = hz * (0.36 + 0.58 * r()), w = W * (0.1 + 0.34 * r()), x = r() * W - w / 2; q.globalAlpha = 0.1 + 0.2 * r(); q.fillStyle = r() < 0.5 ? '#5b2747' : '#ffd6a0'; q.beginPath(); q.ellipse(x + w / 2, y, w / 2, 1.6 + 3.5 * r(), 0, 0, TAU); q.fill(); } q.globalAlpha = 1;
    q.fillStyle = '#4b2140'; q.beginPath(); q.moveTo(0, hz + 2); for (let x = 0; x <= W + 8; x += 8) q.lineTo(x, hz - 5 - 4 * Math.sin(x / 130) - 3 * Math.sin(x / 41)); q.lineTo(W, hz + 2); q.fill();
    q.fillStyle = wash(q, 0, hz, 0, H, [[0, '#f0905c'], [0.25, '#a8475a'], [1, '#2d1630']]); q.fillRect(0, hz + 1, W, H - hz);
    for (let i = 0; i < 46; ++i) { const t = r(), y = hz + 3 + t * t * (H - hz) * 0.9, w = (10 + 90 * r()) * (0.4 + t); q.globalAlpha = 0.55 * (1 - t); q.fillStyle = '#ffe7a6'; q.fillRect(sx - w / 2 + (r() - 0.5) * 34 * (1 + 2 * t), y, w, 1.2 + 1.6 * t); } q.globalAlpha = 1;
    q.lineCap = 'round'; const reeds = (from, to, n, tall) => { for (let i = 0; i < n; ++i) { const x = blend(from, to, r()), h = tall * (0.4 + 0.6 * r()), lean = (r() - 0.5) * 26; q.strokeStyle = r() < 0.5 ? '#200f22' : '#2d1630'; q.lineWidth = 1.2 + 1.6 * r(); q.beginPath(); q.moveTo(x, H); q.quadraticCurveTo(x + lean * 0.2, H - h * 0.6, x + lean, H - h); q.stroke(); if (r() < 0.3) { q.lineWidth = 5; q.beginPath(); q.moveTo(x + lean * 0.86, H - h * 0.93); q.lineTo(x + lean * 1.02, H - h * 1.05); q.stroke(); } } };
    reeds(-10, W * 0.24, W / 9, H * 0.3); reeds(W * 0.8, W + 10, W / 12, H * 0.27); reeds(0, W, W / 9, H - floor + 14);
  }
  bird (g, x, y, k, dx, dy, flap, colour, wide = 1) {
    const l = Math.hypot(dx, dy) || 1, ux = dx / l, uy = dy / l, lift = flap * 0.62, w = 8.2 * k * wide;
    g.strokeStyle = colour; g.lineWidth = Math.max(1, 1.7 * k); g.beginPath();
    g.moveTo(x - ux * 2.6 * k, y - uy * 2.6 * k); g.lineTo(x + ux * 2.9 * k, y + uy * 2.9 * k);
    for (const side of [-1, 1]) { const px = -uy * side, py = ux * side; g.moveTo(x + ux * k, y + uy * k); g.quadraticCurveTo(x + px * w * 0.55 + ux * 1.6 * k, y + py * w * 0.55 - (0.35 + lift) * w * 0.7, x + px * w - ux * 3 * k, y + py * w * 0.8 - lift * w * 0.8 + 1.4 * k); } g.stroke();
  }
  draw (g, look, s) {
    this.clock += s.dt; const { W, hz } = this, size = clamp(W / 900, 0.72, 1.25), top = W < 620 ? 0.7 : 0.52;
    const place = (x, y, z) => { const p = 1 / (1.25 + 0.42 * z); return [W * 0.5 + x * Math.min(W * 0.36, 460) * p * 1.15, hz * top - y * hz * 0.36 * p, p * 1.25]; };
    const p = look.p, v = look.v, spots = [];
    for (let i = 0; i < look.shown.length; ++i) spots.push(look.shown[i] > 0.05 ? place(p[3 * i], p[3 * i + 1], p[3 * i + 2]) : null);
    if (! s.still) { this.trail.push(spots); if (this.trail.length > 16) this.trail.shift(); }
    g.lineCap = 'round'; g.lineWidth = 1.1; g.strokeStyle = '#2a1128';
    for (let k = 1; k < this.trail.length; ++k) { g.globalAlpha = 0.02 + 0.2 * k / this.trail.length; g.beginPath(); this.trail[k].forEach((a, i) => { const b = this.trail[k - 1][i]; if (a && b && Math.abs(a[0] - b[0]) < 90) { g.moveTo(b[0], b[1]); g.lineTo(a[0], a[1]); } }); g.stroke(); }
    const order = spots.map((_, i) => i).filter(i => spots[i]).sort((a, b) => p[3 * b + 2] - p[3 * a + 2]);
    for (const i of order) { const [x, y, k] = spots[i], sings = look.sing[i], fear = look.fear[i]; g.globalAlpha = Math.min(1, look.shown[i]) * clamp(0.5 + 0.55 * k, 0, 1); this.bird(g, x, y, k * 1.18 * size * (look.shown.filter(q => q > 0.5).length < 3 ? 1.9 : 1), v[3 * i], -v[3 * i + 1] * 0.8, Math.sin(this.clock * (15 + 6 * (i % 5) / 4 + 12 * fear) + i * 1.7), sings > 0.5 ? '#fff3cf' : '#220d22'); }
    g.globalAlpha = 1; const [hx, hy, hk] = place(...look.hawk);
    if (hx < W + 60) this.bird(g, hx, hy, hk * 2.9 * size, this.hx === undefined ? 1 : hx - this.hx, this.hy === undefined ? 0 : hy - this.hy, Math.sin(this.clock * 7) * 0.5, '#8c1230', 1.25);
    this.hx = blend(this.hx ?? hx, hx, 0.4); this.hy = blend(this.hy ?? hy, hy, 0.4);
  }
}

/* ------------------------------------------------ Twelve Clocks: pendulums on a brass beam */
class ClockScene {
  constructor () { this.flash = new Float32Array(12); this.level = new Float32Array(12); this.hand = 1.2; this.glow = glowOf([[0, '#fff8df'], [0.18, '#ffe09acc'], [0.5, '#ffb04e44'], [1, '#ffb04e00']]); }
  back (q, W, H, floor, font) {
    this.W = W; this.H = H; const y = this.beam = Math.round(H * (W < 620 ? 0.47 : 0.4)); this.floor = floor;
    q.fillStyle = wash(q, 0, 0, 0, H, [[0, '#3a1016'], [0.5, '#541a21'], [1, '#33100f']]); q.fillRect(0, 0, W, H);
    q.fillStyle = '#ffd9a0'; q.globalAlpha = 0.055; const c = 56; for (let j = 0; j * c * 0.75 < H + c; ++j) for (let i = -1; i * c < W + c; ++i) { const x = i * c + (j % 2) * c / 2, v = j * c * 0.75; q.beginPath(); q.moveTo(x, v - 25); q.bezierCurveTo(x + 7, v - 12, x + 21, v - 9, x + 9, v + 3); q.bezierCurveTo(x + 17, v + 9, x + 5, v + 15, x, v + 25); q.bezierCurveTo(x - 5, v + 15, x - 17, v + 9, x - 9, v + 3); q.bezierCurveTo(x - 21, v - 9, x - 7, v - 12, x, v - 25); q.fill(); } q.globalAlpha = 1;
    const lamp = q.createRadialGradient(W * 0.5, y, 10, W * 0.5, y, W * 0.62); lamp.addColorStop(0, '#ffcf8a4d'); lamp.addColorStop(1, '#ffcf8a00'); q.fillStyle = lamp; q.fillRect(0, 0, W, H);
    const R = this.R = Math.min((floor - y) * 0.47, W * 0.3), cx = this.cx = W / 2, cy = this.cy = y + (floor - y) * 0.52;   // a big clock on the wall
    q.globalAlpha = 0.34; q.fillStyle = '#2a0a0e'; q.beginPath(); q.arc(cx, cy, R * 1.06, 0, TAU); q.fill(); q.strokeStyle = '#d6a54e'; q.lineWidth = 4; q.stroke(); q.lineWidth = 1.4; q.beginPath(); q.arc(cx, cy, R * 0.72, 0, TAU); q.stroke();
    q.fillStyle = '#e9c27a'; q.textAlign = 'center'; q.textBaseline = 'middle'; q.font = `${Math.round(R * 0.2)}px ${font}`; 'XII I II III IV V VI VII VIII IX X XI'.split(' ').forEach((n, i) => { const a = i / 12 * TAU; q.save(); q.translate(cx + Math.sin(a) * R * 0.88, cy - Math.cos(a) * R * 0.88); q.rotate(a); q.fillText(n, 0, 0); q.restore(); }); q.globalAlpha = 1; q.textAlign = 'start'; q.textBaseline = 'alphabetic';
    q.fillStyle = '#00000055'; q.fillRect(0, y + 12, W, 9); q.fillStyle = wash(q, 0, y - 12, 0, y + 13, [[0, '#8a5a20'], [0.2, '#ffe9b0'], [0.45, '#d9a548'], [1, '#6d4216']]); q.fillRect(0, y - 12, W, 25);
    this.bob = document.createElement('canvas'); this.bob.width = this.bob.height = 96; const b = this.bob.getContext('2d'), m = b.createRadialGradient(36, 32, 3, 48, 48, 46); m.addColorStop(0, '#fff0c2'); m.addColorStop(0.35, '#dba94c'); m.addColorStop(0.85, '#80511c'); m.addColorStop(1, '#5b3710'); b.fillStyle = m; b.beginPath(); b.arc(48, 48, 46, 0, TAU); b.fill(); b.strokeStyle = '#4c2c0c'; b.lineWidth = 2; b.beginPath(); b.arc(48, 48, 32, 0, TAU); b.stroke();
    q.fillStyle = '#3f240a'; for (let i = 0; i < 12; ++i) { q.beginPath(); q.arc(this.x(i), y + 1, 4, 0, TAU); q.fill(); }
  }
  x (i) { const side = this.W < 620 ? 0.075 : 0.09; return this.W * (side + (1 - 2 * side) * i / 11); }
  draw (g, look, s) {
    const { W, beam, floor, cx, cy, R } = this, room = floor - beam - 26, small = W < 620; this.hand += s.dt * 0.55 * (1 - (look.frozen || 0));
    g.strokeStyle = look.frozen > 0.5 ? '#fff3d6' : '#d6a54e'; g.lineCap = 'round'; for (const [a, l, w] of [[this.hand, 0.68, 3], [this.hand / 12 + 4.1, 0.46, 5]]) { g.globalAlpha = 0.5 + 0.4 * (look.frozen || 0); g.lineWidth = w; g.beginPath(); g.moveTo(cx, cy); g.lineTo(cx + Math.sin(a) * R * l, cy - Math.cos(a) * R * l); g.stroke(); } g.globalAlpha = 1;
    const depth = s.now.depth ?? 1;
    for (let i = 11; i >= 0; --i) {
      const x = this.x(i), length = room * (1 - 0.62 * (i / 11) ** 0.8) - 12, a = 0.3 * (0.3 + 0.7 * depth) * Math.sin(look.phase[i]) * (0.75 + 0.5 * i / 11), bx = x + Math.sin(a) * length, by = beam + Math.cos(a) * length, r = (small ? 9 : 17) - (small ? 2.4 : 5) * i / 11;
      const heard = clamp(look.gate[i] * Math.sqrt(look.env[i] * 9) * 0.95, 0, 1.5); this.level[i] += (heard - this.level[i]) * (heard > this.level[i] ? 0.75 : 0.25); if (look.tick[i]) this.flash[i] = 1; this.flash[i] *= Math.exp(-s.dt * 5);
      g.strokeStyle = '#0003'; g.lineWidth = 3; g.beginPath(); g.moveTo(x + 7, beam + 12); g.lineTo(bx + 9, by + 5); g.stroke(); g.strokeStyle = '#e6b95f'; g.lineWidth = small ? 1.4 : 2.2; g.beginPath(); g.moveTo(x, beam + 2); g.lineTo(bx, by); g.stroke();
      const on = this.level[i]; g.globalCompositeOperation = 'lighter'; lit(g, this.glow, bx, by, r * (2.1 + 3.6 * on), 0.95 * on); g.globalCompositeOperation = 'source-over';
      g.drawImage(this.bob, bx - r, by - r, 2 * r, 2 * r); lit(g, this.glow, bx, by, r * 1.35, clamp(on * 1.2, 0, 1));
      if (this.flash[i] > 0.05) { g.globalAlpha = this.flash[i] * clamp(0.12 + on, 0, 0.8); g.strokeStyle = '#ffe9b0'; g.lineWidth = 1.6; g.beginPath(); g.arc(bx, by, r * (1.25 + 1.5 * (1 - this.flash[i])), 0, TAU); g.stroke(); g.globalAlpha = 1; }
    }
  }
}

/* ------------------------------------------------ All Clear: sirens over a town at first light */
const POSTS = [[0.5, 1, 0.3], [0.17, 0.64, 0.38], [0.87, 0.56, 0.39], [0.71, 0.46, 0.44], [0.33, 0.4, 0.45], [0.95, 0.38, 0.46]];   // across, size, how high
class SirenScene {
  constructor () { this.trace = []; this.run = 0; this.glow = glowOf([[0, '#ff5a3ccc'], [0.35, '#ff5a3c55'], [1, '#ff5a3c00']]); }
  back (q, W, H, floor) {
    this.W = W; this.H = H; this.floor = floor; const r = dice(21);
    q.fillStyle = wash(q, 0, 0, 0, floor, [[0, '#86b3bb'], [0.38, '#c9d8bf'], [0.68, '#f8dc97'], [0.9, '#f6a866'], [1, '#ee8a55']]); q.fillRect(0, 0, W, H);
    for (let i = 0; i < 9; ++i) { const y = floor * (0.28 + 0.4 * r()), w = W * (0.16 + 0.26 * r()), x = r() * W; q.globalAlpha = 0.22 + 0.2 * r(); q.fillStyle = '#fff3d2'; for (let k = 0; k < 5; ++k) { q.beginPath(); q.ellipse(x + (r() - 0.5) * w, y + (r() - 0.5) * 9, w * (0.16 + 0.2 * r()), 5 + 7 * r(), 0, 0, TAU); q.fill(); } } q.globalAlpha = 1;
    const row = (base, tall, wide, colour, light) => { let x = -20; while (x < W + 20) { const w = wide * (0.6 + 0.8 * r()), h = tall * (0.45 + 0.55 * r()), y = base - h, kind = r(); q.fillStyle = colour; q.fillRect(x, y, w + 1, H - y); if (kind < 0.55) { q.beginPath(); q.moveTo(x - 3, y + 1); q.lineTo(x + w / 2, y - w * 0.36); q.lineTo(x + w + 3, y + 1); q.fill(); } if (kind > 0.3) { q.fillRect(x + w * 0.68, y - w * 0.36 - 5, Math.max(4, w * 0.13), w * 0.4); } if (light) for (let v = y + 13; v < H; v += 21) for (let u = x + 8; u < x + w - 10; u += 17) if (r() < 0.17) { q.fillStyle = '#ffd98a'; q.fillRect(u, v, 6, 9); } x += w; } };
    row(floor + 6, H * 0.26, 46, '#8a9a97', false); row(floor + 12, H * 0.19, 62, '#546a72', false);
    this.posts = document.createElement('canvas'); this.posts.width = W; this.posts.height = H; row(floor + 26, H * 0.13, 86, '#22343e', true);
  }
  top (k) { const [x, size, high] = POSTS[k], small = this.W < 620; return [this.W * x, this.floor * (high + (small ? 0.27 : 0.1)), size * (small ? 0.72 : 1) * clamp(this.floor / 480, 0.8, 1.15)]; }
  y (hz) { return blend(this.floor * 0.86, this.floor * 0.24, clamp(Math.log2(Math.max(50, hz) / 60) / Math.log2(1400 / 60), 0, 1)); }
  draw (g, look, s) {
    const { W, floor } = this; this.run += s.dt; const loud = look.amp.map(a => clamp(a * 2.1, 0, 1));
    this.trace.push([look.note, look.hz[0], loud[0], this.run]); while (this.trace.length > 2 && this.run - this.trace[0][3] > 5) this.trace.shift();
    // what you play (dots) and where the siren has got to (line), over the last five seconds
    const n = this.trace.length, sx = i => W * (0.985 - 0.2 * 0.97 * (this.run - this.trace[i][3])); let dot = -1; g.lineJoin = g.lineCap = 'round';
    g.fillStyle = '#1d2a30'; for (let i = 0; i < n; ++i) if (this.trace[i][0] && Math.floor(this.trace[i][3] * 16) !== dot) { dot = Math.floor(this.trace[i][3] * 16); g.globalAlpha = 0.7 * (0.25 + 0.75 * i / n); g.beginPath(); g.arc(sx(i), this.y(this.trace[i][0] * 2 ** (s.now.octave || 0)), 2, 0, TAU); g.fill(); }
    g.strokeStyle = '#c42d18'; for (let i = 1; i < n; ++i) { const [, a, v] = this.trace[i - 1], [, b, w] = this.trace[i]; if (v + w < 0.02) continue; g.globalAlpha = clamp(0.25 + (v + w), 0, 1) * (0.2 + 0.8 * i / n); g.lineWidth = 2 + 4 * w; g.beginPath(); g.moveTo(sx(i - 1), this.y(a)); g.lineTo(sx(i), this.y(b)); g.stroke(); } g.globalAlpha = 1;
    for (let k = 5; k >= 0; --k) {
      const shown = look.shown[k]; if (shown < 0.02) continue; const [x, y, m] = this.top(k), v = loud[k] * shown, hz = look.hz[k], turn = Math.cos(look.angle[k]), wide = 0.35 + 0.65 * Math.abs(turn), base = floor + 10;
      g.globalAlpha = shown; const dark = k === 0 ? '#1a2930' : k < 3 ? '#2b3e47' : '#43575e';
      if (v > 0.01) { lit(g, this.glow, x, y, 66 * m * (0.6 + v), 0.75 * v * shown); g.strokeStyle = '#c42d18'; const gap = clamp(34 - 9 * Math.log2(Math.max(60, hz) / 110), 9, 40) * (0.5 + 0.6 * m), at = (this.run * 2.6 + k * 0.3) % 1; for (let i = 0; i < 6; ++i) { const R = (i + at) * gap + 24 * m, a = v * (1 - (i + at) / 6) * shown; g.globalAlpha = a * 0.85; g.lineWidth = 2.4 * m; for (const side of [0, Math.PI]) { g.beginPath(); g.arc(x, y, R, side - 0.5, side + 0.5); g.stroke(); } } g.globalAlpha = shown; }
      g.fillStyle = dark; g.fillRect(x - 3.5 * m, y, 7 * m, base - y); g.beginPath(); g.moveTo(x - 3 * m, y + 62 * m); g.lineTo(x - 20 * m, base); g.lineTo(x - 15 * m, base); g.lineTo(x, y + 74 * m); g.lineTo(x + 15 * m, base); g.lineTo(x + 20 * m, base); g.lineTo(x + 3 * m, y + 62 * m); g.fill();
      for (const side of [-1, 1]) { const w = side * wide; g.fillStyle = dark; g.beginPath(); g.moveTo(x + 6 * m * w, y - 7 * m); g.lineTo(x + 33 * m * w, y - 20 * m); g.lineTo(x + 33 * m * w, y + 20 * m); g.lineTo(x + 6 * m * w, y + 7 * m); g.fill(); g.fillStyle = v > 0.01 ? `rgb(${blend(60, 255, v)} ${blend(74, 96, v)} ${blend(80, 62, v)})` : '#3c4a50'; g.beginPath(); g.ellipse(x + 33 * m * w, y, Math.max(1.5, 5.5 * m * Math.abs(turn) + 2), 20 * m, 0, 0, TAU); g.fill(); }
      g.fillStyle = dark; g.beginPath(); g.roundRect(x - 11 * m, y - 15 * m, 22 * m, 30 * m, 5 * m); g.fill(); g.beginPath(); g.ellipse(x, y - 15 * m, 14 * m, 5 * m, 0, Math.PI, TAU); g.fill();
      g.strokeStyle = '#f8dc97'; g.lineWidth = 1.6 * m; for (let i = 0; i < 3; ++i) { const u = Math.sin((s.still ? 0.4 : this.run * clamp(hz / 90, 0, 7)) + i * TAU / 3); g.globalAlpha = shown * 0.75; g.beginPath(); g.moveTo(x + u * 8 * m, y - 9 * m); g.lineTo(x + u * 8 * m, y + 9 * m); g.stroke(); }
      g.globalAlpha = 1;
    }
  }
}

globalThis.SCENES = { ice: IceScene, flock: FlockScene, clocks: ClockScene, siren: SirenScene };
}
