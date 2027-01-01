// What the page shows of the pedal: its knobs, what they say, and the sounds to start from. The sound itself is in engine.js.
{
const ten = v => (v * 10).toFixed(1), signed = (v, unit) => (v > 0.04 ? '+' : v < -0.04 ? '\u2212' : '') + Math.abs(v).toFixed(1) + unit;
const time = s => s < 0.995 ? Math.round(s * 1000) + ' ms' : s < 9.95 ? s.toFixed(1) + ' s' : Math.round(s) + ' s', orNone = v => v < 0.01 ? 'none' : ten(v);
const heatFor = s => Math.log(30 / s) / Math.log(300);
const WORDS = ['one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight'];
const pieces = v => { const n = 1 + 7 * v, r = Math.round(n); return Math.abs(n - r) < 0.06 ? WORDS[r - 1] : n.toFixed(1); };
const wax = n => (n - 1) / 7;

const PEDAL = {
  name: 'Wax & Wane', effect: 'Phaser',
  line: 'A lava lamp for each ear. Every piece of wax takes a bite out of your sound, and carries it up and down.',
  picture: 'Two lava lamps on a seventies sideboard at night, one for each ear, and a cat between them looking at the moon. The wax moves exactly as the gaps in the sound do.',
  plain: { wax: wax(4), heat: heatFor(5), rise: 0.5, height: 0.48, apart: 0, glow: 0.4, bulb: 0, lamps: 0.35, hear: 0, mix: 1, volume: 0, fuzz: 0 },
  knobs: [
    { id: 'wax', name: 'Wax', show: pieces, help: 'How many pieces there are, one to eight. Each one carries its own gap through your sound, so more wax means a richer swirl.' },
    { id: 'heat', name: 'Heat', show: v => time(waxPeriod(v)), help: 'How fast the wax goes up and down. Cold, it takes half a minute for one trip. At the top it boils.' },
    { id: 'rise', name: 'Rise', show: v => v < 0.01 ? 'still' : ten(v), help: 'How far it travels. At ten it goes from the lowest bass at the foot of the lamp to the treble at the top.' },
    { id: 'height', name: 'Height', show: v => { const f = waxHz(v); return f < 995 ? Math.round(f / 5) * 5 + ' Hz' : (f / 1000).toFixed(1) + ' kHz'; }, help: 'Where in the lamp it hangs. Low is dark and thick, high is thin and glassy. With Rise at zero you can move it by hand.' },
    { id: 'apart', name: 'Apart', show: v => v < 0.01 ? 'one lump' : v < 0.5 ? ten(v) : ten(v) + (v < 0.56 ? '' : ' loose'), help: 'In one lump it is the classic seventies phaser, exactly. Turn it up and the lump breaks. By five the pieces take turns, and past that each one goes its own way.' },
    { id: 'glow', name: 'Glow', show: v => v < 0.01 ? 'none' : ten(v), help: 'How much the wax shines. What sits just below each gap gets louder, from a soft shimmer to a whistle. All the way up, one lump sings along by itself.' },
    { id: 'bulb', name: 'Bulb', show: v => v < 0.01 ? 'always on' : ten(v), help: 'Lets your hand light the bulb. Dig in and the wax shoots up and races. Play softly and it hardly stirs.' },
    { id: 'lamps', name: 'Lamps', show: v => v < 0.01 ? 'in step' : v > 0.99 ? 'opposite' : ten(v), help: 'How far the left lamp and the right one are out of step. At ten, one rises while the other sinks.' },
    { id: 'mix', name: 'Mix', show: v => v < 0.005 ? 'dry only' : v > 0.995 ? 'effect only' : Math.abs(v - 0.5) < 0.006 ? 'half, half' : v < 0.5 ? Math.round(v * 200) + '% effect' : Math.round(200 - v * 200) + '% dry', help: 'All the way up is the deepest. Turn it down to let your plain guitar back in.' },
    { id: 'volume', name: 'Volume', to: v => v * 36 - 24, from: d => (d + 24) / 36, show: d => signed(d, ' dB'), help: 'How loud it comes out.' },
  ],
  choices: [{ id: 'hear', name: 'You hear', options: [[0, 'Around it'], [1, 'Through it'], [2, 'Inside it']], help: 'Around the wax you get the gaps, which is what a phaser does. Through it, the pitch bends like a warped record. Inside it you hear only what the wax took away.' }],
  hold: { name: 'Shake', help: 'Shake. Every lava lamp comes with a warning never to do this. The wax bursts into drops, and after you let go they find each other again.' },
  sounds: [
    { id: 'wane', name: 'Wax and wane', loop: 'chords', text: 'All the wax in one lump, slow and deep. The one to start from.', set: { volume: 0.5 } },
    { id: 'lava', name: 'Lava', loop: 'picking', text: 'Broken up. Five pieces rise and sink straight through each other.', set: { wax: wax(5), heat: heatFor(9), rise: 0.84, height: 0.5, apart: 0.5, glow: 0.6, lamps: 1, volume: -3.9 } },
    { id: 'inside', name: 'Inside', loop: 'chords', text: 'Only the wax. It picks the overtones out of your chord, one after another.', set: { wax: wax(5), heat: heatFor(13), rise: 0.66, height: 0.56, apart: 0.62, glow: 0.72, lamps: 1, hear: 2, volume: 4.1 } },
    { id: 'hand', name: 'Light it yourself', loop: 'strum', text: 'It follows your hand. Hit harder and the wax jumps.', set: { wax: wax(3), heat: heatFor(6), rise: 0.16, height: 0.42, apart: 0, glow: 0.66, bulb: 1, lamps: 0.25, volume: 1.1 } },
    { id: 'molten', name: 'Molten', loop: 'chords', text: 'With a fuzz in front. A wall of guitars turning over in its sleep.', set: { wax: wax(6), heat: heatFor(8), rise: 0.5, height: 0.52, apart: 0.16, glow: 0.62, lamps: 0.6, fuzz: 1, volume: 3.3 } },
    { id: 'sun', name: 'Left in the sun', loop: 'picking', text: 'You hear through it. A warped record, wobbling once per turn at 33 rpm.', set: { wax: wax(5), heat: heatFor(1.8), rise: 0.42, height: 0.42, apart: 0.1, glow: 0.12, lamps: 0.2, hear: 1, volume: -0.2 } },
    { id: 'boil', name: 'Boiling over', loop: 'picking', text: 'Far too hot. It bubbles faster than you can follow.', set: { wax: wax(6), heat: heatFor(0.42), rise: 0.6, height: 0.52, apart: 0.8, glow: 0.62, lamps: 1, volume: -0.2 } },
    { id: 'sing', name: 'It sings back', loop: 'lead', text: 'Glow all the way up. The lamp whistles along and bends its notes around yours.', set: { wax: wax(3), heat: heatFor(6.5), rise: 0.36, height: 0.5, apart: 0, glow: 1, lamps: 0.5, volume: -0.5 } },
    { id: 'undone', name: 'Come Undone', loop: 'picking', text: 'A guess at Duran Duran\u2019s riff: a clean guitar, a heavy phaser in eighth-note triplets at 87 bpm, and every pick kicks it up.', set: { wax: wax(4), heat: heatFor(60 / 87 / 3), rise: 0.24, height: 0.5, apart: 0.08, glow: 0.62, bulb: 0.34, lamps: 0.5, volume: 1.9 } },
    { id: 'undone2', name: 'Come Undone, slower', loop: 'picking', text: 'The other guess. It turns over once a bar, and the picking does the rest.', set: { wax: wax(4), heat: heatFor(4 * 60 / 87), rise: 0.44, height: 0.46, apart: 0.06, glow: 0.7, bulb: 0.5, lamps: 0.4, volume: 1.6 } },
    { id: 'never', name: 'Never shake it', loop: 'chords', text: 'Fuzz, all eight pieces, all of them loose. Now hold Shake, and let go.', set: { wax: wax(8), heat: heatFor(3.4), rise: 0.9, height: 0.5, apart: 1, glow: 0.74, bulb: 0.4, lamps: 1, fuzz: 1, volume: -3.1 } },
  ],
};
for (const k of PEDAL.knobs) { k.to ??= v => v; k.from ??= v => v; }

/** Everything the engine needs for one sound. */
const settingsOf = sound => ({ ...PEDAL.plain, ...sound?.set });
Object.assign(globalThis, { PEDAL, settingsOf });
}
