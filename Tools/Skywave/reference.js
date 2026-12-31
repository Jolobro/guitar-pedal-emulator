// The numbers in Tests/SkywaveTests.inc: what the page's engine makes of two seconds of plucked chords. From this folder:
//   /System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc reference.js
load('engine.js');
// each sound's knobs as the pedal really gets them, after their trip through a 32-bit parameter
const sounds = [
  {"name":"The original","speed":1.3364520072937012,"depth":0.80000001192092896,"mix":1,"volume":-2.3999991416931152,"bend":0,"howl":0,"weak":0,"fuzz":0,"spread":0,"tuning":0,"move":"throb","stages":1},
  {"name":"Seasick","speed":0.66822576522827148,"depth":0.89999997615814209,"mix":0,"volume":-2.2999999523162842,"bend":0.70000004768371582,"howl":0,"weak":0,"fuzz":0,"spread":0.30000001192092896,"tuning":0,"move":"throb","stages":1},
  {"name":"Tremolo arm","speed":0.99999970197677612,"depth":1,"mix":0.30000001192092896,"volume":-3.3999996185302734,"bend":-1.5,"howl":0,"weak":0,"fuzz":0.41999998688697815,"spread":0,"tuning":0,"move":"strum","stages":1},
  {"name":"SOS","speed":2.672903299331665,"depth":1,"mix":1,"volume":-2.3999991416931152,"bend":0,"howl":0.55000001192092896,"weak":0,"fuzz":0,"spread":1,"tuning":0,"move":"morse","stages":1},
  {"name":"Losing signal","speed":0.33411285281181335,"depth":0.94999998807907104,"mix":1,"volume":-2.2999999523162842,"bend":0,"howl":0.20000000298023224,"weak":0.69999998807907104,"fuzz":0,"spread":0,"tuning":0,"move":"throb","stages":1},
  {"name":"Endless fall","speed":0.33411285281181335,"depth":0.11999999731779099,"mix":1,"volume":0.50000095367431641,"bend":0,"howl":0.75,"weak":0,"fuzz":0,"spread":0,"tuning":0.22000002861022949,"move":"throb","stages":2},
  {"name":"Loose bulb","speed":2.0046772956848145,"depth":1,"mix":0.80000001192092896,"volume":-1.8999989032745361,"bend":0,"howl":0.44999998807907104,"weak":0,"fuzz":0,"spread":0.40000000596046448,"tuning":0,"move":"loose","stages":2},
  {"name":"Robot","speed":138.59996032714844,"depth":0.44999998807907104,"mix":0.30000001192092896,"volume":-2.3999991416931152,"bend":0,"howl":0,"weak":0,"fuzz":0,"spread":0,"tuning":0,"move":"throb","stages":1},
  {"name":"Meltdown","speed":1.3364520072937012,"depth":0.85000002384185791,"mix":0.80000001192092896,"volume":-1.5,"bend":0,"howl":0.60000002384185791,"weak":0,"fuzz":0.5,"spread":0,"tuning":0,"move":"throb","stages":2}
];
const n = 88192, chords = [[138.59, 207.65, 277.18, 329.63, 493.88], [103.83, 155.56, 207.65, 246.94, 369.99]], x = new Float32Array(n);
for (let i = 0; i < n; ++i) {
  const t = i / 44100, since = t % 0.5; let v = 0;
  for (let s = 0; s < 5; ++s) for (let h = 1; h <= 6; ++h) v += Math.sin(2 * Math.PI * h * chords[Math.floor(t / 0.5) % 2][s] * t) / h * Math.exp(-(1.5 + 0.6 * h) * since);
  x[i] = 0.09 * v * Math.min(1, since * 300);
}
const lines = [];
for (const s of sounds) {
  const { name, ...p } = s, e = new VibeEngine(44100), l = new Float32Array(n), r = new Float32Array(n); e.start({ ...VibeEngine.defaults, message: 'SOS', ...p }); e.process(x, l, r, n);
  const at = []; for (let k = 0; k < 8; ++k) at.push((k % 2 ? r : l)[12000 + 10501 * k].toFixed(6) + 'f');
  let a = 0, b = 0; for (let i = 0; i < n; ++i) { a += l[i] * l[i]; b += r[i] * r[i]; }
  lines.push(`        { ${Math.sqrt(a / n).toFixed(6)}f, ${Math.sqrt(b / n).toFixed(6)}f, { ${at.join(', ')} } }, // ${name}`);
}
print(lines.join('\n')); let q = 0; for (const v of x) q += v * v; print('input rms', Math.sqrt(q / n));
