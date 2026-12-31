// The numbers in Tests/{ThinIce,Murmuration,TwelveClocks,AllClear}Tests.inc: every sound of a pedal as knob positions, and what the page's
// engine makes of two seconds of plucked chords with it, first left alone and then with the right stomp switch held for half a
// second. From this folder:
//   /System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc reference.js -- ice      (or flock, clocks, siren)
load('engine.js'); load('pedals.js');
const pedal = PEDALS.find(p => p.id === arguments[0]), f = Math.fround, RATE = 44100, n = 88192, held = [345 * 128, 518 * 128];
const chords = [[138.59, 207.65, 277.18, 329.63, 493.88], [103.83, 155.56, 207.65, 246.94, 369.99]], x = new Float32Array(n);
for (let i = 0; i < n; ++i) {                                   // originals::chords() in Tests/OriginalsCommon.inc
  const t = i / RATE, since = t % 0.5; let v = 0;
  for (let s = 0; s < 5; ++s) for (let h = 1; h <= 6; ++h) v += Math.sin(2 * Math.PI * h * chords[Math.floor(t / 0.5) % 2][s] * t) / h * Math.exp(-(1.5 + 0.6 * h) * since);
  x[i] = 0.09 * v * Math.min(1, since * 300);
}
const number = v => { const t = String(+f(v).toPrecision(9)); return (/[.e]/.test(t) ? t : t + '.0') + 'f'; };
const settings = [], page = [];
for (const sound of pedal.sounds) {
  // each knob as the pedal really gets it: after its trip through a 32-bit parameter that goes from 0 to 1
  const wanted = settingsOf(pedal, sound), places = [], values = { on: true, pedal: pedal.id };
  for (const k of pedal.knobs) { const place = f(k.from(wanted[k.id])); places.push(place); values[k.id] = k.to(place); }
  for (const c of pedal.choices || []) { const i = c.options.findIndex(o => o[0] === wanted[c.id]); places.push(f(i / (c.options.length - 1))); values[c.id] = wanted[c.id]; }
  const name = sound.name.replace(/\u2019/g, "'");
  settings.push(`    { "${name}", { ${places.map(number).join(', ')} } },`);
  const takes = [false, true].map(holds => {
    const rig = new Rig(RATE), l = new Float32Array(n), r = new Float32Array(n); rig.start(values);
    for (let i = 0; i < n; i += 128) { if (holds && i === held[0]) rig.set({ hold: true }); if (holds && i === held[1]) rig.set({ hold: false }); rig.process(x.subarray(i, i + 128), l.subarray(i, i + 128), r.subarray(i, i + 128), 128); }
    const at = []; for (let k = 0; k < 8; ++k) at.push((k % 2 ? r : l)[12000 + 10501 * k].toFixed(6) + 'f');
    const rms = b => { let s = 0; for (const v of b) s += v * v; return Math.sqrt(s / n).toFixed(6) + 'f'; };
    return `{ ${rms(l)}, ${rms(r)}, { ${at.join(', ')} } }`;
  });
  page.push(`    { ${takes[0]},\n      ${takes[1]} }, // ${name}`);
}
print('const std::vector<originals::Setting> settings {\n' + settings.join('\n') + '\n};\nconst std::vector<originals::Page> page { // left alone, then with the switch held for half a second\n' + page.join('\n') + '\n};');
