// Paints the empty airport gate on Say Again's panel, with Dead Reckoning's path tracer: gate <out.png> [samples]
#define main places
#include "../DeadReckoning/places.cpp"
#undef main

static Scene gatePlace()
{
    Scene s; s.outside = true; s.eye = { 2.1f, 1.55f, -1.5f }; s.look = { -0.9f, 1.55f, 9 }; s.wide = 0.98f;
    const auto wall = hex (0xe4ddd0), steel = hex (0xb9bcbc);
    auto add = [&] (V3 lo, V3 hi, V3 c, int k, float m = 0) { s.boxes.push_back ({ lo, hi, c, k, m }); };
    add ({ -7, -0.1f, -5 }, { 6, 0, 40 }, hex (0x6f7f86), checker, 0.17f);              // the floor
    s.boxes.back().colour = hex (0xb9b4a6);
    add ({ -7, 4.0f, -5 }, { 6, 4.2f, 40 }, hex (0xe9e6de), ceilingTile);
    add ({ 5.8f, 0, -5 }, { 6, 4, 40 }, wall, plain);
    add ({ -7, 0, 39.8f }, { 6, 4, 40 }, wall, plain);
    add ({ -7, 0, -5.2f }, { 6, 4, -5 }, wall, plain);
    add ({ -7.1f, 0, -5 }, { -6.9f, 0.42f, 40 }, steel, plain, 0.1f);                     // the windows, all the way down the left
    add ({ -7.1f, 3.55f, -5 }, { -6.9f, 4, 40 }, steel, plain, 0.1f);
    for (float z = -3; z < 40; z += 3.1f) add ({ -7.1f, 0, z }, { -6.85f, 4, z + 0.16f }, steel, plain, 0.1f);
    add ({ -400, -4.2f, -400 }, { -7.2f, -4, 900 }, hex (0x8d9688), plain);                 // the apron, and nothing on it
    add ({ -95, -4, 120 }, { -60, 6, 150 }, hex (0xa9b4bc), plain);
    add ({ -72, -4, 96 }, { -69, 17, 99 }, hex (0xb4bcc2), plain);
    add ({ -74, 17, 94 }, { -67, 21, 101 }, hex (0x6f8896), plain, 0.3f);
    for (int row = 0; row < 6; ++row)                                                     // seats, back to back, for everybody
        for (int n = 0; n < 6; ++n)
            for (const float side : { -1.0f, 1.0f })
            {
                const auto z = 4.2f + 3.6f * row, x = -4.9f + 0.66f * n;
                const auto c = hex (row == 1 && n == 4 && side < 0 ? 0xc03a24 : 0x2c4a6a);
                add ({ x, 0.40f, std::min (z, z + side * 0.50f) }, { x + 0.56f, 0.47f, std::max (z, z + side * 0.50f) }, c, plain, 0.05f);
                add ({ x, 0.47f, std::min (z + side * 0.02f, z + side * 0.07f) }, { x + 0.56f, 0.98f, std::max (z + side * 0.02f, z + side * 0.07f) }, c, plain, 0.05f);
                if (n % 2 == 0) add ({ x + 0.25f, 0, z + side * 0.2f - 0.03f }, { x + 0.31f, 0.40f, z + side * 0.2f + 0.03f }, steel, plain, 0.3f);
            }
    add ({ 3.9f, 0, 9 }, { 5.0f, 1.08f, 10.6f }, hex (0xd8cfc0), plain, 0.03f);              // the desk, and the door to the plane
    add ({ 5.74f, 0, 12 }, { 5.8f, 2.3f, 14 }, V3 (0.02f, 0.03f, 0.04f), plain);
    add ({ 5.1f, 2.5f, 11.4f }, { 5.8f, 3.1f, 11.5f }, hex (0xf2b705), plain);
    add ({ 2.9f, 0, 7.0f }, { 3.25f, 0.62f, 7.55f }, hex (0xb5302a), plain, 0.05f);           // somebody forgot something
    add ({ 3.02f, 0.62f, 7.25f }, { 3.13f, 0.95f, 7.29f }, hex (0x303030), plain);
    for (int i = 0; i < 9; ++i) s.lamps.push_back ({ { 2.4f, 3.985f, 1.0f + 4.4f * i }, { 0.28f, 0, 0.75f }, V3 (5.2f, 5.1f, 4.6f) });
    return s;
}

int main (int argc, char** argv)
{
    constexpr int w = 960, h = 320;
    const auto s = gatePlace();
    const int samples = argc > 2 ? std::atoi (argv[2]) : 200;
    Canvas c (w, h, 1);
    const auto f = normalize (s.look - s.eye), side = normalize (cross ({ 0, 1, 0 }, f)), up = cross (f, side);
    parallel (h, [&] (int y)
    {
        Random r ((uint32_t) (y * 7919 + 13));
        for (int x = 0; x < w; ++x)
        {
            V3 sum;
            for (int i = 0; i < samples; ++i)
            {
                const auto u = ((x + r.next()) / w * 2 - 1) * s.wide, v = (1 - (y + r.next()) / h * 2) * s.wide * h / w + 0.03f;
                const auto l = radiance (s, s.eye, normalize (f + side * u + up * v), r);
                sum += { std::min (l.x, 5.0f), std::min (l.y, 5.0f), std::min (l.z, 5.0f) };
            }
            auto p = sum / (float) samples;
            const auto t = [] (float a) { return 1 - std::exp (-1.9f * a); };
            p = V3 (t (p.x * 1.06f), t (p.y), t (p.z * 0.92f));
            const auto edge = std::hypot ((x - w * 0.5f) / (w * 0.5f), (y - h * 0.5f) / (h * 0.5f) * 0.5f);
            c.at (x, y) = p * (1.04f - 0.30f * smooth (0.5f, 1.15f, edge)); c.cover (x, y) = 1;
        }
    });
    return savePng (c, argc > 1 ? argv[1] : "gate.png", false) ? 0 : 1;
}
