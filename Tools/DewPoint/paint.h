// Small tools for painting: vectors, noise, a picture, and threads.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include <zlib.h>

struct V2 { float x = 0, y = 0; };
struct V3
{
    float x = 0, y = 0, z = 0;
    V3() = default;
    V3 (float a) : x (a), y (a), z (a) {}
    V3 (float a, float b, float c) : x (a), y (b), z (c) {}
    V3 operator+ (V3 o) const { return { x + o.x, y + o.y, z + o.z }; }
    V3 operator- (V3 o) const { return { x - o.x, y - o.y, z - o.z }; }
    V3 operator* (V3 o) const { return { x * o.x, y * o.y, z * o.z }; }
    V3 operator* (float s) const { return { x * s, y * s, z * s }; }
    V3 operator/ (float s) const { return { x / s, y / s, z / s }; }
    V3 operator-() const { return { -x, -y, -z }; }
    V3& operator+= (V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
};
inline V3 operator* (float s, V3 v) { return v * s; }
inline float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross (V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length (V3 v) { return std::sqrt (dot (v, v)); }
inline V3 normalize (V3 v) { return v / std::max (1e-9f, length (v)); }
inline float clamp01 (float x) { return std::min (1.0f, std::max (0.0f, x)); }
inline float mix (float a, float b, float t) { return a + (b - a) * t; }
inline V3 mix (V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float smooth (float a, float b, float x) { const auto t = clamp01 ((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline V3 reflect (V3 d, V3 n) { return d - n * (2 * dot (d, n)); }
inline V3 hex (uint32_t c) // a colour as it's written, turned into light
{
    const auto f = [] (uint32_t v) { const auto s = (float) (v & 255u) / 255.0f; return s <= 0.04045f ? s / 12.92f : std::pow ((s + 0.055f) / 1.055f, 2.4f); };
    return { f (c >> 16), f (c >> 8), f (c) };
}

inline uint32_t hashed (int x, int y, int z = 0)
{
    auto h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) z * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    h *= 2246822519u;
    return h ^ (h >> 13);
}
inline float hash01 (int x, int y, int z = 0) { return (float) (hashed (x, y, z) & 0xffffffu) / 16777215.0f; }

inline float noise (V3 p)
{
    const auto fx = std::floor (p.x), fy = std::floor (p.y), fz = std::floor (p.z);
    const auto ease = [] (float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    const auto u = ease (p.x - fx), v = ease (p.y - fy), w = ease (p.z - fz);
    const int i = (int) fx, j = (int) fy, k = (int) fz;
    const auto at = [&] (int a, int b, int c) { return hash01 (i + a, j + b, k + c); };
    return mix (mix (mix (at (0, 0, 0), at (1, 0, 0), u), mix (at (0, 1, 0), at (1, 1, 0), u), v), mix (mix (at (0, 0, 1), at (1, 0, 1), u), mix (at (0, 1, 1), at (1, 1, 1), u), v), w);
}
inline float fbm (V3 p, int octaves)
{
    auto sum = 0.0f, size = 0.5f;
    for (int i = 0; i < octaves; ++i, size *= 0.5f, p = V3 (0.80f * p.x + 0.60f * p.z, p.y, -0.60f * p.x + 0.80f * p.z) * 2.03f + V3 (1.7f, 9.2f, 3.1f))
        sum += size * noise (p);
    return sum;
}

struct Random
{
    explicit Random (uint32_t s) : state (s * 747796405u + 2891336453u) {}
    float next() { state = state * 747796405u + 2891336453u; auto w = ((state >> ((state >> 28) + 4)) ^ state) * 277803737u; return (float) (((w >> 22) ^ w) >> 8) / 16777216.0f; }
    float between (float a, float b) { return a + (b - a) * next(); }
    uint32_t state;
};

/** Light on a canvas, with how much of it is covered. (Colours are premultiplied.) */
struct Canvas
{
    Canvas (int width, int height, float scale_) : w (width), h (height), scale (scale_), rgb ((size_t) (w * h)), a ((size_t) (w * h)) {}
    V3& at (int x, int y) { return rgb[(size_t) (y * w + x)]; }
    V3 at (int x, int y) const { return rgb[(size_t) (y * w + x)]; }
    float& cover (int x, int y) { return a[(size_t) (y * w + x)]; }
    void over (int x, int y, V3 c, float alpha)
    {
        if (x < 0 || y < 0 || x >= w || y >= h || alpha <= 0) return;
        alpha = std::min (1.0f, alpha);
        at (x, y) = at (x, y) * (1 - alpha) + c * alpha;
        cover (x, y) = cover (x, y) * (1 - alpha) + alpha;
    }
    void glow (int x, int y, V3 c) { if (x >= 0 && y >= 0 && x < w && y < h) at (x, y) += c; }
    V3 sample (float x, float y) const // in pixels of the canvas
    {
        x = std::min ((float) w - 1.001f, std::max (0.0f, x));
        y = std::min ((float) h - 1.001f, std::max (0.0f, y));
        const int i = (int) x, j = (int) y;
        const auto u = x - i, v = y - j;
        const auto p = [&] (int a_, int b) { return rgb[(size_t) ((j + b) * w + i + a_)]; };
        return mix (mix (p (0, 0), p (1, 0), u), mix (p (0, 1), p (1, 1), u), v);
    }
    int w, h;
    float scale; // pixels to a panel pixel
    std::vector<V3> rgb;
    std::vector<float> a;
};

inline void parallel (int count, const std::function<void (int)>& job)
{
    std::atomic<int> next { 0 };
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < std::max (1u, std::thread::hardware_concurrency() - 2); ++t) // (leave two cores to whoever is working on this Mac)
        threads.emplace_back ([&] { for (int i; (i = next++) < count;) job (i); });
    for (auto& t : threads)
        t.join();
}

/** Spreads a canvas out by about this many of its pixels. */
inline void blur (Canvas& c, float radius)
{
    const int reach = std::max (1, (int) std::round (radius / 1.7f));
    for (int times = 0; times < 3; ++times)
    {
        auto from = c.rgb;
        parallel (c.h, [&] (int y)
        {
            V3 sum;
            for (int x = -reach; x <= reach; ++x) sum += from[(size_t) (y * c.w + std::clamp (x, 0, c.w - 1))];
            for (int x = 0; x < c.w; ++x)
            {
                c.at (x, y) = sum / (float) (2 * reach + 1);
                sum += from[(size_t) (y * c.w + std::min (c.w - 1, x + reach + 1))] - from[(size_t) (y * c.w + std::max (0, x - reach))];
            }
        });
        from = c.rgb;
        parallel (c.w, [&] (int x)
        {
            V3 sum;
            for (int y = -reach; y <= reach; ++y) sum += from[(size_t) (std::clamp (y, 0, c.h - 1) * c.w + x)];
            for (int y = 0; y < c.h; ++y)
            {
                c.at (x, y) = sum / (float) (2 * reach + 1);
                sum += from[(size_t) (std::min (c.h - 1, y + reach + 1) * c.w + x)] - from[(size_t) (std::max (0, y - reach) * c.w + x)];
            }
        });
    }
}

/** Writes a PNG, 8 bits, with a little dither so that skies don't band. withAlpha: premultiplied light becomes ordinary colour. */
inline bool savePng (const Canvas& c, const std::string& path, bool withAlpha, int x0 = 0, int y0 = 0, int width = -1, int height = -1)
{
    if (width < 0) width = c.w - x0;
    if (height < 0) height = c.h - y0;
    const auto screen = [] (float v) { v = clamp01 (v); return v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow (v, 1.0f / 2.4f) - 0.055f; };
    const int n = withAlpha ? 4 : 3;
    std::vector<uint8_t> raw ((size_t) ((width * n + 1) * height));
    parallel (height, [&] (int y)
    {
        auto* to = raw.data() + (size_t) (y * (width * n + 1));
        *to++ = 0;
        for (int x = 0; x < width; ++x)
        {
            const auto i = (size_t) ((y + y0) * c.w + x + x0);
            const auto alpha = withAlpha ? clamp01 (c.a[i]) : 1.0f;
            const auto p = alpha > 0.001f ? c.rgb[i] / alpha : V3();
            for (const auto v : { p.x, p.y, p.z })
                *to++ = (uint8_t) std::clamp ((int) (255.0f * screen (v) + (withAlpha ? 0.5f : hash01 (x, y, 9))), 0, 255);
            if (withAlpha)
                *to++ = (uint8_t) std::clamp ((int) (255.0f * alpha + 0.5f), 0, 255);
        }
    });
    uLongf size = compressBound ((uLong) raw.size());
    std::vector<uint8_t> packed (size);
    compress2 (packed.data(), &size, raw.data(), (uLong) raw.size(), 9);
    auto* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const auto be = [] (uint32_t v) { return std::array<uint8_t, 4> { (uint8_t) (v >> 24), (uint8_t) (v >> 16), (uint8_t) (v >> 8), (uint8_t) v }; };
    const auto chunk = [&] (const char* name, const uint8_t* data, uint32_t length)
    {
        const auto l = be (length);
        std::fwrite (l.data(), 1, 4, f);
        std::fwrite (name, 1, 4, f);
        if (length > 0) std::fwrite (data, 1, length, f);
        auto crc = crc32 (0, (const Bytef*) name, 4);
        if (length > 0) crc = crc32 (crc, data, length);
        const auto e = be ((uint32_t) crc);
        std::fwrite (e.data(), 1, 4, f);
    };
    const uint8_t magic[] { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
    std::fwrite (magic, 1, 8, f);
    std::array<uint8_t, 13> head {};
    const auto wide = be ((uint32_t) width), tall = be ((uint32_t) height);
    std::copy (wide.begin(), wide.end(), head.begin());
    std::copy (tall.begin(), tall.end(), head.begin() + 4);
    head[8] = 8;
    head[9] = withAlpha ? 6 : 2;
    chunk ("IHDR", head.data(), 13);
    chunk ("IDAT", packed.data(), (uint32_t) size);
    chunk ("IEND", nullptr, 0);
    return std::fclose (f) == 0;
}
