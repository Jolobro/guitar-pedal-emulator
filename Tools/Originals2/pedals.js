// What the page shows of each pedal: its knobs, what they say, and the sounds to start from. The sound itself is in engine.js.
{
const ten = v => (v * 10).toFixed(1), signed = (v, unit, digits = 1) => (v > 0 ? '+' : v < 0 ? '\u2212' : '') + Math.abs(v).toFixed(digits) + unit;
const time = s => s < 0.0095 ? (s * 1000).toFixed(1) + ' ms' : s < 0.9995 ? Math.round(s * 1000) + ' ms' : s.toFixed(1) + ' s', orNone = v => v < 0.01 ? 'none' : ten(v);
const mixKnob = { id: 'mix', name: 'Mix', show: v => v < 0.005 ? 'dry only' : v > 0.995 ? 'effect only' : Math.abs(v - 0.5) < 0.006 ? 'half, half' : v < 0.5 ? Math.round(v * 200) + '% effect' : Math.round(200 - v * 200) + '% dry', help: 'In the middle you hear your guitar and the effect, both in full. Left takes the effect down, right takes the guitar away.' };
const volumeKnob = { id: 'volume', name: 'Volume', to: v => v * 36 - 24, from: d => (d + 24) / 36, show: d => signed(d, ' dB'), help: 'How loud it comes out.' };

const wingHz = v => 3 * (5000 / 3) ** v, wingsAt = hz => Math.log(hz / 3) / Math.log(5000 / 3);
const insect = hz => hz < 14 ? 'butterfly' : hz < 45 ? 'dragonfly' : hz < 100 ? 'moth' : hz < 190 ? 'bumblebee' : hz < 330 ? 'housefly' : hz < 750 ? 'mosquito' : hz < 1700 ? 'midge' : 'cricket';
const budget = v => 705600 * (1200 / 705600) ** v, far = bits => Math.log(bits / 705600) / Math.log(1200 / 705600);
const place = b => b > 5e5 ? 'launch pad' : b > 3e5 ? 'Moon' : b > 1.5e5 ? 'Mars' : b > 7e4 ? 'Jupiter' : b > 3.6e4 ? 'Saturn' : b > 2.5e4 ? 'Uranus' : b > 1.4e4 ? 'Neptune' : b > 5000 ? 'Pluto' : b > 2200 ? 'heliopause' : 'beyond it';
const bitsOf = v => 1 + 11 * v ** 1.25, shadesFor = bits => ((bits - 1) / 11) ** 0.8;

const PEDALS = [
  {
    id: 'fault', name: 'Fault Line', effect: 'Distortion',
    line: 'Your guitar shakes the ground, and the ground distorts it.',
    picture: 'A slice through the ground: bands of rock, clay and sand, split by a fault, with a few houses on top and a seismograph drawing the sound of the guitar.',
    captions: ['', ''],
    plain: { magnitude: 5.6, ground: 0.25, depth: 0.2, stick: 0.12, distance: 0.12, after: 0, liquefy: 0, mix: 1, volume: 0 },
    knobs: [
      { id: 'magnitude', name: 'Magnitude', to: v => 4 + 3.5 * v, from: m => (m - 4) / 3.5, show: m => m.toFixed(1), help: 'How hard it shakes, on Richter\u2019s scale: one more is ten times as much. At 4 the windows rattle. At 7 there is nothing left of the shape of the note.' },
      { id: 'ground', name: 'Ground', show: v => v < 0.1 ? 'rock' : (v < 0.38 ? 'gravel ' : v < 0.68 ? 'clay ' : 'lake bed ') + ten(v), help: 'What it has to come through. Rock is stiff, tight and sharp until it breaks. An old lake bed gives way early, booms on one long note and sags the harder you hit it.' },
      { id: 'depth', name: 'Depth', show: v => v < 0.01 ? 'surface' : Math.round(2 * 330 ** v) + ' km', help: 'How deep under you it happens. Up here it is sharp and bright. From far down only the dark part of it reaches you.' },
      { id: 'stick', name: 'Stick', show: ten, help: 'How tight the fault is stuck. The sound only moves when it slips. A little keeps the hum out between notes. A lot makes it creak, sputter and stop dead.' },
      { id: 'distance', name: 'Distance', show: v => v < 0.03 ? 'here' : (4 * v * v).toFixed(1) + ' km', help: 'An earthquake arrives twice: first a thin, fast wave, then the strong, slow one. Close by it only makes the sound wide. Further off you hear the pick, wait, and get hit.' },
      { id: 'after', name: 'Aftershocks', show: orNone, help: 'After every strum come smaller ones, less and less often, out of the pieces of what you played.' },
      { id: 'liquefy', name: 'Liquefy', show: ten, help: 'Keep shaking wet ground and it turns to liquid. The longer you dig in, the more everything sinks and sways. Stop, and it sets again.' },
    ],
    hold: { name: 'Strain', help: 'Strain. While you hold it the fault is locked. It creaks, and nothing you play gets out. Let go and all of it comes out at once.' },
    sounds: [
      { id: 'main', name: 'Main shock', loop: 'chords', text: 'Big, wide and thick. The one to start from.', set: { magnitude: 5.6, ground: 0.32, depth: 0.2, stick: 0.12, distance: 0.17, volume: -4.4 } },
      { id: 'rock', name: 'Bedrock', loop: 'picking', text: 'Hard and dry, with every gap between the notes shut off.', set: { magnitude: 6.6, ground: 0, depth: 0.12, stick: 0.5, distance: 0.1, volume: -6.1 } },
      { id: 'lake', name: 'Old lake bed', loop: 'chords', text: 'It booms, sags and swims. Mexico City was built on one.', set: { magnitude: 5.6, ground: 1, depth: 0.28, stick: 0.05, distance: 0.22, liquefy: 0.42, volume: -3.7 } },
      { id: 'creep', name: 'Creep', loop: 'lead', text: 'The fault only gives a little at a time. Notes scrape along and jam.', set: { magnitude: 5.8, ground: 0.42, depth: 0.12, stick: 0.86, distance: 0.08, volume: -2.6 } },
      { id: 'far', name: 'Three kilometres off', loop: 'chords', text: 'First the crack of the pick, then the ground comes up at you.', set: { magnitude: 5.8, ground: 0.45, depth: 0.22, stick: 0.14, distance: 0.87, volume: -5.6 } },
      { id: 'after', name: 'Aftershocks', loop: 'picking', text: 'Every note goes on breaking after you\u2019ve left it.', set: { magnitude: 5.9, ground: 0.3, depth: 0.16, stick: 0.2, distance: 0.2, after: 0.9 } },
      { id: 'end', name: 'Nothing left standing', loop: 'chords', text: 'Everything at once. Hold Strain for a bar, then let go.', set: { magnitude: 7.2, ground: 0.8, depth: 0.2, stick: 0.3, distance: 0.45, after: 1, liquefy: 1, volume: -6.8 } },
    ],
    real: { title: 'The ground really is a distortion pedal', text: ['Shake soil gently and it follows. Shake it harder and it gives way, along the curve x / (1 + x). Earthquake engineers have worked with that curve since the sixties, and it happens to be one of the classic shapes for soft distortion. The pedal sends your guitar through two layers of it, with the note a layer of ground rings at in between.', 'The rest is real too. Magnitudes go up by ten times each. The second wave falls a second behind the first for every eight kilometres. And aftershocks come less and less often by a rule from 1894.'],
      links: [['The two waves', 'https://seismo.berkeley.edu/blog/2008/09/10/p-waves-and-s-waves-which-are-faster.html'], ['Aftershocks and Omori\u2019s rule', 'https://en.wikipedia.org/wiki/Aftershock']] },
  },
  {
    id: 'porch', name: 'Porch Light', effect: 'Ring modulator',
    line: 'The sound comes to you through beating wings.',
    picture: 'A lamp over a porch on a summer night, with insects circling it. Each one is a ring modulator, and its wings beat as fast as the sound does.',
    captions: ['', ''],
    plain: { wings: wingsAt(220), court: 0, swarm: 0, flit: 0, lamp: 0, sting: 0, spread: 0.3, dusk: 0.2, notes: 1, beat: 0, order: 0, mix: 1, volume: 0 },
    knobs: [
      { id: 'wings', name: 'Wings', show: v => { const f = wingHz(v); return (f < 9.95 ? f.toFixed(1) : Math.round(f)) + ' Hz ' + insect(f); }, help: 'How fast they beat. A butterfly makes a slow tremolo. From a bumblebee up you hear two new notes instead, one above yours and one below, usually out of tune with everything.' },
      { id: 'court', name: 'Courtship', show: orNone, help: 'Courting mosquitoes tune their wings to each other. This tunes the wings to the note you play, so the new notes fall in key. Halfway they only try.' },
      { id: 'swarm', name: 'Swarm', show: v => { const n = 1 + 8 * v; return n < 1.05 ? 'one' : n.toFixed(n % 1 < 0.05 || n % 1 > 0.95 ? 0 : 1); }, help: 'How many insects there are, up to nine. Each beats its wings at its own speed.' },
      { id: 'flit', name: 'Flit', show: orNone, help: 'How restless they are. They dart about, and the notes dart with them.' },
      { id: 'lamp', name: 'Lamp', show: orNone, help: 'Play louder and the lamp burns brighter, and that makes them fly faster. The notes sweep up as you dig in and fall as you fade.' },
      { id: 'sting', name: 'Sting', show: orNone, help: 'An octave fuzz, after the one Adrian Belew ran into his ring modulator on The Downward Spiral.' },
      { id: 'spread', name: 'Spread', show: ten, help: 'Opens the wings. The note above goes to one side and the note below to the other, and a swarm flies all around you.' },
      { id: 'dusk', name: 'Dusk', show: ten, help: 'How dark the garden is. It takes the sharp top off.' },
    ],
    choices: [{ id: 'notes', name: 'New notes', options: [[0, 'Below'], [1, 'Both'], [2, 'Above']], help: 'A ring modulator makes a note below yours and a note above it. Here you can also have just one of the two.' }, { id: 'beat', name: 'Wingbeat', options: [[0, 'Smooth'], [1, 'Snap']], help: 'Snap opens and shuts at once. Slow, it chops. Fast, it is harsher and much richer.' }, { id: 'order', name: 'Sting', options: [[0, 'First'], [1, 'Last']], help: 'First stings your guitar on its way to the wings. Last lets the wings go first and stings what comes out, which is rougher.' }],
    hold: { name: 'Lights out', help: 'Lights out. While you hold it they land, and the ring sinks to a slow flutter. Let go and they swarm back up.' },
    sounds: [
      { id: 'becoming', name: 'The Becoming', loop: 'lead', text: 'For the lead. Octave fuzz straight into the wings, nothing in key, no guitar left over.', set: { wings: wingsAt(466), sting: 0.78, flit: 0.08, spread: 0.12, dusk: 0.34, volume: -0.9 } },
      { id: 'becoming2', name: 'The Becoming, rougher', loop: 'lead', text: 'The same two boxes the other way round: wings first, then the fuzz.', set: { wings: wingsAt(466), sting: 0.62, order: 1, flit: 0.08, spread: 0.12, dusk: 0.3, volume: -5.1 } },
      { id: 'night', name: 'The Night Mare', loop: 'strum', text: 'For the rhythm part. Wings tuned to D, so an open D chord turns to bells and the others grind against it.', set: { wings: wingsAt(146.83), spread: 0.35, dusk: 0.3, mix: 0.7, volume: -1.2 } },
      { id: 'night2', name: 'The Night Mare, higher', loop: 'strum', text: 'The same, two octaves up. Glassier, and the chords come through more.', set: { wings: wingsAt(587.33), spread: 0.35, dusk: 0.35, mix: 0.52, volume: -2.6 } },
      { id: 'night3', name: 'The Night Mare, slower', loop: 'strum', text: 'Wings so slow that the strumming flutters instead of ringing.', set: { wings: wingsAt(21), spread: 0.35, dusk: 0.25, mix: 0.8, volume: -0.6 } },
      { id: 'duet', name: 'Love song', loop: 'lead', text: 'The wings tune themselves to whatever you play. It sounds like a synth that can bend.', set: { wings: wingsAt(520), court: 1, sting: 0.3, spread: 0.4, dusk: 0.35, mix: 0.8, volume: -1.8 } },
      { id: 'swarm', name: 'June bugs', loop: 'chords', text: 'Nine of them, all round your head, going for the lamp every time you strum.', set: { wings: wingsAt(330), swarm: 1, flit: 0.55, lamp: 0.42, spread: 1, dusk: 0.25, mix: 0.72 } },
      { id: 'moth', name: 'One slow moth', loop: 'chords', text: 'A flutter that crosses from side to side.', set: { wings: wingsAt(6.5), spread: 1, flit: 0.2, dusk: 0.2, mix: 0.72, volume: -1.1 } },
      { id: 'open', name: 'Both wings open', loop: 'picking', text: 'The low notes in one ear, the high ones in the other.', set: { wings: wingsAt(311.1), spread: 1, dusk: 0.3, mix: 0.62, volume: -1.7 } },
    ],
    real: { title: 'Mosquitoes tune up before they mate', text: ['Any wing that beats in front of a sound chops it up, and a ring modulator does the same with electricity. So the big knob is marked in insects: a white butterfly at 6 beats a second, a hawkmoth at 60, a bumblebee at 180, and the fastest wings ever measured, a midge\u2019s, at 1,046. Crickets sing with their wings too, up around 4,500.', 'In 2009 a team at Cornell found that a courting pair of mosquitoes sing a duet. She beats at about 400, he at about 600, and they shift until her third harmonic meets his second at 1,200. That is the Courtship knob.'],
      links: [['The mosquito duet', 'https://www.nationalgeographic.com/science/article/mosquitoes-harmonise-their-buzzing-in-love-duets'], ['The fastest wings', 'https://entnemdept.ufl.edu/walker/ufbir/chapters/chapter_09.shtml'], ['Belew\u2019s pedals on The Downward Spiral', 'https://www.theninhotline.com/archives/articles/display/554']] },
  },
  {
    id: 'helio', name: 'Heliopause', effect: 'Bit crusher',
    line: 'A space probe is sending your guitar home, and it is getting further away.',
    picture: 'A space probe with a big dish, and the photograph of a planet it is sending back. The picture comes in line by line, with as many dots and shades as the sound has.',
    captions: ['', ''],
    plain: { distance: far(44800), shades: shadesFor(6), lock: 0, noise: 0, lines: 0, line: 0.5, reply: 0, dish: 0.8, send: 0, link: 1, mix: 1, volume: 0 },
    knobs: [
      { id: 'distance', name: 'Distance', show: v => { const b = budget(v); return place(b) + ' ' + (b >= 99500 ? Math.round(b / 1000) : (b / 1000).toFixed(1)) + 'k'; }, help: 'How far out the probe is. The further, the fewer bits a second it can send: 115,200 from Jupiter, 44,800 from Saturn. The number is how many thousands you have.' },
      { id: 'shades', name: 'Shades', show: v => bitsOf(v).toFixed(1) + ' bits', help: 'What the bits are spent on. Left is one bit for each dot, so there can be a lot of dots: a bright buzz. Right is many shades but few dots: smooth, with strange notes that move the wrong way.' },
      { id: 'lock', name: 'Lock', show: orNone, help: 'Voyager locks its transmitter to the signal it hears from home. This locks the dots to the note you play, so the strange notes fall in tune and it turns into an old game console.' },
      { id: 'noise', name: 'Static', show: orNone, help: 'Bits that arrive the wrong way round. A small one crackles, a big one bangs. They come in showers, on the left and the right separately.' },
      { id: 'lines', name: 'Dropouts', show: orNone, help: 'Lines of the picture that never arrive. Earth fills the hole with the last good one, so the sound stutters. The start of a strum always gets through.' },
      { id: 'line', name: 'Line', show: v => time(0.011 * 62 ** v), help: 'How long one line is. Short ones buzz when they repeat, long ones stutter. It is also what goes round when you hold Stuck.' },
      { id: 'reply', name: 'Reply', show: orNone, help: 'Earth sends it all back, and the probe has to send it home again. Every trip costs some more of it. The further out, the longer the wait.' },
      { id: 'dish', name: 'Dish', show: ten, help: 'The antenna. A big one hears every edge, a small one only the soft middle.' },
    ],
    choices: [{ id: 'send', name: 'It sends', options: [[0, 'Every dot'], [1, 'Differences']], help: 'Past Saturn, Voyager only sent how much each dot differed from the one before. That is softer and rounder, but one wrong bit throws off the rest of the line.' }, { id: 'link', name: 'Transmitters', options: [[0, 'One'], [1, 'Two']], help: 'Voyager has two. With both on, the left and the right get one each, half a dot apart: the strange notes open up wide and the guitar stays in the middle.' }],
    hold: { name: 'Stuck', help: 'Stuck. While you hold it the probe sends the same line over and over, and each time a few more bits of it are gone.' },
    sounds: [
      { id: 'saturn', name: 'Saturn, 1980', loop: 'chords', text: 'Six thousand dots a second. Crunchy, with a second guitar moving the wrong way behind it.', set: { distance: far(44800), shades: shadesFor(7.6), dish: 0.75, volume: 0.6 } },
      { id: 'console', name: 'In lock', loop: 'lead', text: 'The dots follow your note, and your guitar becomes an old game console.', set: { distance: far(21600), shades: shadesFor(5), lock: 1, dish: 0.7, volume: 0.4 } },
      { id: 'soft', name: 'Only the differences', loop: 'picking', text: 'Round, dull and a little broken, like a cassette left in the sun.', set: { distance: far(29900), shades: shadesFor(3), send: 1, noise: 0.22, dish: 0.42, reply: 0.25, volume: 4.5 } },
      { id: 'losing', name: 'Losing the signal', loop: 'chords', text: 'Lines go missing and the last good one jumps in.', set: { distance: far(60000), shades: shadesFor(6), noise: 0.5, lines: 0.62, line: 0.5, dish: 0.8, volume: -0.5 } },
      { id: 'onebit', name: 'One bit', loop: 'lead', text: 'Just on or off. The nastiest fuzz there is.', set: { distance: far(40000), shades: 0, dish: 0.6, volume: -2.4 } },
      { id: 'beyond', name: 'Past the edge', loop: 'picking', text: 'Almost no bits left, and every echo comes back with fewer.', set: { distance: far(4200), shades: shadesFor(2.6), noise: 0.2, reply: 0.5, dish: 0.55, mix: 0.62, volume: -2.3 } },
    ],
    real: { title: 'It happened to Voyager 1', text: ['Every time a probe doubles its distance, only a quarter of its signal is left, so it has to send more slowly. Voyager had 115,200 bits a second at Jupiter and 44,800 at Saturn. Both probes have now left the bubble the sun blows around itself (its edge is called the heliopause) and send 160 a second. That is too few for any sound, so the knob stops at 1,200.', 'In November 2023 Voyager 1 began to send the same pattern of ones and zeros over and over, \u201cas if it were stuck\u201d, NASA wrote. One memory chip had died. It took five months to talk it round. That is the switch on the right.'],
      links: [['What NASA wrote', 'https://science.nasa.gov/blogs/voyager/2023/12/12/engineers-working-to-resolve-issue-with-voyager-1-computer-2/'], ['How Voyager phones home (PDF)', 'https://voyager.gsfc.nasa.gov/Library/DeepCommo_Chapter3--141029.pdf']] },
  },
];
for (const p of PEDALS) { p.knobs.push(mixKnob, volumeKnob); for (const k of p.knobs) { k.to ??= v => v; k.from ??= v => v; } }

/** Everything the engine needs for one sound. */
const settingsOf = (pedal, sound) => ({ pedal: pedal.id, ...pedal.plain, ...sound?.set });
Object.assign(globalThis, { PEDALS, settingsOf });
}
