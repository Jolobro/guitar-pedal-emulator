// Paints everything on Dew Point's panel that moves or lights up, on one sheet with nothing behind it.
//   sprites <folder> [pixels to a panel pixel, 4]
// The places on the sheet (in panel pixels) have to match DewPointFace.cpp.
#include "paint.h"

constexpr int sheetWidth = 504, sheetHeight = 212;

//==============================================================================
// A tiny ray marcher, for things made of plastic, wood, metal and feathers

struct Hit { float d; V3 colour; float shine = 0.5f; float metal = 0.0f; V3 glows {}; };
using Shape = std::function<Hit (V3)>;

static float ball (V3 p, V3 c, V3 r) // an ellipsoid, near enough
{
    const auto q = p - c, a = V3 (q.x / r.x, q.y / r.y, q.z / r.z), b = V3 (a.x / r.x, a.y / r.y, a.z / r.z);
    const auto k0 = length (a), k1 = length (b);
    return k1 < 1e-6f ? -std::min ({ r.x, r.y, r.z }) : k0 * (k0 - 1) / k1;
}
static float box (V3 p, V3 c, V3 half, float r)
{
    const auto q = V3 (std::abs (p.x - c.x), std::abs (p.y - c.y), std::abs (p.z - c.z)) - half + V3 (r);
    return length ({ std::max (q.x, 0.0f), std::max (q.y, 0.0f), std::max (q.z, 0.0f) }) + std::min (std::max ({ q.x, q.y, q.z }), 0.0f) - r;
}
static float stick (V3 p, V3 a, V3 b, float r)
{
    const auto pa = p - a, ba = b - a;
    return length (pa - ba * clamp01 (dot (pa, ba) / dot (ba, ba))) - r;
}
static float blend (float a, float b, float k) { const auto h = clamp01 (0.5f + 0.5f * (b - a) / k); return mix (b, a, h) - k * h * (1 - h); }
static V3 turnY (V3 p, float a) { const auto c = std::cos (a), s = std::sin (a); return { c * p.x + s * p.z, p.y, -s * p.x + c * p.z }; }
static V3 turnZ (V3 p, float a) { const auto c = std::cos (a), s = std::sin (a); return { c * p.x - s * p.y, s * p.x + c * p.y, p.z }; }
static V3 turnX (V3 p, float a) { const auto c = std::cos (a), s = std::sin (a); return { p.x, c * p.y - s * p.z, s * p.y + c * p.z }; }
static Hit nearer (Hit a, Hit b) { return a.d < b.d ? a : b; }

/** What's all around: a bright sky, a big soft window up on the left, water and grass below. */
static V3 around (V3 d)
{
    auto c = d.y > 0 ? mix (V3 (0.95f, 1.02f, 1.08f), V3 (0.22f, 0.52f, 1.0f), std::pow (d.y, 0.6f)) : mix (V3 (0.70f, 0.92f, 0.95f), V3 (0.05f, 0.30f, 0.36f), std::pow (-d.y, 0.5f));
    const auto window = normalize (V3 (-0.45f, 0.80f, 0.55f));
    const auto side = normalize (cross ({ 0, 1, 0 }, window)), up = cross (window, side);
    const auto a = dot (d, window);
    if (a > 0)
    {
        const auto u = dot (d, side) / a, v = dot (d, up) / a;
        c += V3 (5.5f) * (smooth (0.46f, 0.38f, std::abs (u)) * smooth (0.36f, 0.28f, std::abs (v)));
    }
    return c;
}

struct View { float yaw = -0.45f, pitch = 0.20f, wide = 1.6f; V3 middle {}; };

static void render (Canvas& c, float x0, float y0, float w, float h, const View& view, const Shape& shape, float reach = 8)
{
    const auto s = c.scale;
    constexpr int fine = 4;
    const auto toLight = normalize (V3 (-0.50f, 0.85f, 0.60f));
    parallel ((int) (h * s), [&] (int row)
    {
        for (int column = 0; column < (int) (w * s); ++column)
        {
            V3 sum;
            auto covered = 0.0f;
            for (int k = 0; k < fine * fine; ++k)
            {
                const auto u = ((column + (k % fine + 0.5f) / fine) / (w * s) - 0.5f) * 2 * view.wide, v = (0.5f - (row + (k / fine + 0.5f) / fine) / (h * s)) * 2 * view.wide * h / w;
                const auto into = [&] (V3 q) { return turnY (turnX (q, -view.pitch), -view.yaw); };
                const auto eye = into ({ u * 0.82f, v * 0.82f, 9 }) + view.middle, dir = normalize (into (V3 (u * 1.18f, v * 1.18f, -9.9f) - V3 (u * 0.82f, v * 0.82f, 9)));
                auto t = 9.0f - reach * 0.5f;
                Hit hit { 1, {} };
                bool found = false;
                for (int i = 0; i < 110 && t < 9 + reach; ++i)
                {
                    hit = shape (eye + dir * t);
                    if (hit.d < 0.0012f) { found = true; break; }
                    t += hit.d * 0.8f;
                }
                if (! found) continue;
                const auto p = eye + dir * t;
                const auto e = 0.0022f;
                const auto n = normalize (V3 (shape (p + V3 (e, 0, 0)).d - shape (p - V3 (e, 0, 0)).d, shape (p + V3 (0, e, 0)).d - shape (p - V3 (0, e, 0)).d, shape (p + V3 (0, 0, e)).d - shape (p - V3 (0, 0, e)).d));
                auto open = 1.0f;
                for (int i = 1; i <= 5; ++i) open -= std::max (0.0f, (0.07f * i - shape (p + n * (0.07f * i)).d)) * 0.85f / i;
                auto lit = 1.0f;
                for (auto r = 0.05f; r < 2.5f;)
                {
                    const auto d = shape (p + n * 0.01f + toLight * r).d;
                    lit = std::min (lit, 9 * d / r);
                    if (d < 0.002f) { lit = 0; break; }
                    r += std::clamp (d, 0.03f, 0.25f);
                }
                lit = clamp01 (lit);
                open = std::max (0.25f, open);
                const auto facing = clamp01 (-dot (n, dir)), fresnel = 0.04f + 0.96f * std::pow (1 - facing, 5.0f);
                const auto wrap = clamp01 ((dot (n, toLight) + 0.25f) / 1.25f);
                const auto ambient = mix (V3 (0.52f, 0.50f, 0.42f), V3 (0.78f, 0.84f, 0.95f), 0.5f + 0.5f * n.y) * mix (0.45f, 1.0f, open); // (warm from below, or yellow would go green in the shade)
                const auto diffuse = hit.colour * (V3 (1.25f, 1.18f, 1.05f) * (wrap * (0.25f + 0.75f * lit)) + ambient * 0.66f);
                const auto mirrored = around (reflect (dir, n));
                auto colour = mix (diffuse, hit.colour * mirrored * (0.35f + 0.65f * open), hit.metal) + mirrored * (fresnel * hit.shine * (1 - hit.metal) * (0.4f + 0.6f * open)) + hit.glows;
                sum += colour;
                covered += 1;
            }
            const int x = (int) (x0 * s) + column, y = (int) (y0 * s) + row;
            if (x < c.w && y < c.h && covered > 0)
            {
                c.at (x, y) = sum / (fine * fine);
                c.cover (x, y) = covered / (fine * fine);
            }
        }
    });
}

//==============================================================================
static Hit duck (V3 p)
{
    const auto yellow = hex (0xffd012), orange = hex (0xff7a10);
    auto body = ball (p, { 0, 0, 0 }, { 1.02f, 0.64f, 0.74f });
    body = blend (body, ball (turnZ (p - V3 (-0.93f, 0.36f, 0), 0.65f), {}, { 0.36f, 0.15f, 0.26f }), 0.30f); // the tail
    body = blend (body, ball (p, { 0.40f, 0.42f, 0 }, { 0.42f, 0.42f, 0.40f }), 0.22f);
    auto head = ball (p, { 0.52f, 0.98f, 0 }, { 0.52f, 0.50f, 0.49f });
    const auto z = std::abs (p.z);
    const auto wing = ball (turnZ (V3 (p.x, p.y, z) - V3 (-0.16f, 0.14f, 0.62f), 0.28f), {}, { 0.56f, 0.30f, 0.17f });
    Hit h { std::min (blend (body, head, 0.10f), blend (body, wing, 0.07f)), yellow, 0.95f };
    const auto beak = std::min (ball (turnZ (p - V3 (1.06f, 0.98f, 0), 0.22f), {}, { 0.31f, 0.085f, 0.25f }), ball (turnZ (p - V3 (1.02f, 0.86f, 0), -0.10f), {}, { 0.25f, 0.075f, 0.21f }));
    h = nearer (h, { beak, orange, 0.9f });
    h = nearer (h, { length (V3 (p.x, p.y, z) - V3 (0.83f, 1.16f, 0.325f)) - 0.105f, V3 (0.012f), 1.0f });
    return h;
}

struct Plumage { V3 back, chest, belly, beak; };
static Shape bird (Plumage c, float open)
{
    return [=] (V3 p)
    {
        auto body = ball (turnZ (p, -0.30f), {}, { 0.68f, 0.54f, 0.52f });
        const auto head = ball (p, { 0.40f, 0.56f, 0 }, { 0.42f, 0.40f, 0.40f });
        body = blend (body, head, 0.18f);
        const auto z = std::abs (p.z);
        const auto wing = ball (turnZ (V3 (p.x, p.y, z) - V3 (-0.20f, 0.05f, 0.46f), -0.38f), {}, { 0.52f, 0.27f, 0.11f });
        const auto tail = ball (turnZ (p - V3 (-0.92f, 0.10f, 0), -0.42f), {}, { 0.46f, 0.065f, 0.17f });
        const auto front = smooth (-0.10f, 0.30f, 0.75f * p.x - 0.62f * p.y - 0.12f), low = smooth (-0.12f, -0.40f, p.y - 0.25f * p.x);
        const auto colour = mix (mix (c.back, c.chest, front), c.belly, low);
        Hit h { body, colour, 0.35f };
        h = nearer (h, { wing, c.back * 0.72f, 0.45f });
        h = nearer (h, { tail, c.back * 0.66f, 0.4f });
        const auto q = p - V3 (0.74f, 0.54f, 0);
        h = nearer (h, { std::min (ball (turnZ (q, -open) - V3 (0.17f, 0.030f, 0), {}, { 0.23f, 0.055f, 0.085f }), ball (turnZ (q, 0.6f * open) - V3 (0.15f, -0.030f, 0), {}, { 0.20f, 0.045f, 0.075f })), c.beak, 0.8f });
        h = nearer (h, { length (V3 (p.x, p.y, z) - V3 (0.60f, 0.66f, 0.315f)) - 0.075f, V3 (0.012f), 1.0f });
        h = nearer (h, { std::min (stick (p, { 0.02f, -0.45f, 0.14f }, { 0.08f, -0.80f, 0.14f }, 0.028f), stick (p, { 0.10f, -0.45f, -0.14f }, { 0.18f, -0.80f, -0.14f }, 0.028f)), hex (0x6b4a2a), 0.3f });
        return h;
    };
}

//==============================================================================
// The dock

static Hit kalimba (V3 p)
{
    p = turnX (p, 0.42f);
    const auto wood = mix (hex (0xb4641e), hex (0xe59a45), 0.5f + 0.5f * std::sin (p.x * 9 + 3 * std::sin (p.y * 2.3f))) * (0.9f + 0.1f * std::sin (p.x * 40));
    auto body = box (p, {}, { 0.92f, 1.08f, 0.20f }, 0.18f);
    body = std::max (body, -(length (V3 (p.x, p.y + 0.42f, 0)) - 0.26f + 2 * std::max (0.0f, 0.02f - p.z)));
    Hit h { body, wood, 0.8f };
    if (length (V3 (p.x, p.y + 0.42f, 0)) < 0.262f && p.z < 0.17f) h.colour = V3 (0.05f, 0.02f, 0.01f);
    h = nearer (h, { box (p, { 0, 0.56f, 0.27f }, { 0.78f, 0.055f, 0.055f }, 0.03f), hex (0xd8dee6), 1, 0.85f });
    for (int i = -3; i <= 3; ++i)
    {
        const auto x = i * 0.225f, end = -0.18f + 0.11f * std::abs (i) + 0.03f * i;
        h = nearer (h, { box (p, { x, 0.5f * (0.86f + end), 0.33f }, { 0.068f, 0.5f * (0.86f - end), 0.022f }, 0.02f), hex (0xe8eef6), 1, 0.9f });
    }
    return h;
}

static Hit marimba (V3 p)
{
    p = turnX (p, 0.62f);
    Hit h { 9, {} };
    for (int i = 0; i < 5; ++i)
    {
        const auto x = -0.84f + 0.42f * i, half = 0.92f - 0.11f * i;
        const auto grain = 0.5f + 0.5f * std::sin (p.y * 1.7f + 16 * p.x + 5 * i);
        h = nearer (h, { box (p, { x, 0, 0 }, { 0.175f, half, 0.095f }, 0.06f), mix (hex (0x8f3a12), hex (0xd9732a), grain), 0.95f });
    }
    for (const float y : { -0.44f, 0.44f })
        h = nearer (h, { stick (p, { -1.10f, y * 1.12f, -0.17f }, { 1.10f, y * 0.78f, -0.17f }, 0.055f), hex (0xd8dee6), 1, 0.85f });
    h = nearer (h, { stick (p, { 1.35f, -0.85f, 0.75f }, { 0.12f, 0.26f, 0.42f }, 0.045f), hex (0xf2d8a8), 0.6f });
    return nearer (h, { length (p - V3 (0.05f, 0.32f, 0.40f)) - 0.235f, hex (0xf0282e), 1.0f });
}

static Hit musicBox (V3 p)
{
    const auto lacquer = hex (0xb01838);
    auto body = box (p, { 0, -0.38f, 0 }, { 1.0f, 0.44f, 0.70f }, 0.09f);
    body = std::max (body, -box (p, { 0, 0.05f, 0 }, { 0.84f, 0.42f, 0.55f }, 0.05f));
    Hit h { body, lacquer, 1.0f };
    const auto q = turnX (p - V3 (0, 0.05f, -0.68f), 0.42f);
    h = nearer (h, { box (q, { 0, 0.50f, 0 }, { 1.0f, 0.50f, 0.07f }, 0.05f), lacquer * 0.9f, 1.0f });
    h = nearer (h, { box (q, { 0, 0.50f, 0.06f }, { 0.80f, 0.34f, 0.035f }, 0.02f), hex (0xffe2a0), 0.9f, 0.55f });
    const auto r = std::hypot (p.y + 0.02f, p.z - 0.05f);
    const auto pins = 0.022f * (std::sin (p.x * 34) > 0.55f && std::sin (std::atan2 (p.y + 0.02f, p.z - 0.05f) * 9 + 7 * std::floor (p.x * 5.4f)) > 0.6f ? 1.0f : 0.0f);
    h = nearer (h, { std::max (r - 0.27f - pins, std::abs (p.x) - 0.66f) * 0.8f, hex (0xffc53a), 1, 0.85f });
    h = nearer (h, { stick (p, { 1.0f, -0.34f, 0.05f }, { 1.34f, -0.34f, 0.05f }, 0.05f), hex (0xe8eef6), 1, 0.9f });
    h = nearer (h, { stick (p, { 1.34f, -0.34f, 0.05f }, { 1.34f, 0.06f, 0.05f }, 0.05f), hex (0xe8eef6), 1, 0.9f });
    return nearer (h, { length (p - V3 (1.34f, 0.14f, 0.05f)) - 0.13f, hex (0x1e1e24), 1.0f });
}

static Hit firefly (V3 p)
{
    p = turnZ (p, 0.55f);
    Hit h { ball (p, { 0.30f, 0.05f, 0 }, { 0.42f, 0.27f, 0.27f }), hex (0x3b2a22), 1.0f };
    h = nearer (h, { ball (p, { 0.78f, 0.08f, 0 }, { 0.24f, 0.22f, 0.24f }), hex (0xc23a1a), 1.0f });
    h = nearer (h, { ball (p, { -0.42f, -0.06f, 0 }, { 0.62f, 0.36f, 0.36f }), hex (0xd8ff3a), 1.0f, 0, hex (0xb8ff20) * (0.9f + 1.5f * smooth (0.2f, -0.7f, p.x)) });
    const auto z = std::abs (p.z);
    h = nearer (h, { length (V3 (p.x, p.y, z) - V3 (0.93f, 0.15f, 0.13f)) - 0.065f, V3 (0.01f), 1.0f });
    h = nearer (h, { std::min (stick (V3 (p.x, p.y, z), { 0.92f, 0.24f, 0.06f }, { 1.22f, 0.56f, 0.20f }, 0.022f), 9.0f), hex (0x3b2a22), 0.6f });
    const auto w = turnX (turnZ (V3 (p.x, p.y, z) - V3 (0.22f, 0.26f, 0.05f), -0.85f), 0.45f);
    return nearer (h, { ball (w, { -0.62f, 0.0f, 0.10f }, { 0.68f, 0.035f, 0.27f }), hex (0xdff6ff), 1.0f, 0.12f, V3 (0.10f, 0.16f, 0.18f) });
}

/** Cut crystal: it's drawn by itself, because light goes through it. */
static void crystal (Canvas& c, float x0, float y0, float size)
{
    struct Plane { V3 n; float d; };
    std::vector<Plane> planes;
    const auto add = [&] (V3 n, float d) { planes.push_back ({ normalize (n), d }); };
    for (int i = 0; i < 8; ++i)
    {
        const auto a = 0.19f + i * 0.7854f, b = a + 0.3927f;
        add ({ std::cos (a), 0.92f, std::sin (a) }, 0.86f);
        add ({ std::cos (b), 1.75f, std::sin (b) }, 0.87f);
        add ({ std::cos (b), 0.02f, std::sin (b) }, 1.02f);
        add ({ std::cos (a), -1.02f, std::sin (a) }, 0.80f);
        add ({ std::cos (b), -1.35f, std::sin (b) }, 0.86f);
    }
    add ({ 0, 1, 0 }, 0.62f);
    const auto s = c.scale;
    parallel ((int) (size * s), [&] (int row)
    {
        for (int column = 0; column < (int) (size * s); ++column)
        {
            V3 sum;
            auto covered = 0.0f;
            for (int k = 0; k < 16; ++k)
            {
                const auto u = ((column + (k % 4 + 0.5f) / 4) / (size * s) - 0.5f) * 2.75f, v = (0.5f - (row + (k / 4 + 0.5f) / 4) / (size * s)) * 2.75f - 0.10f;
                const auto into = [] (V3 q) { return turnY (turnX (q, -0.42f), 0.25f); };
                auto o = into ({ u, v, 6 }), d = normalize (into ({ 0, 0, -1 }));
                const auto trace = [&] (V3 from, V3 dir, bool inside, V3& n)
                {
                    auto enter = -1e9f, leave = 1e9f;
                    V3 nEnter, nLeave;
                    for (const auto& p : planes)
                    {
                        const auto dn = dot (dir, p.n), dist = p.d - dot (from, p.n);
                        if (std::abs (dn) < 1e-6f) { if (dist < 0) return -1.0f; continue; }
                        const auto t = dist / dn;
                        if (dn < 0) { if (t > enter) enter = t, nEnter = p.n; }
                        else if (t < leave) leave = t, nLeave = p.n;
                    }
                    if (enter > leave) return -1.0f;
                    n = inside ? nLeave : nEnter;
                    return inside ? leave : enter;
                };
                V3 n;
                const auto t = trace (o, d, false, n);
                if (t < 0) continue;
                covered += 1;
                auto p = o + d * t;
                const auto facing = -dot (d, n), fresnel = 0.05f + 0.95f * std::pow (1 - facing, 5.0f);
                V3 colour = around (reflect (d, n)) * fresnel;
                // in, and round the inside until it gets out; red bends a little less than blue
                for (int channel = 0; channel < 3; ++channel)
                {
                    const auto index = 1.50f + 0.045f * channel;
                    const auto bend = [] (V3 dir, V3 normal, float eta, V3& out) { const auto cosi = -dot (dir, normal), kk = 1 - eta * eta * (1 - cosi * cosi); if (kk < 0) return false; out = normalize (dir * eta + normal * (eta * cosi - std::sqrt (kk))); return true; };
                    V3 dir, m;
                    bend (d, n, 1 / index, dir);
                    auto at = p;
                    auto strength = 1 - fresnel, path = 0.0f;
                    V3 found;
                    for (int i = 0; i < 6; ++i)
                    {
                        const auto len = trace (at + dir * 1e-3f, dir, true, m);
                        if (len < 0) break;
                        at = at + dir * len;
                        path += len;
                        V3 out;
                        if (bend (dir, -m, index, out)) { found = out.y > -0.1f ? around (out) * 1.25f : mix (V3 (0.10f, 0.42f, 0.85f), V3 (0.01f, 0.10f, 0.42f), clamp01 (-1.4f * out.y)); break; }
                        dir = reflect (dir, m);
                        found = V3 (0.35f, 0.75f, 0.95f);
                    }
                    const auto tint = std::exp (-path * (channel == 0 ? 0.55f : channel == 1 ? 0.10f : 0.01f));
                    (channel == 0 ? colour.x : channel == 1 ? colour.y : colour.z) += strength * tint * (channel == 0 ? found.x : channel == 1 ? found.y : found.z);
                }
                sum += colour * 0.92f;
            }
            const int x = (int) (x0 * s) + column, y = (int) (y0 * s) + row;
            if (covered > 0) { c.at (x, y) = sum / 16; c.cover (x, y) = covered / 16; }
        }
    });
}

//==============================================================================
// The glass orbs, 72 panel pixels a tile with a ball of radius 27 in the middle

constexpr float orbTile = 72, orbRadius = 27;

static void eachPixel (Canvas& c, float x0, float y0, float w, float h, const std::function<void (int, int, float, float)>& paint)
{
    parallel ((int) (h * c.scale), [&] (int row)
    {
        for (int column = 0; column < (int) (w * c.scale); ++column)
            paint ((int) (x0 * c.scale) + column, (int) (y0 * c.scale) + row, (column + 0.5f) / c.scale, (row + 0.5f) / c.scale);
    });
}

static void emptyOrb (Canvas& c, float x0, float y0)
{
    eachPixel (c, x0, y0, orbTile, orbTile, [&] (int x, int y, float px, float py)
    {
        const auto u = (px - 36) / orbRadius, v = (py - 36) / orbRadius, d = std::hypot (u, v);
        const auto shadow = std::hypot (u, (v - 0.13f) / 0.98f);
        if (d > 1) c.over (x, y, hex (0x04365f), 0.50f * smooth (1.24f, 0.92f, shadow));
        const auto cov = clamp01 ((1 - d) * orbRadius * c.scale + 0.5f);
        if (cov <= 0) return;
        // thin glass: you see through the middle, less towards the edge
        auto colour = mix (hex (0xd8f7ff), hex (0x4fb6e4), smooth (-0.9f, 0.9f, v)) * (0.80f + 0.35f * smooth (0.2f, 0.95f, v));
        auto alpha = 0.42f + 0.50f * std::pow (d, 4.0f);
        const auto rim = smooth (0.90f, 0.985f, d);
        colour = mix (colour, hex (0x0b5f9e), 0.72f * rim);
        const auto inner = std::exp (-std::pow ((d - 0.90f) / 0.030f, 2.0f));
        colour = mix (colour, V3 (1.1f), 0.75f * inner * (0.35f + 0.65f * smooth (-0.2f, 0.9f, std::abs (v))));
        alpha = std::max (alpha, std::max (0.88f * rim, 0.75f * inner));
        c.over (x, y, colour, cov * alpha);
    });
}

static void fullOrb (Canvas& c, float x0, float y0, V3 dark, V3 middle, V3 bright)
{
    eachPixel (c, x0, y0, orbTile, orbTile, [&] (int x, int y, float px, float py)
    {
        const auto r = orbRadius * 0.93f, u = (px - 36) / r, v = (py - 36) / r, d = std::hypot (u, v);
        const auto cov = clamp01 ((1 - d) * r * c.scale + 0.5f);
        if (cov <= 0) return;
        // light comes in at the top, and the ball gathers it at the bottom
        auto colour = mix (middle, dark, smooth (0.25f, 1.0f, d) * (0.55f + 0.45f * smooth (0.3f, -0.9f, v)));
        const auto gathered = std::exp (-(u * u / 0.34f + (v - 0.56f) * (v - 0.56f) / 0.13f));
        colour = mix (colour, bright, 0.95f * gathered) + bright * (0.35f * gathered * gathered);
        colour = colour * (1 - 0.35f * smooth (0.86f, 1.0f, d));
        c.over (x, y, colour, cov * 0.96f);
    });
}

static void orbShine (Canvas& c, float x0, float y0)
{
    eachPixel (c, x0, y0, orbTile, orbTile, [&] (int x, int y, float px, float py)
    {
        const auto u = (px - 36) / orbRadius, v = (py - 36) / orbRadius, d = std::hypot (u, v);
        if (d > 1.02f) return;
        const auto e = std::hypot (u / 0.74f, (v + 0.44f) / 0.44f);
        const auto top = smooth (1.02f, 0.93f, e) * mix (0.88f, 0.10f, smooth (-0.88f, 0.02f, v));
        const auto spot = smooth (0.17f, 0.07f, std::hypot (u + 0.36f, (v + 0.56f) * 1.3f)) * 0.95f;
        const auto low = std::exp (-std::pow ((d - 0.86f) / 0.055f, 2.0f)) * smooth (0.45f, 0.95f, v) * 0.55f;
        c.over (x, y, V3 (1), std::max ({ top, spot, low }) * clamp01 ((1 - d) * 30));
    });
}

static void bubble (Canvas& c, float x0, float y0, float size)
{
    eachPixel (c, x0, y0, size, size, [&] (int x, int y, float px, float py)
    {
        const auto r = 0.44f * size, u = (px - 0.5f * size) / r, v = (py - 0.5f * size) / r, d = std::hypot (u, v);
        const auto cov = clamp01 ((1 - d) * r * c.scale + 0.5f);
        if (cov <= 0) return;
        const auto angle = std::atan2 (v, u), film = 6.2832f * (0.8f * d * d + 0.16f * angle + 0.1f);
        const auto rainbow = V3 (0.5f) + V3 (std::cos (film), std::cos (film + 2.1f), std::cos (film + 4.2f)) * 0.5f;
        auto colour = mix (V3 (0.86f, 0.98f, 1.0f), rainbow, 0.30f * d) * 1.05f;
        auto alpha = 0.09f + 0.62f * std::pow (d, 6.0f);
        const auto spot = smooth (0.30f, 0.12f, std::hypot (u + 0.40f, (v + 0.46f) * 1.25f)), low = std::exp (-std::pow ((d - 0.80f) / 0.07f, 2.0f)) * smooth (0.35f, 0.9f, u * 0.5f + v * 0.85f);
        colour = mix (colour, V3 (1.15f), std::max (spot, low));
        alpha = std::max ({ alpha, 0.95f * spot, 0.60f * low });
        c.over (x, y, colour, cov * alpha);
    });
}

int main (int argc, char** argv)
{
    const std::string folder = argc > 1 ? argv[1] : ".";
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 4.0f;
    Canvas c ((int) (sheetWidth * scale), (int) (sheetHeight * scale), scale);

    // the first row: the orbs. Glass alone, five liquids, and the light that lies on top
    emptyOrb (c, 0, 0);
    fullOrb (c, 72, 0, hex (0x04809c), hex (0x18c4dc), hex (0xb4fff4));  // aqua
    fullOrb (c, 144, 0, hex (0x083f9e), hex (0x1677e8), hex (0x86dcff)); // blue
    fullOrb (c, 216, 0, hex (0x3a3aa8), hex (0x7d86f0), hex (0xdfe0ff)); // evening sky
    fullOrb (c, 288, 0, hex (0xc24a00), hex (0xff9a0a), hex (0xfff07a)); // sunshine
    fullOrb (c, 360, 0, hex (0x24780a), hex (0x62c414), hex (0xe6ff72)); // grass
    orbShine (c, 432, 0);

    // the second: the duck, the birds with their beaks shut and open, a bubble
    render (c, 0, 72, 88, 88, { 3.72f, 0.14f, 1.66f, { 0.10f, 0.42f, 0 } }, duck);
    const Plumage blue { hex (0x1c7fe6), hex (0xff8f3a), hex (0xfff4e4), hex (0x3a3f4a) }, rosy { hex (0xffcf20), hex (0xff5a48), hex (0xfff6d8), hex (0xe8741a) };
    render (c, 88, 72, 44, 44, { -0.50f, 0.10f, 1.32f, { -0.02f, 0.10f, 0 } }, bird (blue, 0.02f));
    render (c, 132, 72, 44, 44, { -0.50f, 0.10f, 1.32f, { -0.02f, 0.10f, 0 } }, bird (blue, 0.42f));
    render (c, 88, 116, 44, 44, { 3.64f, 0.10f, 1.32f, { -0.02f, 0.10f, 0 } }, bird (rosy, 0.02f));
    render (c, 132, 116, 44, 44, { 3.64f, 0.10f, 1.32f, { -0.02f, 0.10f, 0 } }, bird (rosy, 0.42f));
    bubble (c, 180, 76, 40);

    // the third: what's on the dock
    crystal (c, 0, 162, 48);
    render (c, 48, 162, 48, 48, { -0.35f, 0.10f, 1.36f, {} }, kalimba);
    render (c, 96, 162, 48, 48, { -0.30f, 0.12f, 1.42f, { 0.02f, 0, 0 } }, marimba);
    render (c, 144, 162, 48, 48, { -0.52f, 0.36f, 1.55f, { 0.10f, 0.02f, 0 } }, musicBox);
    render (c, 192, 162, 48, 48, { -0.35f, 0.15f, 1.42f, { 0.02f, 0.12f, 0 } }, firefly);

    const auto screen = [] (V3 p) { const auto soft = [] (float v) { v = std::max (0.0f, v); return v < 0.8f ? v : 0.8f + 0.2f * (1 - std::exp (-(v - 0.8f) / 0.2f)); }; return V3 (soft (p.x), soft (p.y), soft (p.z)); };
    for (size_t i = 0; i < c.rgb.size(); ++i)
        if (c.a[i] > 0.001f) c.rgb[i] = screen (c.rgb[i] / c.a[i]) * c.a[i];
    const bool ok = savePng (c, folder + "/dewpoint_sprites.png", true);
    std::printf ("%s\n", ok ? "painted" : "could not write");
    return ok ? 0 : 1;
}
