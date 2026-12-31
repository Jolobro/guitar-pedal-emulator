// Paints Dew Point's panel: a meadow under a blue sky, seen by someone who's half under water.
//   scene <folder> [pixels to a panel pixel, 3]
// Everything here is in panel pixels, from the top left corner. Positions have to match DewPointFace.cpp.
#include "paint.h"

constexpr int W = 660, H = 450;
constexpr float shore = 172, line = 196, topRows = 230; // where the lake begins; where the water stands with Tide at 0; how far down the picture above it goes
const V2 sun { 506, 26 };

static float bump (float x, float at, float wide) { const auto t = (x - at) / wide; return std::exp (-t * t); }

//==============================================================================
static V3 skyAt (float x, float y)
{
    const auto t = clamp01 (y / 164);
    const auto top = hex (0x0f5fc4), middle = hex (0x36a0ee), low = hex (0xc4f0ff);
    auto c = t < 0.52f ? mix (top, middle, t / 0.52f) : mix (middle, low, smooth (0.50f, 1.0f, t));
    const auto d = std::hypot (x - sun.x, y - sun.y);
    return c + V3 (1.0f, 0.96f, 0.84f) * (2.2f * std::exp (-d * d / (2 * 11 * 11)) + 0.55f * std::exp (-d / 34) + 0.20f * std::exp (-d / 120));
}

/** Clouds with a flat bottom and a heaped top, looked at from below. */
static float cloudAt (V3 p, float cover)
{
    constexpr float base = 1.0f, top = 1.95f;
    const auto up = (p.y - base) / (top - base);
    if (up <= 0 || up >= 1) return 0;
    const auto big = fbm (p * 0.95f + V3 (3.7f, 0, 11.3f), 3), fine = fbm (p * V3 (3.9f, 3.5f, 3.9f) + V3 (0, 7, 0), 5);
    const auto body = big + 0.30f * (fine - 0.46f) - (0.56f - cover) - 0.17f * up;
    return clamp01 (11.0f * body) * smooth (0, 0.10f, up) * smooth (1.0f, 0.55f, up);
}

static void paintSky (Canvas& c)
{
    const auto toSun = normalize ({ 0.42f, 0.72f, -0.30f });
    parallel (std::min (c.h, (int) (topRows * c.scale)), [&] (int py)
    {
        for (int px = 0; px < c.w; ++px)
        {
            const auto x = (px + 0.5f) / c.scale, y = (py + 0.5f) / c.scale;
            auto colour = skyAt (x, y);

            // clouds
            const auto d = normalize ({ (x - 330) / 420, (163 - y) / 420, 1 });
            if (d.y > 0.018f)
            {
                const auto from = 1.0f / d.y, to = std::min (1.95f / d.y, from + 14.0f);
                constexpr int steps = 110;
                const auto step = (to - from) / steps;
                // open blue behind the name, more clouds further down and to the right
                const auto cover = 0.052f - 0.18f * bump (x, 120, 175) * bump (y, 22, 50) + 0.10f * bump (x, 372, 80) * bump (y, 78, 40) + 0.07f * bump (x, 640, 70) * bump (y, 40, 60) - 0.12f * bump (x, sun.x, 74) * bump (y, sun.y, 44);
                auto through = 1.0f;
                V3 light;
                auto t = from + step * hash01 (px, py, 5);
                for (int i = 0; i < steps && through > 0.02f; ++i, t += step)
                {
                    const auto p = d * t;
                    const auto density = cloudAt (p, cover);
                    if (density <= 0.004f) continue;
                    auto shade = 0.0f;
                    for (int j = 1; j <= 5; ++j)
                        shade += cloudAt (p + toSun * (0.075f * j * j * 0.45f + 0.05f), cover);
                    const auto lit = std::exp (-0.62f * shade), up = clamp01 ((p.y - 1.0f) / 0.95f);
                    const auto colourHere = V3 (1.34f, 1.30f, 1.22f) * (0.06f + 1.02f * lit) + mix (hex (0x7fb2e6), hex (0xd8efff), up) * 0.50f;
                    const auto haze = 1 - std::exp (-0.045f * t);
                    const auto absorbed = 1 - std::exp (-density * step * 9.0f);
                    light += mix (colourHere, hex (0xd2f2ff), haze) * (through * absorbed);
                    through *= 1 - absorbed;
                }
                const auto far = smooth (0.018f, 0.06f, d.y);
                colour = mix (colour, colour * through + light, far);
            }
            // ribbons of light, the way they used to run across every desktop
            const auto ribbon = [&] (float centre, float height, V3 low, V3 high, float strength, float streaks)
            {
                const auto up = centre - y;
                if (up < -3 || up > 4.5f * height) return;
                const auto edge = smooth (-1.3f, 0.7f, up), fade = std::exp (-std::max (0.0f, up) / height), rim = 0.8f * std::exp (-std::pow (up / 1.5f, 2.0f));
                const auto rays = 0.72f + 0.56f * noise ({ x * streaks + up * 0.05f, 0.3f, 4 });
                const auto ends = smooth (-10, 90, x) * smooth (W + 60, W - 120, x);
                const auto amount = clamp01 (strength * edge * (fade * rays + rim) * ends);
                colour = colour * (1 - 0.55f * amount) + mix (low, high, clamp01 (up / (1.5f * height))) * (1.15f * amount);
            };
            const auto wave = [&] (float a, float b, float phase) { return a * std::sin (x * b + phase); };
            ribbon (139 - 0.150f * x + wave (15, 0.0118f, 0.2f), 17, hex (0x7dff9a), hex (0x3fd2ff), 0.78f, 0.13f);
            ribbon (158 - 0.200f * x + wave (19, 0.0100f, 1.7f), 9, hex (0xf2ffd2), hex (0x9cf7da), 0.70f, 0.20f);
            ribbon (112 - 0.115f * x + wave (11, 0.0139f, 4.2f), 25, hex (0x8fe6ff), hex (0xb39bff), 0.36f, 0.09f);

            c.at (px, py) = colour;
            c.cover (px, py) = 1;
        }
    });
}

//==============================================================================
static float farHill (float x) { return 152 - 7 * std::sin (x * 0.0115f + 0.9f) - 4 * std::sin (x * 0.029f + 0.4f) - 9 * bump (x, 420, 120); }
static float middleHill (float x) { return 163 - 47 * bump (x, 158, 150) - 27 * bump (x, 598, 104) + 2.4f * std::sin (x * 0.034f); }
static float nearHill (float x) { return 178 - 34 * bump (x, 6, 128) - 25 * bump (x, 662, 92) + 1.4f * std::sin (x * 0.05f + 1); }

/** One blade, from its root to its tip, bent over. */
static void blade (Canvas& c, V2 root, V2 bend, V2 tip, float wide, V3 low, V3 high, float alpha, float rib = 0)
{
    const auto s = c.scale;
    const int steps = std::max (3, (int) (std::hypot (tip.x - root.x, tip.y - root.y) * s * 1.4f));
    const auto at = [&] (float t) { const auto u = 1 - t; return V2 { u * u * root.x + 2 * u * t * bend.x + t * t * tip.x, u * u * root.y + 2 * u * t * bend.y + t * t * tip.y }; };
    // each row of the canvas gets the part of the blade that crosses it
    std::vector<std::array<float, 4>> spans; // y, x, half width, t
    auto last = at (0);
    for (int i = 1; i <= steps; ++i)
    {
        const auto t = (float) i / steps;
        const auto p = at (t);
        const auto half = 0.5f * wide * s * std::pow (1 - t, 0.62f) * (0.72f + 0.28f * std::min (1.0f, 6 * t));
        const auto x0 = last.x * s, y0 = last.y * s, x1 = p.x * s, y1 = p.y * s;
        const auto len = std::max (0.01f, std::hypot (x1 - x0, y1 - y0)), nx = -(y1 - y0) / len, ny = (x1 - x0) / len;
        const int fx = (int) std::floor (std::min (x0, x1) - half - 1), tx = (int) std::ceil (std::max (x0, x1) + half + 1);
        const int fy = (int) std::floor (std::min (y0, y1) - half - 1), ty = (int) std::ceil (std::max (y0, y1) + half + 1);
        for (int y = std::max (0, fy); y <= std::min (c.h - 1, ty); ++y)
            for (int x = std::max (0, fx); x <= std::min (c.w - 1, tx); ++x)
            {
                const auto dx = x + 0.5f - x0, dy = y + 0.5f - y0;
                const auto along = (dx * (x1 - x0) + dy * (y1 - y0)) / len;
                if (along < 0 || along >= len) continue;
                const auto across = dx * nx + dy * ny, cov = clamp01 (half + 0.5f - std::abs (across));
                if (cov <= 0) continue;
                const auto u = half > 0.6f ? across / half : 0.0f;
                auto colour = mix (low, high, std::pow (t, 0.8f)) * (1 + 0.30f * u);
                if (rib > 0)
                    colour = colour * (1 - 0.35f * std::exp (-u * u * 60)) + V3 (1, 1, 0.9f) * (rib * bump (u, 0.45f, 0.22f) * (0.25f + 0.75f * t));
                c.over (x, y, colour, cov * alpha);
            }
        last = p;
    }
}

struct Look { V3 crest, foot; float haze, size, lean; int blades; };

static void paintHill (Canvas& c, float (*top) (float), float bottom, const Look& look, uint32_t seed)
{
    const auto shadeAt = [&] (float x, float y)
    {
        const auto t = top (x), slope = (top (x + 3) - top (x - 3)) / 6, down = clamp01 ((y - t) / std::max (6.0f, bottom - t));
        const auto patches = 0.80f + 0.42f * fbm ({ x * 0.03f, y * 0.11f, (float) seed }, 4);
        auto colour = mix (look.crest, look.foot, std::pow (down, 0.72f)) * (1.0f - 0.75f * slope) * patches;
        return mix (colour, hex (0xbfeaf7), look.haze);
    };
    parallel (std::min (c.h, (int) (topRows * c.scale)), [&] (int py)
    {
        for (int px = 0; px < c.w; ++px)
        {
            const auto x = (px + 0.5f) / c.scale, y = (py + 0.5f) / c.scale, edge = (y - top (x)) * c.scale + 0.5f;
            if (edge > 0) c.over (px, py, shadeAt (x, y), clamp01 (edge));
        }
    });
    Random random (seed);
    struct Root { V2 p; float a, b, d; };
    std::vector<Root> roots;
    for (int i = 0; i < look.blades; ++i)
    {
        const auto x = random.between (-4, W + 4), t = top (x);
        const auto down = std::pow (random.next(), 0.85f);
        const auto y = mix (t + 0.5f, std::max (t + 1, bottom + 2), down);
        if (y > bottom + 3) continue;
        roots.push_back ({ { x, y }, random.next(), random.next(), random.next() });
    }
    std::sort (roots.begin(), roots.end(), [] (const Root& a, const Root& b) { return a.p.y < b.p.y; });
    for (const auto& r : roots)
    {
        const auto near = clamp01 ((r.p.y - top (r.p.x)) / std::max (10.0f, bottom - top (r.p.x)));
        const auto tall = look.size * (0.55f + 0.9f * r.a) * (0.55f + 0.75f * near), over = (r.b - 0.42f + look.lean) * tall * 0.75f;
        const auto shade = shadeAt (r.p.x, r.p.y) * (0.72f + 0.62f * r.d);
        const auto tipColour = mix (shade * 1.35f, hex (0xeaff8a), 0.20f * (1 - look.haze));
        blade (c, r.p, { r.p.x + 0.15f * over, r.p.y - 0.65f * tall }, { r.p.x + over, r.p.y - tall }, 0.30f + 0.11f * tall, shade * 0.82f, tipColour, 0.85f);
    }
}

static void paintCity (Canvas& c)
{
    Random random (12);
    struct Tower { float x, wide, tall; int kind; };
    std::vector<Tower> towers;
    for (float x = 344; x < 478; x += random.between (5, 11))
        towers.push_back ({ x, random.between (3.6f, 7.5f), 9 + (9 + 34 * std::pow (random.next(), 1.7f)) * (0.35f + 0.75f * bump (x, 412, 46)), (int) (3 * random.next()) });
    parallel (std::min (c.h, (int) (topRows * c.scale)), [&] (int py)
    {
        for (int px = 0; px < c.w; ++px)
        {
            const auto x = (px + 0.5f) / c.scale, y = (py + 0.5f) / c.scale;
            for (const auto& t : towers)
            {
                const auto foot = farHill (t.x) + 9, u = (x - t.x) / t.wide; // -0.5 .. 0.5
                if (std::abs (u) > 0.6f || y > foot) continue;
                const auto up = (foot - y) / t.tall;
                const auto roof = t.kind == 0 ? 1 - 1.1f * u * u : t.kind == 1 ? 1 - 0.30f * (u + 0.5f) : 1 - 0.5f * std::abs (u);
                const auto half = 0.5f * (t.kind == 2 ? 1 - 0.55f * up * up : 1.0f);
                const auto cov = clamp01 ((half - std::abs (u)) * t.wide * c.scale + 0.5f) * clamp01 ((roof - up) * t.tall * c.scale + 0.5f);
                if (cov <= 0) continue;
                auto glass = mix (hex (0x9fd4ef), hex (0xf4fdff), clamp01 (0.5f + u + 0.25f * up));
                glass = mix (glass, hex (0x6fb9e4), 0.25f * (std::fmod (y * 1.0f, 2.0f) < 0.7f ? 1.0f : 0.0f));
                c.over (px, py, mix (glass, hex (0xc9efff), 0.42f), 0.92f * cov);
            }
        }
    });
}

static void dewDrop (Canvas& c, const Canvas& was /* what shows through it, upside down */, V2 at, float r)
{
    const auto s = c.scale;
    for (int y = (int) ((at.y - r - 2) * s); y <= (int) ((at.y + r + 3) * s); ++y)
        for (int x = (int) ((at.x - r - 2) * s); x <= (int) ((at.x + r + 2) * s); ++x)
        {
            const auto u = ((x + 0.5f) / s - at.x) / r, v = ((y + 0.5f) / s - at.y) / r, d = std::hypot (u, v);
            const auto shadow = std::hypot (u - 0.1f, v - 0.35f);
            if (d >= 1 && shadow < 1.25f) c.over (x, y, V3 (0.01f, 0.05f, 0.0f), 0.30f * smooth (1.25f, 0.85f, shadow));
            const auto cov = clamp01 ((1 - d) * r * s + 0.5f);
            if (cov <= 0) continue;
            const auto z = std::sqrt (std::max (0.0f, 1 - d * d));
            const auto bent = was.sample ((at.x - u * r * (1.6f - 0.5f * z)) * s, (at.y - v * r * (1.6f - 0.5f * z)) * s);
            auto colour = mix (bent, V3 (0.9f, 1.0f, 0.95f), 0.10f) * (0.70f + 0.75f * smooth (-0.6f, 0.9f, v)) + V3 (1) * (0.42f * std::pow (d, 7.0f));
            colour += V3 (1.5f) * smooth (0.30f, 0.12f, std::hypot ((u + 0.32f) * 1.0f, (v + 0.42f) * 1.35f));
            colour += V3 (0.6f) * smooth (0.20f, 0.05f, std::hypot (u - 0.42f, v - 0.45f));
            c.over (x, y, colour, cov);
        }
}

/** The grass right in front of the lens. */
static void paintNearGrass (Canvas& c, const Canvas& behind)
{
    Random random (77);
    struct Blade { V2 root, bend, tip; float wide; V3 low, high; };
    std::vector<Blade> blades;
    const auto clump = [&] (float from, float to, float reach, int count, float lean)
    {
        for (int i = 0; i < count; ++i)
        {
            const auto u = random.next(), x = mix (from, to, u), edge = 1 - std::abs (2 * u - 1) * 0.35f;
            const auto tall = reach * (0.42f + 0.60f * random.next()) * edge, over = (random.next() - 0.5f + lean) * tall * 0.95f;
            const auto front = (float) i / count;
            const auto low = mix (hex (0x0d5a10), hex (0x1f8a12), random.next()) * (0.55f + 0.6f * front), high = mix (hex (0x7ed321), hex (0xd8ff4f), random.next()) * (0.70f + 0.45f * front);
            blades.push_back ({ { x, 233 }, { x + 0.10f * over, 226 - 0.72f * tall }, { x + over, 226 - tall }, mix (2.6f, 5.4f, random.next()) * (0.7f + 0.5f * front), low, high });
        }
    };
    clump (-16, 92, 118, 74, 0.16f);
    clump (606, 678, 96, 46, -0.20f);
    for (const auto& b : blades)
        blade (c, b.root, b.bend, b.tip, b.wide, b.low, b.high, 1.0f, 0.55f);
    auto seen = behind; // the drops show the grass too
    for (size_t i = 0; i < seen.rgb.size(); ++i)
        seen.rgb[i] = seen.rgb[i] * (1 - c.a[i]) + c.rgb[i];
    for (size_t i = 20; i < blades.size(); i += 5)
    {
        const auto& b = blades[i];
        const auto t = random.between (0.45f, 0.86f), u = 1 - t;
        dewDrop (c, seen, { u * u * b.root.x + 2 * u * t * b.bend.x + t * t * b.tip.x, u * u * b.root.y + 2 * u * t * b.bend.y + t * t * b.tip.y }, random.between (1.7f, 4.6f));
    }
}

static void paintLake (Canvas& c)
{
    const auto land = c;
    parallel ((int) ((topRows - shore + 4) * c.scale), [&] (int row)
    {
        const int py = row + (int) ((shore - 4) * c.scale);
        for (int px = 0; px < c.w && py < c.h; ++px)
        {
            const auto x = (px + 0.5f) / c.scale, y = (py + 0.5f) / c.scale;
            const auto bank = std::max (shore, std::min (nearHill (x), middleHill (x) + 9) + 0.5f);
            const auto down = y - bank;
            if (down < 0) continue;
            const auto wave = noise ({ x * 0.035f, y * 0.7f, 1 }) - 0.5f + 0.4f * (noise ({ x * 0.09f, y * 1.7f, 2 }) - 0.5f);
            const auto mirrored = land.sample ((x + 7 * wave) * c.scale, std::max (1.0f, bank - 2.4f * down - 5 * wave) * c.scale);
            auto colour = mix (mirrored, hex (0x1f9ae6), 0.36f + 0.016f * down) * (0.94f + 0.26f * wave);
            colour += V3 (1.0f, 0.98f, 0.88f) * (0.9f * std::pow (clamp01 (noise ({ x * 0.20f, y * 1.9f, 8 })), 6.0f) * (0.08f + 1.3f * bump (x, sun.x, 62)));
            colour = mix (colour, V3 (1), 0.45f * smooth (2.2f, 0.2f, down)); // foam along the bank
            c.over (px, py, colour, smooth (0, 0.8f, down));
        }
    });
}

//==============================================================================
/** The bright net that waves throw on whatever is under them: photons, bent by a surface that's a sum of waves. It repeats. */
struct Caustics
{
    static constexpr int size = 768;
    std::vector<float> light = std::vector<float> (size * size);
    explicit Caustics (float depth, uint32_t seed)
    {
        Random random (seed);
        struct Wave { int kx, ky; float phase, tall; };
        std::vector<Wave> waves;
        for (int i = 0; i < 30; ++i)
        {
            const auto angle = random.between (0, 6.2832f), k = random.between (3.0f, 11.0f);
            waves.push_back ({ (int) std::round (k * std::cos (angle)), (int) std::round (k * std::sin (angle)), random.between (0, 6.2832f), 1.0f / (1 + k * k * 0.35f) });
        }
        constexpr int fine = 4;
        std::vector<std::vector<float>> parts (12, std::vector<float> (size * size));
        parallel (12, [&] (int part)
        {
            for (int j = part; j < size * fine; j += 12)
                for (int i = 0; i < size * fine; ++i)
                {
                    const auto x = (float) i / (size * fine), y = (float) j / (size * fine);
                    auto gx = 0.0f, gy = 0.0f;
                    for (const auto& w : waves)
                    {
                        const auto s = std::cos (6.2832f * (w.kx * x + w.ky * y) + w.phase) * w.tall;
                        gx += w.kx * s;
                        gy += w.ky * s;
                    }
                    const auto wrap = [] (float v) { return v - std::floor (v); };
                    const auto tx = wrap (x + depth * gx) * size, ty = wrap (y + depth * gy) * size;
                    parts[(size_t) part][(size_t) (((int) ty % size) * size + (int) tx % size)] += 1.0f / (fine * fine);
                }
        });
        for (const auto& p : parts)
            for (size_t i = 0; i < light.size(); ++i) light[i] += p[i];
        for (auto& l : light) l = 2.6f * (1 - std::exp (-l / 2.6f)); // the brightest folds would look like scratches
        for (int again = 0; again < 3; ++again)
        {
        auto soft = light;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                auto sum = 0.0f;
                for (int b = -1; b <= 1; ++b) for (int a = -1; a <= 1; ++a) sum += light[(size_t) (((y + b + size) % size) * size + (x + a + size) % size)] * (a == 0 && b == 0 ? 0.28f : 0.09f);
                soft[(size_t) (y * size + x)] = sum;
            }
        light = soft;
        }
    }
    float at (float u, float v) const // 1 on average
    {
        u = (u - std::floor (u)) * size, v = (v - std::floor (v)) * size;
        const int i = (int) u, j = (int) v;
        const auto p = [&] (int a, int b) { return light[(size_t) (((j + b) % size) * size + (i + a) % size)]; };
        return mix (mix (p (0, 0), p (1, 0), u - i), mix (p (0, 1), p (1, 1), u - i), v - j);
    }
};

static V3 waterAt (float y)
{
    const std::array<std::pair<float, V3>, 6> stops { { { 40, hex (0x9cf0f4) }, { 130, hex (0x55d3ee) }, { 200, hex (0x2bb9e6) }, { 285, hex (0x1593d6) }, { 380, hex (0x0d6cb6) }, { 450, hex (0x0a4f95) } } };
    for (size_t i = 0; i + 1 < stops.size(); ++i)
        if (y < stops[i + 1].first)
            return mix (stops[i].second, stops[i + 1].second, clamp01 ((y - stops[i].first) / (stops[i + 1].first - stops[i].first)));
    return stops.back().second;
}

static void paintUnderWater (Canvas& c, const Canvas& above)
{
    auto meadow = above;
    blur (meadow, 1.7f * c.scale);
    const Caustics net (0.0075f, 5), wide (0.0085f, 9);
    parallel (c.h, [&] (int py)
    {
        for (int px = 0; px < c.w; ++px)
        {
            const auto x = (px + 0.5f) / c.scale, y = (py + 0.5f) / c.scale;
            auto colour = waterAt (y);

            // the drowned meadow, paler and bluer the deeper it lies
            if (y < topRows)
            {
                const auto bend = 2.6f * (noise ({ x * 0.045f, y * 0.10f, 21 }) - 0.5f);
                const auto land = meadow.sample ((x + bend) * c.scale, (y + 0.6f * bend) * c.scale);
                const auto seen = 0.56f * smooth (topRows, 176, y);
                colour = mix (colour, land * V3 (0.42f, 0.92f, 1.0f) * 1.08f + V3 (0.0f, 0.03f, 0.05f), seen);
                colour += V3 (0.75f, 1.0f, 0.9f) * (0.20f * seen * std::max (0.0f, net.at (x / 330, y / 150) - 0.85f));
            }

            // shafts of light, all from the same place
            const auto dx = x - 470, dy = y + 190, angle = std::atan2 (dx, dy);
            const auto shafts = std::pow (clamp01 (fbm ({ angle * 17, 3.1f, 0.4f }, 3) * 1.55f - 0.18f), 2.6f) + 0.5f * std::pow (clamp01 (noise ({ angle * 60, 1.0f, 7 })), 4.0f);
            colour += V3 (0.62f, 0.95f, 1.0f) * (0.34f * shafts * std::exp (-(std::max (y, 60.0f) - 60) / 210) * smooth (0.75f, 0.0f, std::abs (angle)));

            // white sand at the bottom, with the waves' light on it
            const auto floor = 424 + 5 * std::sin (x * 0.012f + 1) + 2.5f * std::sin (x * 0.041f);
            const auto under = y - floor;
            if (under > -10)
            {
                auto light = 0.0f;
                for (int k = 0; k < 9; ++k)
                {
                    const auto d = std::max (1.0f, 26 - (under + (k - 4) / (9 * c.scale)) * 0.55f);
                    light += net.at (x / (5.0f * d), 52.0f / d) / 9;
                }
                const auto sand = mix (hex (0xa9e6e6), hex (0xfff2cf), 0.40f + 0.014f * under) * (0.62f + 0.26f * light) * (0.93f + 0.14f * noise ({ x * 1.7f, y * 1.7f, 3 }));
                colour = mix (colour, sand * V3 (0.62f, 0.94f, 1.02f), 0.86f * smooth (-9, 12, under));
            }
            colour += V3 (0.5f, 0.85f, 0.95f) * (0.055f * std::max (0.0f, wide.at (x / 420, y / 300) - 0.8f) * std::exp (-std::max (0.0f, y - 190) / 80));

            const auto corner = 1 - 0.20f * std::pow (std::abs (x / (0.5f * W) - 1), 3.2f) * smooth (180, 330, y);
            c.at (px, py) = colour * corner;
            c.cover (px, py) = 1;
        }
    });

    // seagrass in the corners
    Random random (31);
    for (int i = 0; i < 46; ++i)
    {
        const bool left = i % 2 == 0;
        const auto u = random.next(), x = left ? -6 + 60 * u * u : W + 6 - 66 * u * u, tall = random.between (34, 104) * (1 - 0.55f * u), over = random.between (-14, 14);
        const auto deep = mix (hex (0x0b6a4a), hex (0x178a3c), random.next()), bright = mix (hex (0x55c23a), hex (0xb7ec55), random.next());
        blade (c, { x, 452 }, { x + (left ? 9.0f : -9.0f) + 0.3f * over, 452 - 0.6f * tall }, { x + over, 452 - tall }, random.between (2.6f, 5.2f), mix (deep, waterAt (430), 0.30f), mix (bright, waterAt (360), 0.34f), 0.92f, 0.22f);
    }

    // motes and small bubbles, some of them out of focus
    for (int i = 0; i < 120; ++i)
    {
        const V2 p { random.between (0, W), random.between (205, 440) };
        const bool isBlurred = random.next() < 0.45f;
        const auto r = isBlurred ? random.between (4, 13) : random.between (0.7f, 2.6f), strength = isBlurred ? random.between (0.03f, 0.10f) : random.between (0.18f, 0.5f);
        for (int y = (int) ((p.y - r - 1) * c.scale); y <= (int) ((p.y + r + 1) * c.scale); ++y)
            for (int x = (int) ((p.x - r - 1) * c.scale); x <= (int) ((p.x + r + 1) * c.scale); ++x)
            {
                const auto u = ((x + 0.5f) / c.scale - p.x) / r, v = ((y + 0.5f) / c.scale - p.y) / r, d = std::hypot (u, v), cov = clamp01 ((1 - d) * r * c.scale + 0.5f);
                if (cov <= 0) continue;
                const auto body = isBlurred ? 0.6f + 0.5f * smooth (0.7f, 0.98f, d) : 0.22f + 1.1f * std::pow (d, 5.0f) + 1.6f * smooth (0.45f, 0.1f, std::hypot (u + 0.35f, v + 0.4f));
                c.glow (x, y, V3 (0.75f, 0.97f, 1.0f) * (strength * body * cov));
            }
    }
}

/** A sheet of glass, frosted, with the light on its upper half. */
static void paintShelf (Canvas& c, float x0, float y0, float x1, float y1, float r)
{
    auto behind = c;
    blur (behind, 7 * c.scale);
    const auto outside = [&] (float x, float y, float grow)
    {
        const auto dx = std::max (std::max (x0 - grow + r - x, x - (x1 + grow - r)), 0.0f), dy = std::max (std::max (y0 - grow + r - y, y - (y1 + grow - r)), 0.0f);
        const auto inside = std::max (std::max (x0 - grow - x, x - x1 - grow), std::max (y0 - grow - y, y - y1 - grow));
        return dx > 0 && dy > 0 ? std::hypot (dx, dy) - r : inside;
    };
    parallel (c.h, [&] (int py)
    {
        for (int px = 0; px < c.w; ++px)
        {
            const auto x = (px + 0.5f) / c.scale, y = (py + 0.5f) / c.scale, d = outside (x, y, 0);
            if (d > 16) continue;
            if (const auto shadow = outside (x, y - 4, 0); d > 0) c.over (px, py, hex (0x04305e), 0.40f * smooth (13, -4, shadow));
            const auto cov = clamp01 (0.5f - d * c.scale);
            if (cov <= 0) continue;
            const auto down = (y - y0) / (y1 - y0), curve_ = y0 + 0.36f * (y1 - y0) + 9 * std::pow ((x - W * 0.5f) / (W * 0.5f), 2.0f);
            auto glass = mix (behind.at (px, py) * V3 (0.9f, 1.05f, 1.04f), hex (0xeafcff), mix (0.72f, 0.60f, down));
            glass = mix (glass, V3 (1), 0.36f * smooth (curve_ + 0.7f, curve_ - 0.7f, y) * (0.5f + 0.5f * smooth (curve_, y0, y))); // the shine
            glass = mix (glass, V3 (1.0f), 0.9f * smooth (2.1f, 0.9f, -d) * smooth (0.0f, 0.8f, -d));  // its polished edge
            c.over (px, py, glass, cov);
            if (d > -0.9f) c.over (px, py, hex (0x0a5d9c), 0.55f * cov * smooth (-0.9f, -0.2f, d));
        }
    });
}

//==============================================================================
static V3 finish (V3 c) // a little more colour, and nothing burns out hard
{
    const auto grey = dot (c, { 0.2126f, 0.7152f, 0.0722f });
    c = V3 (grey) + (c - V3 (grey)) * 1.10f;
    const auto soft = [] (float v) { v = std::max (0.0f, v); return v < 0.75f ? v : 0.75f + 0.25f * (1 - std::exp (-(v - 0.75f) / 0.25f)); };
    return { soft (c.x), soft (c.y), soft (c.z) };
}

int main (int argc, char** argv)
{
    const std::string folder = argc > 1 ? argv[1] : ".";
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 3.0f;
    const int w = (int) (W * scale), h = (int) (H * scale), top = (int) (topRows * scale);

    Canvas above (w, h, scale);
    paintSky (above);
    paintCity (above);
    paintHill (above, farHill, 172, { hex (0x86cf9a), hex (0x6fbf9a), 0.46f, 1.3f, 0.0f, 3500 }, 3);
    paintHill (above, middleHill, 176, { hex (0xa6e62f), hex (0x3da62a), 0.10f, 3.1f, 0.06f, 26000 }, 4);
    paintHill (above, nearHill, 182, { hex (0x9be022), hex (0x2b9418), 0.0f, 5.2f, 0.08f, 15000 }, 5);
    paintLake (above);
    const auto open = above;
    Canvas grass (w, h, scale);
    paintNearGrass (grass, open);
    const auto lay = [&] (Canvas& on, const Canvas& what) { for (size_t i = 0; i < on.rgb.size(); ++i) on.rgb[i] = on.rgb[i] * (1 - what.a[i]) + what.rgb[i]; };
    lay (above, grass);

    // the same place in bad weather
    Canvas gloomy (w, h, scale);
    {
        auto dullGrass = grass;
        for (auto& p : dullGrass.rgb)
        {
            const auto grey = dot (p, { 0.25f, 0.65f, 0.10f });
            p = (V3 (grey) + (p - V3 (grey)) * 0.50f) * V3 (0.50f, 0.58f, 0.60f);
        }
        auto soft = open;
        blur (soft, 1.0f * scale);
        parallel (top, [&] (int py)
        {
            for (int px = 0; px < w; ++px)
            {
                const auto x = (px + 0.5f) / scale, y = (py + 0.5f) / scale;
                const auto land = mix (open.at (px, py), soft.at (px, py), 0.4f);
                const auto grey = dot (land, { 0.25f, 0.65f, 0.10f });
                auto colour = (V3 (grey) + (land - V3 (grey)) * 0.42f) * V3 (0.40f, 0.46f, 0.52f);
                // a lid of cloud, darker underneath
                const auto far = 1.0f / std::max (0.05f, (170 - y) / 130);
                const auto heap = fbm ({ (x - 330) * 0.0062f * far + 2, far * 1.6f, 5.5f }, 6), wisps = fbm ({ x * 0.02f + 3 * heap, y * 0.05f, 2 }, 4);
                const auto lid = mix (hex (0x3d4a58), hex (0x9fb0bd), clamp01 (1.7f * heap - 0.32f + 0.35f * wisps)) * (0.72f + 0.45f * smooth (30, 150, y));
                const auto covers = smooth (158, 118, y) * smooth (0.02f, 0.10f, middleHill (x) > y ? 1.0f : 0.0f) * (y < farHill (x) ? 1.0f : 0.0f);
                colour = mix (colour, lid, 0.94f * covers);
                gloomy.at (px, py) = colour;
                gloomy.cover (px, py) = 1;
            }
        });
        lay (gloomy, dullGrass);
    }

    Canvas under (w, h, scale);
    paintUnderWater (under, above);
    auto deep = under;

    // the panel as it stands: the picture down to where the water begins, water from there on, and the shelf
    paintShelf (under, 12, 222, 648, 391, 13);
    parallel (top, [&] (int py) { if ((py + 0.5f) / scale < line) for (int px = 0; px < w; ++px) under.at (px, py) = above.at (px, py); });

    for (auto* c : { &under, &deep, &gloomy })
        parallel (h, [&] (int y) { for (int x = 0; x < w; ++x) c->at (x, y) = finish (c->at (x, y)); });

    const int shown = (int) (222 * scale);
    const bool ok = savePng (under, folder + "/dewpoint_base.png", false) && savePng (deep, folder + "/dewpoint_deep.png", false, 0, 0, w, shown) && savePng (gloomy, folder + "/dewpoint_gloomy.png", false, 0, 0, w, (int) (200 * scale));
    std::printf ("%s\n", ok ? "painted" : "could not write");
    return ok ? 0 : 1;
}
