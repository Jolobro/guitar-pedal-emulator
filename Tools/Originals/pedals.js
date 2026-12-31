// What the page shows of each pedal: its knobs, what they say, and the sounds to start from. The sound itself is in engine.js.
{
const BEAT = 4 / 2.993;                                         // the loops run at 80 beats a minute
const ten = v => (v * 10).toFixed(1), signed = (v, unit, digits = 1) => (v > 0 ? '+' : v < 0 ? '\u2212' : '') + Math.abs(v).toFixed(digits) + unit;
const time = s => s < 0.0995 ? (s * 1000).toFixed(s < 0.01 ? 1 : 0) + ' ms' : s < 1 ? Math.round(s * 1000) + ' ms' : s.toFixed(1) + ' s';
const middle = (span, step) => ({ middle: true, to: v => { const x = (v * 2 - 1) * span; return Math.abs(x) < span * 0.025 ? 0 : step ? Math.round(x / step) * step : x; }, from: x => (x / span + 1) / 2 });
const mixKnob = { id: 'mix', name: 'Mix', show: v => v < 0.005 ? 'dry only' : v > 0.995 ? 'effect only' : Math.abs(v - 0.5) < 0.006 ? 'half, half' : v < 0.5 ? Math.round(v * 200) + '% effect' : Math.round(200 - v * 200) + '% dry', help: 'In the middle you hear your guitar and the effect, both in full. Left takes the effect down, right takes the guitar away.' };
const volumeKnob = { id: 'volume', name: 'Volume', to: v => v * 36 - 24, from: d => (d + 24) / 36, show: d => signed(d, ' dB'), help: 'How loud it comes out.' };

const clockSpeed = hz => Math.log(hz / 0.15) / Math.log(400), meetIn = s => Math.log(s / 2) / Math.log(45);

const PEDALS = [
  {
    id: 'ice', name: 'Thin Ice', effect: 'Reverb',
    line: 'Every note you pick is a stone skimming across a frozen lake.',
    picture: 'A frozen lake at dusk, seen from the shore. Every pick sends rings over the ice, white high notes in front and blue low notes behind. Cracks run through it when the ice gives way.',
    captions: ['high notes run ahead', 'low notes follow'],
    plain: { chirp: 0.8, stone: 0.4, lake: 0.35, decay: 0.45, melt: 0, crack: 0, snow: 0.3, mix: 0.5, volume: 0 },
    knobs: [
      { id: 'chirp', name: 'Chirp', show: ten, help: 'How far the ice pulls a note apart. High notes cross it faster than low ones, so a pick turns into a falling \u201cpew\u201d. At zero it is open water: just echoes and reverb.' },
      { id: 'stone', name: 'Stone', show: v => v < 0.01 ? 'none' : ten(v), help: 'Every pick also throws a real stone. It skips over the ice with a \u201cpew\u201d for each bounce, faster and faster. Hard picks skip further.' },
      { id: 'lake', name: 'Lake', show: v => time(0.045 * 18 ** v), help: 'How long the sound takes to cross. A pond is a metallic ring. A big lake gives separate echoes, each one more stretched out than the last.' },
      { id: 'decay', name: 'Decay', show: v => time(0.4 * 75 ** v), help: 'How long it takes to die away.' },
      { id: 'melt', name: 'Melt', ...middle(12, 0), to: v => { const x = v * 24 - 12; return Math.abs(x) < 0.35 ? 0 : Math.abs(x) < 1.5 ? Math.round(x * 10) / 10 : Math.round(x); }, show: v => v === 0 ? 'off' : signed(v, ' st', v % 1 ? 1 : 0), help: 'The pitch moves by this much on every crossing. Left sinks, right rises. A full octave right is a shimmer, a full octave left drops through the floor.' },
      { id: 'crack', name: 'Crack', show: ten, help: 'Playing puts strain on the ice until it gives. Harder picking brings the next crack closer. It only cracks when you play.' },
      { id: 'snow', name: 'Snow', show: ten, help: 'Snow on the ice swallows the high notes. None is glassy, a thick layer is dark and far away.' },
    ],
    hold: { name: 'Freeze', help: 'Freeze. While you hold it, the sound on the lake stays there for good, and what you play next stays dry on top of it. With Melt turned it piles up on itself, layer over layer.' },
    sounds: [
      { id: 'skim', name: 'Skimming stones', loop: 'picking', text: 'Each note shoots off over the ice and comes back a little more bent.', set: { chirp: 0.9, stone: 0.45, lake: 0.42, decay: 0.42, snow: 0.22, mix: 0.46, volume: -4.7 } },
      { id: 'laser', name: 'Laser pond', loop: 'lead', text: 'A tiny pond with no snow on it. All zap.', set: { chirp: 1, stone: 0.9, lake: 0.12, decay: 0.3, snow: 0.05, mix: 0.74, volume: -5.7 } },
      { id: 'thaw', name: 'Falling through', loop: 'chords', text: 'The tail sinks an octave on every crossing, down into the dark.', set: { chirp: 0.55, stone: 0, lake: 0.5, decay: 0.72, melt: -12, snow: 0.35, mix: 0.56, volume: -2.2 } },
      { id: 'aurora', name: 'Northern lights', loop: 'chords', text: 'The tail climbs an octave each time instead, and turns to glass.', set: { chirp: 0.5, stone: 0, lake: 0.55, decay: 0.72, melt: 12, snow: 0.42, mix: 0.5, volume: -3.4 } },
      { id: 'crackup', name: 'It won\u2019t hold', loop: 'chords', text: 'Dig in and the ice splits under you, with cracks shooting off to both sides.', set: { chirp: 0.92, stone: 0.15, lake: 0.6, decay: 0.55, crack: 0.8, snow: 0.2, mix: 0.5, volume: -5.6 } },
    ],
    real: { title: 'Lakes really do go \u201cpew\u201d', text: ['Skim a stone over a frozen lake and it answers with a laser sound. Ice is a stiff plate, and in a stiff plate short waves outrun long ones. So the high part of the click reaches you first and the low part arrives last.', 'The pedal sends your guitar through the same delay law, once for every crossing of the lake. The film sound for the first Star Wars lasers came from the same effect in a steel cable, hit with a hammer.'],
      links: [['Why frozen lakes chirp', 'https://www.livescience.com/48309-acoustics-of-ice-skipping-rocks.html'], ['The wave equation for floating ice', 'https://tc.copernicus.org/articles/15/2939/2021/']] },
  },
  {
    id: 'flock', name: 'Murmuration', effect: 'Delay',
    line: 'Every echo is a bird. The flock really flies, and it can be startled.',
    picture: 'A flock of starlings over a marsh at sunset. Each bird is one echo of the guitar: its place in the sky is the place of its echo, and it bends in pitch as it flies toward you or away.',
    captions: ['every bird is one echo', ''],
    plain: { birds: 0.6, distance: 0, scatter: 0.4, wind: 0.45, flutter: 0.2, startle: 0, song: 0, back: 0, mix: 0.5, volume: 0 },
    knobs: [
      { id: 'birds', name: 'Birds', show: v => { const n = Math.round(1 + 47 * v ** 1.7); return n === 1 ? 'one' : n; }, help: 'How many echoes there are, from a single bird to forty-eight.' },
      { id: 'distance', name: 'Distance', show: v => v < 0.02 ? 'overhead' : time(0.9 * v ** 1.6), help: 'How far away the flock is: the wait before the first echo.' },
      { id: 'scatter', name: 'Scatter', show: v => time(0.0025 * 480 ** v), help: 'How far apart they fly. Close together they are a thick chorus. Spread out they are a cloud of echoes.' },
      { id: 'wind', name: 'Wind', show: v => (0.12 * 32 ** v).toFixed(1) + 'x', help: 'How fast they fly.' },
      { id: 'flutter', name: 'Flutter', show: ten, help: 'How much the pitch bends with every wingbeat and every turn.' },
      { id: 'startle', name: 'Startle', show: ten, help: 'A hard pick frightens the flock. The birds burst apart in all directions with their pitches flying, then find each other again.' },
      { id: 'song', name: 'Song', show: v => v < 0.03 ? 'none' : Math.round(Math.min(1, Math.max(0, (v * 1.02 - 0.04) / 0.84 + 0.04)) * 100) + '% sing', help: 'How many of the birds sing an octave higher.' },
      { id: 'back', name: 'Return', show: ten, help: 'The flock echoes its own echoes. High settings never quite die away.' },
    ],
    hold: { name: 'Hawk', help: 'Hawk. While you hold it, a hawk chases the flock through your sound. Let go and they settle down.' },
    sounds: [
      { id: 'dusk', name: 'Dusk', loop: 'chords', text: 'A tight flock overhead. A chorus with forty voices that never repeats itself.', set: { birds: 0.9, scatter: 0.47, wind: 0.5, flutter: 0.3, mix: 0.62, volume: -1.5 } },
      { id: 'startled', name: 'Startled', loop: 'chords', text: 'Every hard strum scatters them, and the chord explodes and comes back together.', set: { birds: 0.85, scatter: 0.4, wind: 0.62, flutter: 0.28, startle: 0.9, mix: 0.68, volume: -0.2 } },
      { id: 'faded', name: 'Sun-faded tape', loop: 'picking', text: 'A handful of slow birds flying close. The whole guitar leans in and out of tune like an old holiday film.', set: { birds: 0.24, scatter: 0.36, wind: 0.36, flutter: 0.6, mix: 0.9, volume: 1 } },
      { id: 'cloud', name: 'Rolling cloud', loop: 'picking', text: 'Spread over a whole second. The notes come back out of order.', set: { birds: 0.72, distance: 0.25, scatter: 0.93, wind: 0.45, flutter: 0.16, back: 0.35, mix: 0.44, volume: -2.3 } },
      { id: 'lonely', name: 'One lost bird', loop: 'lead', text: 'A single echo that wanders off and drifts out of tune.', set: { birds: 0, distance: 0.56, scatter: 0.72, wind: 0.6, flutter: 0.52, back: 0.62, mix: 0.42, volume: -2.9 } },
      { id: 'dawn', name: 'Dawn chorus', loop: 'picking', text: 'Most of them sing an octave up, and all at once.', set: { birds: 0.8, distance: 0.1, scatter: 0.8, wind: 0.5, flutter: 0.3, song: 0.75, back: 0.45, mix: 0.48, volume: -3.1 } },
    ],
    real: { title: 'Each bird watches seven others', text: ['Starlings turn together without a leader. A field study found that each one keeps track of its six or seven nearest neighbours, however far away those are. That holds the flock together better than watching everyone within a fixed distance.', 'The pedal flies forty-eight birds by that rule. A bird\u2019s distance is its echo time and its place in the sky is its place in the stereo picture. When it flies away from you its pitch drops, as a passing car\u2019s does.'],
      links: [['The starling study, 2008', 'https://pmc.ncbi.nlm.nih.gov/articles/PMC2234121']] },
  },
  {
    id: 'clocks', name: 'Twelve Clocks', effect: 'Tremolo',
    line: 'Twelve pendulums, each opening and closing its own slice of your sound.',
    picture: 'Twelve pendulums hanging from one brass beam, long ones for low notes on the left and short ones for high notes on the right. Each lights up when it lets its slice of the sound through.',
    captions: ['low notes', 'high notes'],
    plain: { speed: clockSpeed(2 * BEAT), meet: meetIn(12), depth: 1, strike: 0, pull: 0, knock: 0, spread: 0.7, mix: 1, volume: 0 },
    knobs: [
      { id: 'speed', name: 'Speed', show: v => { const f = 0.15 * 400 ** v; return f < 10 ? f.toFixed(2) + ' Hz' : Math.round(f) + ' Hz'; }, help: 'How fast the slowest clock swings. The others are each a hair faster. Turned right up they blur into a buzz.' },
      { id: 'meet', name: 'Meet', show: v => time(2 * 45 ** v), help: 'The clocks drift apart and make patterns. After this long they all swing together again for a moment.' },
      { id: 'depth', name: 'Depth', show: ten, help: 'How far each swing closes the gate.' },
      { id: 'strike', name: 'Strike', ...middle(1, 0), show: v => v === 0 ? 'swing' : v > 0 ? 'strike ' + ten(v) : 'swell ' + ten(-v), help: 'What a clock does to its slice. Middle swings it gently. Right strikes it like a bell and turns chords into a music box. Left plays it backwards: it swells and is cut off.' },
      { id: 'pull', name: 'Pull', show: ten, help: 'All twelve hang from one beam and tug at each other through it. A little makes them bunch up and slip apart. A lot locks them into one hard tremolo.' },
      { id: 'knock', name: 'Knock', show: ten, help: 'A strum knocks the pendulums back to the top of their swing, so every chord starts together and then unravels.' },
      { id: 'spread', name: 'Spread', show: ten, help: 'Hangs the clocks alternately left and right.' },
    ],
    hold: { name: 'Stop time', help: 'Stop time. While you hold it, the chord you just played hangs there forever, and the clocks go on playing it. You can play over it.' },
    sounds: [
      { id: 'box', name: 'Music box', loop: 'chords', text: 'Strum once and the clocks pick the chord apart, note by note.', set: { speed: clockSpeed(2 * BEAT), meet: meetIn(7), strike: 0.75, knock: 1, spread: 0.85, volume: 1 } },
      { id: 'wave', name: 'Pendulum wave', loop: 'chords', text: 'Smooth swings that start as one, ripple, fall into chaos and find each other again.', set: { speed: clockSpeed(3 * BEAT), meet: meetIn(12), strike: 0, spread: 0.7, volume: -0.7 } },
      { id: 'backwards', name: 'Winding back', loop: 'picking', text: 'Every slice swells up and is cut off, like a tape running the wrong way.', set: { speed: clockSpeed(BEAT), meet: meetIn(9), strike: -0.7, knock: 0.8, spread: 0.8, volume: 3.6 } },
      { id: 'odd', name: 'Odd sympathy', loop: 'chords', text: 'Pulling at each other just hard enough to almost agree. They lurch in and out of step.', set: { speed: clockSpeed(4 * BEAT), meet: meetIn(5), strike: 0.35, pull: 0.5, spread: 0.6, volume: 1.1 } },
      { id: 'swarm', name: 'Brass insects', loop: 'lead', text: 'Far too fast for clocks. Each slice buzzes at a slightly different rate.', set: { speed: clockSpeed(31), meet: meetIn(2.2), strike: 0.3, spread: 1, mix: 0.8, volume: -2.1 } },
    ],
    real: { title: 'Clocks on one beam', text: ['Hang pendulums of slightly different lengths in a row, let go of them together, and they snake, scatter and line up again on their own. It is an old physics demonstration. Here each pendulum holds a gate over one slice of the sound, low to high.', 'In 1665 Christiaan Huygens found that two clocks hung from the same beam fell into rhythm by themselves, always swinging in opposite directions. He called it an \u201codd sympathy\u201d. That is the Pull knob, except that these twelve end up swinging together.'],
      links: [['The story of Huygens\u2019s clocks', 'https://physicsworld.com/a/the-secret-of-the-synchronized-pendulums/']] },
  },
  {
    id: 'siren', name: 'All Clear', effect: 'Pitch synth',
    line: 'An air raid siren with a heavy motor, chasing whatever note you play.',
    picture: 'Rooftops at first light with up to six air raid sirens on poles. Each horn lights up and sends out rings when it sounds, and a line behind it draws the pitch it is chasing.',
    captions: ['', ''],
    plain: { weight: 0.4, row: 1, octave: 0, town: 0, breath: 0.35, distance: 0.15, turn: 0, grit: 0.1, mix: 0.5, volume: 0 },
    knobs: [
      { id: 'weight', name: 'Weight', show: v => time(0.012 * 300 ** v), help: 'How heavy the spinning part is. Light follows your playing like a synth. Heavy winds up slowly, never quite gets there, and moans all the way down when you stop.' },
      { id: 'town', name: 'Town', show: v => { const n = 1 + 5 * v; return n < 1.05 ? 'one siren' : (Math.round(n * 10) / 10) + ' sirens'; }, help: 'More sirens, each on its own roof, with its own weight, starting a little late and a little out of tune.' },
      { id: 'breath', name: 'Breath', show: v => v < 0.005 ? 'air' : v > 0.995 ? 'guitar' : Math.round(v * 100) + '% guitar', help: 'What is blown through the siren. Left is plain air. Right is your guitar, chopped up by the spinning holes. It turns to metal while the motor hunts and snaps into tune when it arrives.' },
      { id: 'grit', name: 'Grit', show: ten, help: 'A worn-out motor. The tones grind against each other.' },
      { id: 'distance', name: 'Distance', show: v => v < 0.005 ? 'on the roof' : ten(v), help: 'How far across town it is. The wind takes some of it, and it comes back off the walls.' },
      { id: 'turn', name: 'Turn', show: v => v < 0.01 ? 'still' : (v * v * 9).toFixed(v < 0.35 ? 2 : 1) + ' Hz', help: 'The horn turns on its pole and sweeps past you.' },
    ],
    choices: [{ id: 'octave', name: 'Octave', options: [[-1, '\u22121'], [0, '0'], [1, '+1'], [2, '+2']], help: 'Where the siren sings, compared with the note you play.' }, { id: 'row', name: 'Second row', options: [[0, 'Off'], [1, 'Minor 3rd'], [2, 'Major 3rd'], [3, '4th'], [4, '5th'], [5, 'Octave']], help: 'A siren has two rings of holes, and with a different number in each it sings two notes at once. Six against five gives the minor third that makes air raid sirens sound the way they do.' }],
    hold: { name: 'Crank', help: 'Crank. While you hold it the motor runs away to full speed, whatever you play. Let go and it comes back down to your note.' },
    sounds: [
      { id: 'lone', name: 'Lone siren', loop: 'lead', text: 'One siren under your guitar, always a little behind you.', set: { weight: 0.48, row: 1, breath: 0.25, distance: 0.2, mix: 0.44, volume: -1.6 } },
      { id: 'ghost', name: 'Ghost in the wires', loop: 'lead', text: 'One ring of holes, far enough off to go soft. It glides between your notes like a theremin.', set: { weight: 0.42, row: 0, octave: 1, breath: 0, distance: 0.42, grit: 0, mix: 0.5, volume: -2.4 } },
      { id: 'town', name: 'Whole town', loop: 'chords', text: 'Six of them, all late, all slightly off, none of them agreeing.', set: { weight: 0.66, row: 1, octave: 1, town: 1, breath: 0.1, distance: 0.5, turn: 0.14, mix: 0.5, volume: -2.3 } },
      { id: 'rotor', name: 'Rotor synth', loop: 'lead', text: 'A featherweight motor blown by the guitar itself. Fast, metallic and rude.', set: { weight: 0.13, row: 5, octave: -1, breath: 0.5, grit: 0.4, distance: 0, mix: 0.86, volume: 1.1 } },
      { id: 'far', name: 'Far side of town', loop: 'picking', text: 'Something is wailing a long way off, and the wind keeps taking it.', set: { weight: 0.75, row: 1, octave: 1, town: 0.4, breath: 0.05, distance: 1, turn: 0.2, mix: 0.4, volume: -1.1 } },
      { id: 'fire', name: 'Motor on fire', loop: 'lead', text: 'Everything grinding. Hold Crank and hang on.', set: { weight: 0.3, row: 3, town: 0.2, breath: 0.6, grit: 0.95, distance: 0.1, turn: 0.72, mix: 0.7, volume: -2.7 } },
    ],
    real: { title: 'Holes, air and a heavy wheel', text: ['The old kind of siren has no speaker. A wheel full of holes spins in front of another set of holes and chops the air into a note. Faster means higher, and the wheel is heavy, so it can only get to a pitch by sliding there.', 'Two rings with six holes against five sing a minor third apart, which designers liked because it sounds ominous. In wartime Britain one long, steady note meant the raid was over: the all clear.'],
      links: [['How sirens work', 'https://civildefencemuseum.ca/how-sirens-work']] },
  },
];
for (const p of PEDALS) { p.knobs.push(mixKnob, volumeKnob); for (const k of p.knobs) { k.to ??= v => v; k.from ??= v => v; } }

/** Everything the engine needs for one sound. */
const settingsOf = (pedal, sound) => ({ pedal: pedal.id, ...pedal.plain, ...sound?.set });
Object.assign(globalThis, { PEDALS, settingsOf });
}
