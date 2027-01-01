// Paints Dead Reckoning's four empty places with a small path tracer: places <folder> [samples]
#include "../DewPoint/paint.h"

constexpr int W = 954, H = 372; // 636 x 248 panel pixels, one and a half times
enum Skin { plain, grass, door, wallpaper, carpet, ceilingTile, tiles, water, checker, shutter, glow, sky, ball, doorDark, frame };
struct Box { V3 lo, hi; V3 colour; int skin; float mirror; };
struct Lamp { V3 at, half; V3 light; }; // hangs flat, shines down (half.y = 0) or, with half.z = 0, towards us
struct Scene { std::vector<Box> boxes; std::vector<Lamp> lamps; V3 eye, look; float wide; bool outside = false; float hill = 0; V3 ballAt; float ballSize = 0; };

struct Hit { float t = 1e9f; V3 p, n, colour, light; float mirror = 0; };

static V3 skyLight (V3 d)
{
    const auto up = clamp01 (d.y);
    auto c = mix (hex (0xcfe6f2), hex (0x3f86d6), std::pow (up, 0.45f));
    if (d.y > 0.01f) { const auto q = d * (1 / d.y); c = mix (c, V3 (1.0f), 0.85f * smooth (0.50f, 0.66f, fbm ({ q.x * 0.55f + 4, 3.3f, q.z * 0.55f }, 5))); }
    return c * 1.05f;
}
static V3 skin (const Box& b, V3 p, V3 n, float& mirror, V3& light)
{
    const auto c = b.colour;
    const auto u = std::abs (n.x) > 0.5f ? p.z : p.x, v = std::abs (n.y) > 0.5f ? p.z : p.y;
    const auto grid = [] (float a, float size, float line) { const auto f = a / size - std::floor (a / size); return f < line || f > 1 - line; };
    switch (b.skin)
    {
        case wallpaper: { const auto s = std::sin (u * 21) > 0.55f; const auto dirt = 0.80f + 0.30f * fbm ({ u * 0.8f, v * 0.8f, 2 }, 4); return (v < 0.12f ? V3 (0.35f, 0.27f, 0.15f) : c * (s ? 0.88f : 1.0f)) * dirt; }
        case carpet: { const auto s = std::sin (p.x * 9 + 2 * std::sin (p.z * 5)) * std::sin (p.z * 9) > 0.45f; return (s ? c * 1.7f : c) * (0.7f + 0.5f * noise (p * 60.0f)); }
        case ceilingTile: return c * (grid (p.x, 0.6f, 0.02f) || grid (p.z, 0.6f, 0.02f) ? 0.55f : 0.9f + 0.15f * noise (p * 40.0f));
        case tiles: { const bool gap = grid (u, 0.25f, 0.035f) || grid (v, 0.25f, 0.035f); mirror = gap ? 0 : b.mirror; return c * (gap ? 0.55f : 0.93f + 0.09f * hash01 ((int) std::floor (u * 4), (int) std::floor (v * 4), (int) (n.x * 3 + 5))); }
        case checker: { const bool d = ((int) std::floor (p.x / 0.7f) + (int) std::floor (p.z / 0.7f)) & 1; return d ? c : V3 (0.10f, 0.22f, 0.24f); }
        case shutter: return c * (0.55f + 0.45f * std::abs (std::sin (v * 26)));
        case door: { const auto w = (p.x - b.lo.x) / (b.hi.x - b.lo.x), h = (p.y - b.lo.y) / (b.hi.y - b.lo.y); const bool panel = std::abs (std::abs (w - 0.5f) - 0.23f) < 0.16f && (std::abs (h - 0.27f) < 0.19f || std::abs (h - 0.72f) < 0.21f); if (std::hypot ((w - 0.90f) * 0.9f, (h - 0.47f) * 2.1f) < 0.04f) return { 0.55f, 0.40f, 0.08f }; return c * (panel ? 0.80f : 1.0f); }
        case glow: light = c; return V3 (0.5f);
        default: return c;
    }
}
static Hit trace (const Scene& s, V3 o, V3 d)
{
    Hit h;
    const Box* best = nullptr;
    for (const auto& b : s.boxes)
    {
        const auto a = V3 ((b.lo.x - o.x) / d.x, (b.lo.y - o.y) / d.y, (b.lo.z - o.z) / d.z), c = V3 ((b.hi.x - o.x) / d.x, (b.hi.y - o.y) / d.y, (b.hi.z - o.z) / d.z);
        const auto in = std::max ({ std::min (a.x, c.x), std::min (a.y, c.y), std::min (a.z, c.z) }), out = std::min ({ std::max (a.x, c.x), std::max (a.y, c.y), std::max (a.z, c.z) });
        if (in > out || out < 1e-4f || in < 1e-4f || in >= h.t) continue;
        h.t = in, best = &b;
    }
    if (best != nullptr)
    {
        h.p = o + d * h.t;
        const auto m = (best->lo + best->hi) * 0.5f, r = (best->hi - best->lo) * 0.5f, q = h.p - m;
        const V3 k (std::abs (q.x) / r.x, std::abs (q.y) / r.y, std::abs (q.z) / r.z);
        h.n = k.x > k.y && k.x > k.z ? V3 (q.x > 0 ? 1.f : -1.f, 0, 0) : k.y > k.z ? V3 (0, q.y > 0 ? 1.f : -1.f, 0) : V3 (0, 0, q.z > 0 ? 1.f : -1.f);
        h.mirror = best->mirror;
        h.colour = skin (*best, h.p, h.n, h.mirror, h.light);
        if (best->skin == water)
            h.n = normalize (h.n + V3 (noise ({ h.p.x * 3, 1, h.p.z * 5 }) - 0.5f, 0, noise ({ h.p.x * 3, 7, h.p.z * 5 }) - 0.5f) * 0.09f);
    }
    const auto sphere = [&] (V3 c, float r, auto&& paint)
    {
        const auto oc = o - c; const auto b = dot (oc, d), e = b * b - dot (oc, oc) + r * r;
        if (e < 0) return;
        const auto t = -b - std::sqrt (e);
        if (t > 1e-3f && t < h.t) { h.t = t; h.p = o + d * t; h.n = (h.p - c) / r; h.light = {}; h.mirror = 0; paint(); }
    };
    if (s.hill > 0) sphere ({ 0, -s.hill, 9 }, s.hill, [&] { const auto g = fbm ({ h.p.x * 1.3f, 0, h.p.z * 1.3f }, 4); h.colour = mix (hex (0x3f7a1c), hex (0x8cbf3a), g) * (0.55f + 0.8f * noise ({ h.p.x * 26, h.p.z * 9, 1 })); });
    if (s.ballSize > 0) sphere (s.ballAt, s.ballSize, [&] { h.colour = std::sin (6 * std::atan2 (h.n.x, h.n.y + 0.4f)) > 0 ? hex (0xe0281c) : V3 (0.9f); h.mirror = 0.05f; });
    return h;
}

static Scene fieldPlace()
{
    Scene s; s.outside = true; s.hill = 60; s.eye = { -0.4f, 1.15f, -1.0f }; s.look = { 0.25f, 1.40f, 9 }; s.wide = 0.80f;
    s.boxes = { { { 1.15f, -0.4f, 8.9f }, { 2.10f, 1.98f, 8.98f }, hex (0xf4f1ea), door, 0 }, { { 1.05f, -0.4f, 8.86f }, { 1.15f, 2.08f, 9.02f }, hex (0xffffff), frame, 0 }, { { 2.10f, -0.4f, 8.86f }, { 2.20f, 2.08f, 9.02f }, hex (0xffffff), frame, 0 },
                { { 1.05f, 1.98f, 8.86f }, { 2.20f, 2.08f, 9.02f }, hex (0xffffff), frame, 0 },
                { { -4.4f, -0.5f, 12 }, { -4.32f, 0.42f, 12.08f }, hex (0xd8d8d0), plain, 0 }, { { -3.4f, -0.5f, 12 }, { -3.32f, 0.42f, 12.08f }, hex (0xd8d8d0), plain, 0 }, { { -4.5f, 0.26f, 12 }, { -3.2f, 0.40f, 12.6f }, hex (0xc83020), plain, 0 } };
    return s;
}
static Scene hallwayPlace()
{
    Scene s; s.eye = { 0.25f, 1.45f, 0.3f }; s.look = { -0.05f, 1.22f, 9 }; s.wide = 0.98f;
    const auto wall = hex (0xe6d182);
    s.boxes = { { { -1.6f, -0.1f, -2 }, { 1.6f, 0, 34 }, hex (0x6b4a2a), carpet, 0 }, { { -1.6f, 2.4f, -2 }, { 1.6f, 2.5f, 34 }, hex (0xe9e4d2), ceilingTile, 0 }, { { -1.7f, 0, -2 }, { -1.5f, 2.4f, 34 }, wall, wallpaper, 0 },
                { { 1.5f, 0, -2 }, { 1.7f, 2.4f, 13 }, wall, wallpaper, 0 }, { { 1.5f, 0, 15 }, { 1.7f, 2.4f, 34 }, wall, wallpaper, 0 }, { { -1.6f, 0, 33 }, { 1.6f, 2.4f, 33.2f }, V3 (0.02f), plain, 0 },
                { { 1.5f, 0, 14.9f }, { 6, 2.4f, 15 }, wall, wallpaper, 0 }, { { -1.6f, 0, -2.2f }, { 1.6f, 2.4f, -2 }, wall, wallpaper, 0 } };
    for (int i = 0; i < 7; ++i)
        for (const float x : { -1.0f, 1.0f })
        {
            const auto z = 2.8f + 4.1f * i + (x > 0 ? 1.7f : 0);
            if (x > 0 && z > 11.5f && z < 16) continue;
            const auto a = x * 1.5f, b = x * 1.46f;
            s.boxes.push_back ({ { std::min (a, b), 0, z }, { std::max (a, b), 2.02f, z + 0.92f }, hex (0x8a5a30), plain, 0.04f });
            s.boxes.push_back ({ { std::min (b, x * 1.42f), 0.95f, z + 0.78f }, { std::max (b, x * 1.42f), 1.02f, z + 0.84f }, hex (0xd8c070), plain, 0.5f });
        }
    for (int i = 0; i < 8; ++i)
        if (i != 2 && i < 6) s.lamps.push_back ({ { 0, 2.385f, 1.5f + 4.2f * i }, { 0.32f, 0, 0.62f }, V3 (13.0f, 12.2f, 8.6f) * (i == 5 ? 0.5f : 1.0f) });
    return s;
}
static Scene poolPlace()
{
    Scene s; s.eye = { -2.2f, 1.75f, -0.5f }; s.look = { 0.9f, 0.95f, 9 }; s.wide = 1.05f;
    const auto t = hex (0xdff3ef);
    s.boxes = { { { -7, -0.35f, -3 }, { 7, -0.30f, 24 }, hex (0x2fb8c4), water, 0.42f }, { { -7, 4.2f, -3 }, { 7, 4.4f, 24 }, t, tiles, 0.02f }, { { -7.2f, -1, -3 }, { -5, 4.2f, 24 }, t, tiles, 0.10f }, { { 6, -1, -3 }, { 7.2f, 4.2f, 6 }, t, tiles, 0.10f }, { { 6, -1, 8.2f }, { 7.2f, 4.2f, 24 }, t, tiles, 0.10f },
                { { 6, 2.5f, 6 }, { 7.2f, 4.2f, 8.2f }, t, tiles, 0.1f }, { { 9, -1, 5 }, { 9.2f, 4, 10 }, t, tiles, 0.05f },
                { { -5, -1, 17 }, { -0.8f, 4.2f, 17.3f }, t, tiles, 0.10f }, { { 1.2f, -1, 17 }, { 6, 4.2f, 17.3f }, t, tiles, 0.10f }, { { -0.8f, 2.3f, 17 }, { 1.2f, 4.2f, 17.3f }, t, tiles, 0.10f }, { { -3, -1, 23.6f }, { 4, 4.2f, 23.9f }, V3 (0.01f, 0.03f, 0.05f), plain, 0 },
                { { -5, -1, -3 }, { -3.6f, 0.02f, 17 }, t, tiles, 0.12f }, { { -7, -1, -3.2f }, { 7, 4.2f, -3 }, t, tiles, 0 } };
    for (int i = 0; i < 4; ++i) s.boxes.push_back ({ { 3.2f, -1, 2.6f + 4 * i }, { 3.95f, 4.2f, 3.35f + 4 * i }, t, tiles, 0.12f });
    for (int i = 0; i < 4; ++i) s.boxes.push_back ({ { -3.6f + 0.35f * i, -1, 8 }, { -3.25f + 0.35f * i, -0.05f - 0.12f * i, 11 }, t, tiles, 0.1f });
    s.ballAt = { 0.7f, -0.02f, 6.6f }; s.ballSize = 0.36f;
    for (const float z : { 2.0f, 7.5f, 13.0f }) s.lamps.push_back ({ { 0, 4.18f, z }, { 1.8f, 0, 0.5f }, { 6.6f, 8.2f, 8.0f } });
    s.lamps.push_back ({ { 7.8f, 4.0f, 7.1f }, { 0.6f, 0, 0.9f }, { 3.0f, 8.0f, 9.5f } });
    return s;
}
static Scene mallPlace()
{
    Scene s; s.eye = { 0.6f, 1.6f, -1 }; s.look = { -0.1f, 1.75f, 9 }; s.wide = 1.05f;
    const auto wall = hex (0xd9c3b0);
    s.boxes = { { { -9, -0.1f, -4 }, { 9, 0, 40 }, hex (0xe2ddd0), checker, 0.16f }, { { -9, 7.4f, -4 }, { 9, 7.5f, 40 }, hex (0x23201f), plain, 0 }, { { -9, 0, 36 }, { 9, 7.4f, 36.2f }, hex (0x15121a), plain, 0 }, { { -6.2f, 0, -4.2f }, { 6.2f, 7.4f, -4 }, wall, plain, 0 } };
    for (const float x : { -1.0f, 1.0f })
    {
        const auto box = [&] (float a, float b, float y0, float y1, float z0, float z1, V3 c, int k, float m = 0) { s.boxes.push_back ({ { std::min (x * a, x * b), y0, z0 }, { std::max (x * a, x * b), y1, z1 }, c, k, m }); };
        box (6.0f, 8, 0, 7.4f, -4, 36, wall, plain);
        box (4.2f, 6.1f, 3.3f, 3.75f, -4, 36, hex (0xc9b6a8), plain);          // the gallery
        box (4.2f, 4.26f, 3.75f, 4.7f, -4, 36, hex (0x7fb0a8), plain, 0.35f); // its railing
        for (int i = 0; i < 6; ++i)
        {
            const auto z = 0.6f + 5.4f * i;
            box (5.92f, 6.0f, 0.1f, 2.7f, z, z + 4.0f, x < 0 && i == 2 ? hex (0x0a0a10) : hex (0xa9adb0), shutter, 0.03f);
            box (5.90f, 6.0f, 2.75f, 3.15f, z, z + 4.0f, (i + (x > 0)) % 3 == 0 ? hex (0xd05a8a) : (i + (x > 0)) % 3 == 1 ? hex (0x3a9ab8) : hex (0xe0b040), plain);
            box (4.1f, 4.6f, 0, 3.3f, z + 4.4f, z + 4.9f, hex (0xeadfd2), plain, 0.05f);
        }
    }
    s.boxes.push_back ({ { -0.45f, 0, 13.6f }, { 0.75f, 0.45f, 14.1f }, hex (0x8a5a34), plain, 0 });
    s.boxes.push_back ({ { -1.9f, 0, 9.4f }, { -1.1f, 0.6f, 10.2f }, hex (0xb05a3a), plain, 0 });
    Random r (5);
    for (int i = 0; i < 26; ++i) { const V3 p (-1.5f + r.between (-0.5f, 0.5f), r.between (0.6f, 2.0f), 9.8f + r.between (-0.5f, 0.5f)); const V3 q (r.between (0.05f, 0.3f), r.between (0.03f, 0.10f), r.between (0.05f, 0.3f)); s.boxes.push_back ({ p - q, p + q, hex (0x2f7a34), plain, 0.04f }); }
    s.boxes.push_back ({ { -2.0f, 0.3f, 35.8f }, { 2.0f, 3.0f, 35.95f }, V3 (3.4f, 1.1f, 2.2f), glow, 0 });
    for (int i = 0; i < 5; ++i) if (i != 1) for (const float x : { -5.1f, 5.1f }) s.lamps.push_back ({ { x, 3.28f, 3.0f + 5.4f * i }, { 0.5f, 0, 1.0f }, V3 (11.5f, 9.8f, 7.4f) });
    s.lamps.push_back ({ { 0, 7.3f, 12 }, { 1.0f, 0, 2.0f }, V3 (9, 8.6f, 9.5f) });
    return s;
}

static V3 radiance (const Scene& s, V3 o, V3 d, Random& r)
{
    V3 sum, share (1);
    bool seesLamps = true;
    for (int bounce = 0; bounce < 5; ++bounce)
    {
        for (auto* v : { &d.x, &d.y, &d.z }) if (std::abs (*v) < 1e-6f) *v = 1e-6f;
        auto h = trace (s, o, d);
        for (const auto& l : s.lamps)
            if (const auto t = (l.at.y - 0.004f - o.y) / d.y; d.y > 0 && t > 1e-3f && t < h.t)
                if (const auto p = o + d * t; std::abs (p.x - l.at.x) < l.half.x && std::abs (p.z - l.at.z) < l.half.z) return seesLamps ? sum + share * l.light : sum;
        if (h.t > 1e8f) return s.outside ? sum + share * skyLight (d) * (seesLamps ? 1.0f : 1.0f) : sum;
        if (seesLamps || bounce < 3) sum += share * h.light;
        const auto fresnel = h.mirror + (h.mirror > 0 ? 0.6f * (1 - h.mirror) * std::pow (1 - clamp01 (-dot (d, h.n)), 5.0f) : 0);
        if (r.next() < fresnel) { o = h.p + h.n * 1e-3f; d = normalize (reflect (d, h.n)); seesLamps = true; continue; }
        share = share * h.colour;
        const auto p = h.p + h.n * 2e-3f;
        if (! s.lamps.empty())
        {
            const auto& l = s.lamps[std::min (s.lamps.size() - 1, (size_t) (r.next() * s.lamps.size()))];
            const auto to = V3 (l.at.x + l.half.x * r.between (-1, 1), l.at.y - 0.01f, l.at.z + l.half.z * r.between (-1, 1)) - p;
            const auto far = length (to), a = dot (to, h.n) / far, b = to.y / far;
            if (a > 0 && b > 0 && trace (s, p, to / far).t > far - 0.02f) sum += share * l.light * (a * b * 4 * l.half.x * l.half.z / (3.14159f * std::max (0.05f, far * far)) * (float) s.lamps.size());
        }
        if (s.outside)
        {
            const auto sunAt = normalize (V3 (-0.55f, 0.62f, -0.55f) + V3 (r.between (-1, 1), r.between (-1, 1), r.between (-1, 1)) * 0.02f);
            if (const auto a = dot (sunAt, h.n); a > 0 && trace (s, p, sunAt).t > 1e8f) sum += share * V3 (2.0f, 1.85f, 1.5f) * a;
        }
        const auto u = 6.28318f * r.next(), v = r.next(), q = std::sqrt (v);
        const auto side = normalize (std::abs (h.n.y) < 0.9f ? cross (h.n, { 0, 1, 0 }) : cross (h.n, { 1, 0, 0 })), up = cross (h.n, side);
        o = p; d = normalize (side * (q * std::cos (u)) + up * (q * std::sin (u)) + h.n * std::sqrt (1 - v));
        seesLamps = false;
        if (bounce > 1) { const auto k = std::min (0.95f, std::max ({ share.x, share.y, share.z })); if (r.next() > k) return sum; share = share / k; }
    }
    return sum;
}

int main (int argc, char** argv)
{
    const std::string folder = argc > 1 ? argv[1] : "."; const int samples = argc > 2 ? std::atoi (argv[2]) : 96;
    const std::array<std::pair<const char*, Scene>, 4> places { { { "field", fieldPlace() }, { "hallway", hallwayPlace() }, { "pool", poolPlace() }, { "mall", mallPlace() } } };
    for (const auto& [name, s] : places)
    {
        Canvas c (W, H, 1.5f);
        const auto f = normalize (s.look - s.eye), side = normalize (cross ({ 0, 1, 0 }, f)), up = cross (f, side);
        parallel (H, [&, &s = s] (int y)
        {
            Random r ((uint32_t) (y * 7919 + 13));
            for (int x = 0; x < W; ++x)
            {
                V3 sum;
                for (int i = 0; i < samples; ++i)
                {
                    const auto u = ((x + r.next()) / W * 2 - 1) * s.wide, v = (1 - (y + r.next()) / H * 2) * s.wide * H / W, bulge = 1 + 0.07f * (u * u + v * v);
                    const auto l = radiance (s, s.eye, normalize (f + side * (u * bulge) + up * (v * bulge)), r);
                    sum += { std::min (l.x, 6.0f), std::min (l.y, 6.0f), std::min (l.z, 6.0f) };
                }
                c.at (x, y) = sum / (float) samples; c.cover (x, y) = 1;
            }
        });
        for (auto& p : c.rgb) { const auto t = [] (float v) { return 1 - std::exp (-1.5f * v); }; p = { t (p.x), t (p.y), t (p.z) }; }
        savePng (c, folder + "/" + name + ".png", false);
    }
    return 0;
}
