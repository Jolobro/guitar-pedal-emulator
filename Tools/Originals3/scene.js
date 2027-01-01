// The living picture: a seventies living room at night. It draws what the engine reports, so the wax moves exactly as the gaps do.
// back(q, W, H, floor) paints what stands still, once per size. draw(g, look, s) paints the rest, every frame.
{
const TAU = Math.PI * 2, clamp = (x, a, b) => Math.min(b, Math.max(a, x)), blend = (a, b, t) => a + (b - a) * t;
const dice = seed => () => (seed = (seed * 16807) % 2147483647) / 2147483647;
const wash = (q, x0, y0, x1, y1, stops) => { const s = q.createLinearGradient(x0, y0, x1, y1); stops.forEach(([p, c]) => s.addColorStop(p, c)); return s; };
const glowOf = (stops, size = 128) => { const c = document.createElement('canvas'); c.width = c.height = size; const q = c.getContext('2d'), s = q.createRadialGradient(size / 2, size / 2, 1, size / 2, size / 2, size / 2); stops.forEach(([p, v]) => s.addColorStop(p, v)); q.fillStyle = s; q.fillRect(0, 0, size, size); return c; };
const lit = (g, image, x, y, rx, ry, a) => { if (a <= 0.004) return; g.globalAlpha = Math.min(1, a); g.drawImage(image, x - rx, y - ry, 2 * rx, 2 * ry); g.globalAlpha = 1; };
const rgb = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16));
const PIECES = 8, DROPS = 16;

// A lamp's outline, from its foot up: how high (share of its height), how wide (half, in the same unit)
const BASE = [[0, 0.158], [0.025, 0.158], [0.185, 0.076], [0.205, 0.076], [0.3, 0.122]], GLASS = [[0.285, 0.112], [0.36, 0.121], [0.6, 0.1], [0.92, 0.062]], CAP = [[0.912, 0.067], [1, 0.043]];
// one warm lamp and one cool one: the liquid at the foot and at the top, the wax where it's lit and where it isn't, and the light it throws
const LOOKS = [
  { foot: '#ff7a1c', middle: '#b01a4a', top: '#4b0f45', bright: '#ffe27a', wax: '#ff5a1e', shade: '#b81a2e', light: [[0, '#ff9a4acc'], [0.35, '#f0582a66'], [1, '#f0582a00']], rim: '#ff9a52' },
  { foot: '#1fb7a8', middle: '#175a9c', top: '#1d1f63', bright: '#eaffb0', wax: '#58dc9a', shade: '#1b8b8c', light: [[0, '#63e0cfaa'], [0.35, '#1f9fa855'], [1, '#1f9fa800']], rim: '#6fe3d0' },
].map(c => ({ ...c, n: Object.fromEntries(['foot', 'middle', 'top', 'bright', 'wax', 'shade'].map(k => [k, rgb(c[k])])) }));

class WaxScene {
  constructor () { this.time = 0; this.shown = [0, 1].map(() => new Float64Array(PIECES + DROPS).fill(0.1)); this.dt = 0; this.moon = 0.2; this.hop = 0; this.puff = 0; this.ear = 0; this.flash = 0; this.tail = 0; this.lit = 0.5; this.tilt = 0; this.glows = LOOKS.map(l => glowOf(l.light, 256)); this.halo = glowOf([[0, '#fff3d0aa'], [0.3, '#fff3d033'], [1, '#fff3d000']]); }

  /** Where things stand. */
  plan (W, H, floor) {
    const small = W < 560, top = Math.round(floor - (small ? 22 : 40)), tall = Math.min(top - (small ? 168 : 150), W * (small ? 0.8 : 0.5), 430);
    Object.assign(this, { W, H, floor, small, top, tall }); this.lampX = small ? [W * 0.17, W * 0.83] : [W * 0.27, W * 0.73];
    const w = small ? W * 0.34 : Math.min(W * 0.24, 300), h = Math.min(tall * (small ? 0.6 : 0.585), w * 1.05); this.win = { x: W / 2 - w / 2, y: top - tall * (small ? 0.24 : 0.26) - h, w, h };
    this.cat = tall * (small ? 0.4 : 0.38);
  }
  /** The outline of a part of the lamp, as a path. */
  shape (q, points, x, y, grow = 0) {
    const t = this.tall, side = (k, [h, w], first) => q[first ? 'moveTo' : 'lineTo'](x + k * (w * t + grow), y - h * t);
    q.beginPath(); points.forEach((p, i) => side(-1, p, ! i)); [...points].reverse().forEach(p => side(1, p)); q.closePath();
  }

  back (q, W, H, floor) {
    this.plan(W, H, floor); const { small, top, tall, win, lampX } = this, r = dice(21);
    q.fillStyle = wash(q, 0, 0, 0, top, [[0, '#3a1716'], [1, '#54211c']]); q.fillRect(0, 0, W, H);
    // the stripes every living room had: along the wall, then round the corner and up
    const wide = clamp(W * 0.02, 9, 22), colours = ['#7d2b1d', '#a8431f', '#c9782a', '#d9a24a'], turn = W * (small ? 0.72 : 0.86), low = top - tall * 0.3, bend = clamp(W * 0.1, 40, 130);
    q.lineWidth = wide; q.lineJoin = 'round'; colours.forEach((c, i) => { const d = i * (wide + 2), y = low - d, x = turn - d, b = bend + (colours.length - i) * (wide + 2); q.strokeStyle = c; q.globalAlpha = 0.62; q.beginPath(); q.moveTo(-20, y); q.lineTo(x - b, y); q.quadraticCurveTo(x, y, x, y - b); q.lineTo(x, -20); q.stroke(); }); q.globalAlpha = 1;
    // the window, with the night behind it
    const { x, y, w, h } = win, frame = Math.max(6, w * 0.035); q.fillStyle = '#2a0f10'; q.fillRect(x - frame * 2.2, y - frame * 2.2, w + frame * 4.4, h + frame * 4.4); q.fillStyle = '#e9cfa0'; q.fillRect(x - frame, y - frame, w + 2 * frame, h + 2 * frame);
    q.save(); q.beginPath(); q.rect(x, y, w, h); q.clip(); q.fillStyle = wash(q, 0, y, 0, y + h, [[0, '#151a4e'], [0.65, '#3a3585'], [1, '#8a5a93']]); q.fillRect(x, y, w, h);
    for (let i = 0; i < 46; ++i) { q.globalAlpha = 0.25 + 0.6 * r(); q.fillStyle = '#fff6df'; q.beginPath(); q.arc(x + r() * w, y + r() * h * 0.75, 0.5 + 0.8 * r(), 0, TAU); q.fill(); } q.globalAlpha = 1;
    q.fillStyle = '#231b4a'; q.beginPath(); q.moveTo(x, y + h); for (let i = 0; i <= 40; ++i) q.lineTo(x + w * i / 40, y + h * (0.86 - 0.05 * Math.sin(i * 0.33 + 1) - 0.025 * Math.sin(i * 0.9))); q.lineTo(x + w, y + h); q.fill(); q.restore();
    // curtains
    const fold = (from, to) => { const n = 5, d = (to - from) / n; for (let i = 0; i < n; ++i) { q.fillStyle = wash(q, from + i * d, 0, from + (i + 1) * d, 0, [[0, '#6d2417'], [0.45, '#c05a22'], [1, '#7a2b18']]); q.beginPath(); q.moveTo(from + i * d, y - frame * 4); q.lineTo(from + (i + 1) * d, y - frame * 4); q.lineTo(from + (i + 1) * d * 1.02, y + h + frame * 3); q.quadraticCurveTo(from + (i + 0.5) * d, y + h + frame * 4.4, from + i * d * 1.02, y + h + frame * 3); q.fill(); } };
    const c = w * 0.19; fold(x - frame - c, x - frame + c * 0.28); fold(x + w + frame - c * 0.28, x + w + frame + c); q.fillStyle = '#e0a33f'; q.fillRect(x - c * 1.35, y - frame * 5, w + c * 2.7, frame * 1.1); for (const k of [x - c * 1.35, x + w + c * 1.35]) { q.beginPath(); q.arc(k, y - frame * 4.45, frame * 1.1, 0, TAU); q.fill(); }
    // the sideboard
    q.fillStyle = wash(q, 0, top, 0, H, [[0, '#8a4a22'], [0.1, '#6e3619'], [1, '#3c1b10']]); q.fillRect(0, top, W, H - top); q.globalAlpha = 0.24; q.lineWidth = 1;
    for (let i = 0; i < 46; ++i) { const gy = top + 8 + r() * (H - top - 8), a = r() * TAU, l = 120 + r() * 420, gx = r() * W - 60; q.strokeStyle = r() < 0.5 ? '#2b120a' : '#c07a3c'; q.beginPath(); for (let k = 0; k <= 24; ++k) q.lineTo(gx + l * k / 24, gy + 2.2 * Math.sin(a + k * 0.35)); q.stroke(); } q.globalAlpha = 1;
    q.fillStyle = '#d98d4a'; q.fillRect(0, top, W, 2.5); q.fillStyle = '#2b120a66'; q.fillRect(0, top + 10, W, 3);
    for (const k of small ? [0.5] : [0.2, 0.5, 0.8]) { q.fillStyle = '#2b120a88'; q.fillRect(W * k - 1, top + 13, 2.5, H - top); q.fillStyle = '#c98a4c'; for (const d of [-16, 12]) q.fillRect(W * k + d, top + 26, 5, 16); }
    // records on the left, a plant on the right
    if (W > 860) {
      let bx = W * 0.055; const spines = ['#e0a33f', '#f0e0bd', '#b3391f', '#2f8f88', '#7d2b1d', '#dd6b2a', '#f0e0bd', '#31507f', '#a8431f', '#e0a33f', '#4b2a55', '#dd6b2a', '#2f8f88', '#b3391f'];
      for (const s of spines) { const bw = 4.5 + 3.4 * r(), bh = tall * 0.285 - 3 * r(); q.fillStyle = s; q.fillRect(bx, top - bh, bw, bh); q.fillStyle = '#0000002e'; q.fillRect(bx + bw - 1.3, top - bh, 1.3, bh); bx += bw + 0.6; }
      const px = W * 0.93, ph = tall * 0.17; for (let i = 0; i < 9; ++i) { const a = (i - 4) * 0.17 + 0.05 * (r() - 0.5), l = tall * (0.5 - 0.035 * Math.abs(i - 4) * (1 + r() * 0.5)), tx = px + Math.sin(a) * l, ty = top - ph - Math.cos(a) * l, bx0 = px + (i - 4) * 3.2; q.fillStyle = i % 2 ? '#2c5b43' : '#3c7551'; q.beginPath(); q.moveTo(bx0 - 7, top - ph + 4); q.quadraticCurveTo(blend(bx0, tx, 0.5) - 12, blend(top - ph, ty, 0.5), tx, ty); q.quadraticCurveTo(blend(bx0, tx, 0.5) + 12, blend(top - ph, ty, 0.5), bx0 + 7, top - ph + 4); q.fill(); q.strokeStyle = '#9ab86a66'; q.lineWidth = 1.2; q.beginPath(); q.moveTo(bx0, top - ph); q.quadraticCurveTo(blend(bx0, tx, 0.5), blend(top - ph, ty, 0.5), tx, ty); q.stroke(); }
      q.fillStyle = wash(q, px - 36, 0, px + 36, 0, [[0, '#f0a03c'], [0.5, '#dd6b2a'], [1, '#93351c']]); q.beginPath(); q.moveTo(px - 36, top - ph); q.lineTo(px + 36, top - ph); q.lineTo(px + 26, top); q.lineTo(px - 26, top); q.fill();
    }
    // the metal of a lamp, as a picture of its own, so that the whole lamp can shake
    const ratio = Math.min(2, devicePixelRatio || 1), mw = 0.34 * tall, mh = tall + 4, metal = this.metal = document.createElement('canvas'); metal.width = Math.ceil(mw * ratio); metal.height = Math.ceil(mh * ratio); this.mw = mw; this.mh = mh;
    const k2 = metal.getContext('2d'); k2.scale(ratio, ratio); k2.translate(0, mh - top); for (const part of [BASE, CAP]) { const m = 0.16 * tall, lx = mw / 2; this.shape(k2, part, lx, top); k2.fillStyle = wash(k2, lx - m, 0, lx + m, 0, [[0, '#5d3413'], [0.2, '#c98f3e'], [0.36, '#ffe9b0'], [0.5, '#d89c45'], [0.78, '#8a5420'], [1, '#4a260f']]); k2.fill(); }
    const gw = Math.ceil(0.25 * tall / 1.5), gh = Math.ceil(0.635 * tall / 1.5); this.gw = gw; this.gh = gh; this.fields = new Float32Array(gw * gh);
    this.glass = lampX.map(() => { const c = document.createElement('canvas'); c.width = gw; c.height = gh; const k = c.getContext('2d'); return { c, k, image: k.createImageData(gw, gh) }; });
  }

  /** The wax and the liquid of one lamp, worked out dot by dot: where enough wax comes together, it's one piece. */
  wax (n, lamp, look, now) {
    const { gw, gh, fields: f } = this, col = LOOKS[n].n, { c, k, image } = this.glass[n], px = image.data, unit = this.tall / 1.5, t = this.time, inside = now.hear === 2, clear = now.hear === 1; f.fill(0);
    const add = (x, y, r, a = 1) => { const R = r * 1.9, x0 = Math.max(0, Math.floor(x - R)), x1 = Math.min(gw - 1, Math.ceil(x + R)), y0 = Math.max(0, Math.floor(y - R)), y1 = Math.min(gh - 1, Math.ceil(y + R)), i2 = 1 / (R * R); for (let j = y0; j <= y1; ++j) for (let i = x0; i <= x1; ++i) { const d = 1 - ((i - x) ** 2 + (j - y) ** 2) * i2; if (d > 0) f[j * gw + i] += a * d * d * d; } };
    const yAt = p => gh * (0.94 - 0.86 * p), shown = this.shown[n], cx = gw / 2, many = look.many, big = unit * 0.064 * (4 / many) ** 0.2;
    for (let i = 0; i < shown.length; ++i) { const d = lamp.p[i] - shown[i]; shown[i] += d * Math.min(1, this.dt * (Math.abs(d) > 0.16 && i < PIECES ? 5 : 70)); }
    for (let i = -2; i <= 2; ++i) add(cx + i * unit * 0.042, gh * 0.985 + Math.sin(t * 0.8 + i * 1.7) * 1.5, unit * 0.056, 0.95);                    // what stays at the foot
    for (let i = 0; i < PIECES; ++i) { const e = lamp.e[i] > 0 ? clamp(many - i, 0, 1) * (1 - 0.8 * clamp(look.shaken * 1.5 - 0.5, 0, 1)) : 0; if (e < 0.02) continue; const a = lamp.a[i], down = clamp(-Math.sin(a * TAU), 0, 1) * clamp(now.apart * 2, 0, 1), side = i % 2 ? 1 : -1, size = blend(1, lamp.size[i], clamp(now.apart * 2 - 1, 0, 1)), stuck = 1 - clamp(now.apart * 4, 0, 1), way = Math.sin(a * TAU); add(cx + side * unit * (0.012 + 0.036 * down) + Math.sin(t * 0.5 + i * 2.4) * unit * (0.006 + 0.03 * stuck), yAt(shown[i]) + stuck * unit * (0.062 * Math.sin(i * 2.1 + t * 0.37) + 0.03 * (i % 3) * way), big * Math.sqrt(size) * Math.sqrt(e) * (1 - stuck * (0.1 + 0.13 * (i % 3)))); }
    for (let i = 0; i < DROPS; ++i) { const e = Math.min(1, 3 * lamp.free[i]); if (e < 0.03 || look.shaken <= 0) continue; add(cx + Math.sin(i * 2.4 + t * (1.5 + i % 3)) * unit * 0.068, yAt(shown[PIECES + i]), unit * (0.018 + 0.006 * (i % 3)) * Math.sqrt(e)); }
    if (this.thick?.length !== f.length) this.thick = new Float32Array(f.length); const h = this.thick; for (let i = 0; i < f.length; ++i) h[i] = 1.5 * f[i] / (0.5 + f[i]);  // how thick the wax is there, for the light
    const power = clamp(0.8 + 0.3 * this.lit + 0.25 * this.flash, 0, 1.3), shine = 0.35 + 0.65 * now.glow, cloud = clamp(look.shaken * 1.3, 0, 1) * 0.3, reach = Math.max(2, Math.round(unit * 0.017));
    for (let j = 0, o = 0; j < gh; ++j) {
      const v = j / gh, low = v * v, m = v < 0.5 ? v * 2 : 1, u = v < 0.5 ? 0 : v * 2 - 1, liquid = [0, 1, 2].map(q => (blend(blend(col.top[q], col.middle[q], m), col.foot[q], u * u) * (inside ? 0.5 : 1) * power + 190 * cloud) / (1 + cloud));
      for (let i = 0; i < gw; ++i, o += 4) {
        const at = j * gw + i, s = f[at], edge = clamp((s - 0.3) / 0.075, 0, 1); let r = liquid[0], g = liquid[1], b = liquid[2];
        if (edge > 0) {
          const under = h[Math.max(0, j - reach) * gw + i] - h[Math.min(gh - 1, j + reach) * gw + i], up = clamp(0.4 + 0.62 * under + 0.16 * low, 0, 1), soft = clamp((up - 0.46) * 1.9, 0, 1), hot = soft * soft * (3 - 2 * soft) * shine, w = edge * (clear ? 0.72 : 1);
          const tone = q => Math.min(255, blend(blend(col.shade[q], col.wax[q], Math.min(1, up * 1.7)), col.bright[q], hot) * (0.9 + 0.12 * power)); r = blend(r, tone(0), w); g = blend(g, tone(1), w); b = blend(b, tone(2), w);
        }
        px[o] = r; px[o + 1] = g; px[o + 2] = b; px[o + 3] = 255;
      }
    }
    k.putImageData(image, 0, 0); return c;
  }

  draw (g, look, s) {
    const { W, top, tall, win, lampX, small } = this, dt = s.dt, now = s.now; this.time += dt; this.dt = s.still ? 1 : dt;
    for (const e of s.events) { this.flash = Math.max(this.flash, 0.4 + 0.6 * e.force); if (this.ear <= 0) this.ear = 1; }
    this.flash *= Math.exp(-dt * 5); this.ear = Math.max(0, this.ear - dt * 3.2); this.lit += ((now.bulb > 0.02 ? blend(0.5, look.lit, now.bulb) : 0.5) - this.lit) * Math.min(1, dt * 14);
    const held = look.shaken > 0.5 && look.shaken >= (this.was ?? 0) - 1e-6; this.was = look.shaken; if (held && ! this.hop) this.hop = 1; if (! held && look.shaken < 0.5) this.hop = 0; this.up = Math.max(0, (this.up ?? 0) + (held && this.hop === 1 ? 260 : -420) * dt); if (this.up > 26) this.hop = 2; this.puff += ((look.shaken > 0.15 ? 1 : 0) - this.puff) * Math.min(1, dt * 7);
    this.moon = look.period > 3.5 ? look.turn : (this.moon + dt / 3.5) % 1;

    // the moon goes through its phases as the wax goes up and down: full when it's at the top
    const mr = win.w * 0.115, mx = win.x + win.w * 0.68, my = win.y + win.h * 0.27, turn = this.moon, full = 0.5 - 0.5 * Math.cos(turn * TAU);
    g.save(); g.beginPath(); g.rect(win.x, win.y, win.w, win.h); g.clip(); lit(g, this.halo, mx, my, mr * 4.5, mr * 4.5, 0.2 + 0.75 * full); g.fillStyle = '#39377f'; g.beginPath(); g.arc(mx, my, mr, 0, TAU); g.fill();
    const k = Math.cos(turn * TAU), right = turn < 0.5; g.fillStyle = '#fff1cd'; g.beginPath(); g.arc(mx, my, mr, -Math.PI / 2, Math.PI / 2, ! right); g.ellipse(mx, my, Math.abs(k) * mr, mr, 0, Math.PI / 2, -Math.PI / 2, right ? k > 0 : k < 0); g.fill();
    g.strokeStyle = '#e9cfa0'; g.lineWidth = Math.max(3.5, win.w * 0.022); g.beginPath(); g.moveTo(win.x + win.w / 2, win.y); g.lineTo(win.x + win.w / 2, win.y + win.h); g.moveTo(win.x, win.y + win.h * 0.52); g.lineTo(win.x + win.w, win.y + win.h * 0.52); g.stroke(); g.restore();

    // what light the lamps throw, then the lamps
    const shake = look.shaken > 0.5 && ! s.still ? 1 : 0;
    lampX.forEach((x, n) => {
      const power = 0.62 + 0.3 * this.lit + 0.4 * this.flash, dx = shake * Math.sin(this.time * 71 + n * 2) * 5, a = shake * Math.sin(this.time * 53 + n) * 0.035, gy = top - tall * 0.6, gt = top - 0.915 * tall, gb = top - 0.285 * tall, hw = 0.125 * tall;
      lit(g, this.glows[n], x, gy, tall * 0.95, tall * 0.95, power * 0.8); lit(g, this.glows[n], x, top + 9, tall * 0.5, 16, power * 0.7);
      g.save(); g.translate(x + dx, top); g.rotate(a); g.translate(-x, -top);
      g.save(); this.shape(g, GLASS, x, top); g.clip(); g.imageSmoothingEnabled = true; g.imageSmoothingQuality = 'high'; g.drawImage(this.wax(n, look.lamps[n], look, now), x - hw, gt, 2 * hw, gb - gt);
      g.fillStyle = wash(g, x - hw, 0, x + hw, 0, [[0, '#00000066'], [0.2, '#00000000'], [0.8, '#00000000'], [1, '#00000077']]); g.fillRect(x - hw, gt, 2 * hw, gb - gt); g.restore();
      g.strokeStyle = '#ffffff66'; g.lineWidth = Math.max(1.5, tall * 0.008); g.lineCap = 'round'; g.beginPath(); g.moveTo(x - 0.083 * tall, top - 0.4 * tall); g.lineTo(x - 0.05 * tall, top - 0.86 * tall); g.stroke(); g.drawImage(this.metal, x - this.mw / 2, top - this.mh, this.mw, this.mh); g.restore();
    });

    this.drawCat(g, look, s);
    g.fillStyle = '#ffe9c4'; g.textAlign = 'center'; g.font = '500 ' + (small ? 13.5 : 15) + 'px Figtree, system-ui, sans-serif'; const label = (t, x, y) => { g.shadowColor = '#2a0f10'; g.shadowBlur = 6; g.fillText(t, x, y); g.shadowBlur = 0; };
    lampX.forEach((x, n) => label(n ? 'right ear' : 'left ear', x, top + (small ? 17 : 24))); if (! small) { g.textAlign = 'right'; label('treble', lampX[0] - 0.1 * tall, top - 0.86 * tall); label('bass', lampX[0] - 0.145 * tall, top - 0.35 * tall); }
  }

  /** The cat, from behind, looking at the moon. Its tail hangs down and swings with the wax. */
  drawCat (g, look, s) {
    const c = this.cat, x = this.W * (this.small ? 0.5 : 0.485), y = this.top - Math.min(26, this.up ?? 0), puff = this.puff, breathe = 1 + 0.012 * Math.sin(this.time * 1.9), swing = Math.cos(look.turn * TAU) * (look.period > 0.9 ? 1 : 0.35), tip = this.ear > 0 ? Math.sin(this.ear * Math.PI) : 0;
    const hx = x + c * 0.02, hy = y - c * 0.75 * breathe, hr = c * 0.19, flat = 0.6 * puff;
    const body = q => {
      q.beginPath(); q.moveTo(x - c * 0.27, y); q.bezierCurveTo(x - c * 0.42, y - c * 0.1, x - c * 0.36, y - c * 0.36, x - c * 0.19, y - c * 0.5 * breathe); q.quadraticCurveTo(x - c * 0.12, y - c * 0.56, x - c * 0.1, y - c * 0.62); q.lineTo(x + c * 0.14, y - c * 0.62); q.quadraticCurveTo(x + c * 0.14, y - c * 0.56, x + c * 0.2, y - c * 0.5 * breathe); q.bezierCurveTo(x + c * 0.37, y - c * 0.36, x + c * 0.42, y - c * 0.1, x + c * 0.27, y); q.closePath();
      q.moveTo(hx + hr * 1.08, hy); q.ellipse(hx, hy, hr * 1.08, hr * 0.94, 0, 0, TAU);
      for (const e of [-1, 1]) { const up = e > 0 ? tip : 0, a = [hx + e * hr * 0.98, hy - hr * 0.3], b = [hx + e * hr * (0.98 + 0.42 * flat + 0.16 * up), hy - hr * (1.62 - 1.05 * flat - 0.14 * up)], d = [hx + e * hr * 0.2, hy - hr * 0.86], pts = e > 0 ? [d, b, a] : [a, b, d]; q.moveTo(...pts[0]); q.quadraticCurveTo(blend(pts[0][0], pts[1][0], 0.5) - hr * 0.05 * e, blend(pts[0][1], pts[1][1], 0.5), ...pts[1]); q.quadraticCurveTo(blend(pts[2][0], pts[1][0], 0.5) + hr * 0.05 * e, blend(pts[2][1], pts[1][1], 0.5), ...pts[2]); q.closePath(); }
    };
    g.strokeStyle = '#ffe9c455'; g.lineWidth = 1; for (const e of [-1, 1]) for (const k of [-0.12, 0.05, 0.22]) { g.beginPath(); g.moveTo(hx + e * hr * 0.8, hy + hr * (0.32 + k * 0.5)); g.quadraticCurveTo(hx + e * hr * 1.35, hy + hr * (0.26 + k), hx + e * hr * 1.72, hy + hr * (0.3 + k * 2.2)); g.stroke(); }
    const w = c * (0.075 + 0.07 * puff), sx = swing * c * 0.16; g.lineCap = 'round'; const tail = (dx, colour, width) => { g.strokeStyle = colour; g.lineWidth = width; g.beginPath(); g.moveTo(x + c * 0.2 + dx, y - c * 0.05); g.bezierCurveTo(x + c * 0.34 + dx, y + c * 0.06, x + c * 0.3 + sx * 0.5 + dx, y + c * 0.24, x + c * 0.27 + sx + dx, y + c * 0.36); g.stroke(); };
    tail(0, '#1a0d16', w); body(g); g.fillStyle = '#1a0d16'; g.fill(); g.save(); body(g); g.clip(); const warm = 0.5 + 0.35 * this.flash;
    g.globalAlpha = warm; g.fillStyle = wash(g, x - c * 0.36, 0, x - c * 0.1, 0, [[0, LOOKS[0].rim], [0.35, '#b4451f66'], [1, '#b4451f00']]); g.fillRect(x - c, y - c * 1.2, c, c * 1.2); g.fillStyle = wash(g, x + c * 0.36, 0, x + c * 0.1, 0, [[0, LOOKS[1].rim], [0.35, '#1f8f8a66'], [1, '#1f8f8a00']]); g.fillRect(x, y - c * 1.2, c, c * 1.2); g.restore(); g.globalAlpha = 1;
    tail(w * 0.3, '#3fa79a55', w * 0.22);
  }
}
globalThis.WaxScene = WaxScene;
}
