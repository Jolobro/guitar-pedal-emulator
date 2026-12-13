#pragma once

// Small building blocks for circuit-level pedal models. Plain C++ with no JUCE, so the
// fitting tools in Tools/ can compile the same code as the plugin.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace pe::ck
{
/** Smooth hard clip: linear between lo and hi, rounded over roughly +-knee. */
inline double softClip (double u, double lo, double hi, double knee) noexcept
{
    auto softplus = [] (double x) { return x > 0.0 ? x + std::log1p (std::exp (-x)) : std::log1p (std::exp (x)); };
    return u - knee * softplus ((u - hi) / knee) + knee * softplus ((lo - u) / knee);
}

/** Safeguarded Newton/bisection for an increasing function f on [lo, hi]. */
template <typename F>
double solveIncreasing (F&& f, double lo, double hi, double guess, int maxIter = 60, double tol = 1e-10)
{
    double x = std::clamp (guess, lo, hi);
    for (int i = 0; i < maxIter; ++i)
    {
        const auto fx = f (x);
        if (std::abs (fx) < tol)
            break;
        if (fx > 0) hi = x; else lo = x;
        const auto h = 1e-6 * (1.0 + std::abs (x));
        const auto d = (f (x + h) - fx) / h;
        auto next = d > 0 ? x - fx / d : 0.5 * (lo + hi);
        if (! (next > lo && next < hi))
            next = 0.5 * (lo + hi);
        if (std::abs (next - x) < tol * (1.0 + std::abs (x)))
        {
            x = next;
            break;
        }
        x = next;
    }
    return x;
}

/** First-order high-pass (series C, shunt R), bilinear. */
struct HighPass
{
    double b0 = 1, a1 = 0, z = 0;
    void setup (double R, double C, double fs) noexcept
    {
        const auto K = 2.0 * fs * R * C;
        b0 = K / (1.0 + K);
        a1 = (1.0 - K) / (1.0 + K);
    }
    double process (double x) noexcept
    {
        const auto y = b0 * x + z;
        z = -b0 * x - a1 * y;
        return y;
    }
    void reset() noexcept { z = 0; }
};

/** Non-inverting op-amp stage: Rf||Cf from out to minus, Rg + Cg from minus to ground.
    Capacitor state follows the real (clipped) output, as in hardware (see XXLCircuit.h). */
struct OpAmpStage
{
    double Rf = 1, Gcf = 0, Rg = 1, Rcg = 1, Jf = 0, Jg = 0;

    void setup (double newRf, double Cf, double newRg, double Cg, double fs) noexcept
    {
        Rf = newRf; Gcf = 2.0 * Cf * fs; Rg = newRg; Rcg = 1.0 / (2.0 * Cg * fs);
    }
    void setGainLegResistance (double r) noexcept { Rg = r; }
    void reset() noexcept { Jf = Jg = 0; }

    double process (double vPlus, double lo, double hi, double knee) noexcept
    {
        const auto Gf = 1.0 / Rf + Gcf, Gs = 1.0 / (Rg + Rcg), Eg = Jg * Rcg;
        const auto alpha = Gf / (Gf + Gs), beta = (-Jf + Eg * Gs) / (Gf + Gs);
        const auto vOut = softClip ((vPlus - beta) / alpha, lo, hi, knee);
        const auto vMinus = alpha * vOut + beta;
        const auto vCf = vOut - vMinus;
        Jf = 2.0 * Gcf * vCf - Jf;
        const auto iG = (vMinus - Eg) * Gs;
        const auto vCg = vMinus - iG * Rg;
        Jg = vCg / Rcg + iG;
        return vOut;
    }
};

/** Linear R/C network solved by nodal analysis with trapezoidal capacitors.
    Node 0 is ground. One input: a voltage source with series resistance into a node.
    Changing a resistor (pot) rebuilds the inverse matrix and keeps capacitor state. */
template <int MaxNodes>
class LinearNetwork
{
public:
    int addNode() { return ++numNodes; }
    int addResistor (int a, int b, double r) { elements.push_back ({ a, b, r, false, 0 }); return (int) elements.size() - 1; }
    int addCapacitor (int a, int b, double c) { elements.push_back ({ a, b, c, true, 0 }); return (int) elements.size() - 1; }
    void setInput (int node, double seriesResistance) { inNode = node; inR = seriesResistance; }
    void setValue (int element, double value) noexcept { elements[(size_t) element].value = value; dirty = true; }

    void prepare (double newFs) { fs = newFs; dirty = true; rebuild(); reset(); }
    void reset() noexcept { for (auto& e : elements) e.J = 0; v.fill (0); }

    /** Advance one sample with input voltage vin. Returns nothing; read voltages with node(). */
    void process (double vin) noexcept
    {
        if (dirty)
            rebuild();
        std::array<double, MaxNodes> rhs {};
        rhs[(size_t) inNode - 1] += vin / inR;
        for (auto& e : elements)
            if (e.isCap)
            {
                if (e.a > 0) rhs[(size_t) e.a - 1] += e.J;
                if (e.b > 0) rhs[(size_t) e.b - 1] -= e.J;
            }
        for (int i = 0; i < numNodes; ++i)
        {
            double s = 0;
            for (int j = 0; j < numNodes; ++j)
                s += inv[(size_t) i][(size_t) j] * rhs[(size_t) j];
            v[(size_t) i] = s;
        }
        for (auto& e : elements)
            if (e.isCap)
            {
                const auto vab = node (e.a) - node (e.b);
                const auto G = 2.0 * e.value * fs;
                e.J = 2.0 * G * vab - e.J;
            }
    }

    double node (int n) const noexcept { return n == 0 ? 0.0 : v[(size_t) n - 1]; }

    /** Steady-state transfer from the input voltage to a node at one frequency (analog, exact). */
    std::complex<double> response (int outNode, double freqHz) const
    {
        using C = std::complex<double>;
        const auto n = (size_t) numNodes;
        std::array<std::array<C, MaxNodes + 1>, MaxNodes> m {};
        const C jw (0.0, 2.0 * M_PI * freqHz);
        auto stamp = [&] (int a, int b, C y)
        {
            if (a > 0) m[(size_t) a - 1][(size_t) a - 1] += y;
            if (b > 0) m[(size_t) b - 1][(size_t) b - 1] += y;
            if (a > 0 && b > 0) { m[(size_t) a - 1][(size_t) b - 1] -= y; m[(size_t) b - 1][(size_t) a - 1] -= y; }
        };
        for (auto& e : elements)
            stamp (e.a, e.b, e.isCap ? jw * e.value : C (1.0 / e.value));
        stamp (inNode, 0, 1.0 / inR);
        m[(size_t) inNode - 1][n] = 1.0 / inR;
        for (size_t c = 0; c < n; ++c)
        {
            size_t piv = c;
            for (size_t r = c + 1; r < n; ++r)
                if (std::abs (m[r][c]) > std::abs (m[piv][c])) piv = r;
            std::swap (m[piv], m[c]);
            for (size_t r = 0; r < n; ++r)
                if (r != c)
                {
                    const auto f = m[r][c] / m[c][c];
                    for (size_t k = c; k <= n; ++k) m[r][k] -= f * m[c][k];
                }
        }
        const auto i = (size_t) outNode - 1;
        return m[i][n] / m[i][i];
    }

private:
    struct Element { int a, b; double value; bool isCap; double J; };

    void rebuild() noexcept
    {
        dirty = false;
        std::array<std::array<double, 2 * MaxNodes>, MaxNodes> m {};
        auto stamp = [&] (int a, int b, double g)
        {
            if (a > 0) m[(size_t) a - 1][(size_t) a - 1] += g;
            if (b > 0) m[(size_t) b - 1][(size_t) b - 1] += g;
            if (a > 0 && b > 0) { m[(size_t) a - 1][(size_t) b - 1] -= g; m[(size_t) b - 1][(size_t) a - 1] -= g; }
        };
        for (auto& e : elements)
            stamp (e.a, e.b, e.isCap ? 2.0 * e.value * fs : 1.0 / e.value);
        stamp (inNode, 0, 1.0 / inR);
        const auto n = (size_t) numNodes;
        for (size_t i = 0; i < n; ++i)
            m[i][n + i] = 1.0;
        for (size_t c = 0; c < n; ++c) // Gauss-Jordan with partial pivoting
        {
            size_t p = c;
            for (size_t r = c + 1; r < n; ++r)
                if (std::abs (m[r][c]) > std::abs (m[p][c])) p = r;
            std::swap (m[p], m[c]);
            const auto d = m[c][c];
            for (size_t k = 0; k < 2 * n; ++k) m[c][k] /= d;
            for (size_t r = 0; r < n; ++r)
                if (r != c)
                {
                    const auto f = m[r][c];
                    if (f != 0.0)
                        for (size_t k = 0; k < 2 * n; ++k) m[r][k] -= f * m[c][k];
                }
        }
        for (size_t i = 0; i < n; ++i)
            for (size_t j = 0; j < n; ++j)
                inv[i][j] = m[i][n + j];
    }

    std::vector<Element> elements;
    int numNodes = 0, inNode = 1;
    double inR = 1.0, fs = 48000.0;
    bool dirty = true;
    std::array<std::array<double, MaxNodes>, MaxNodes> inv {};
    std::array<double, MaxNodes> v {};
};

/** 12AX7-style triode, Koren model. Currents in amps, volts in volts. */
struct TriodeModel
{
    double mu = 100.0, ex = 1.4, kg1 = 1060.0, kp = 600.0, kvb = 300.0;
    double gridScale = 2e-4, gridOnset = 0.0; // grid current = gridScale * max(0, Vgk - onset)^1.5

    double plateCurrent (double vgk, double vpk) const noexcept
    {
        if (vpk <= 0.0) return 0.0;
        const auto e1 = vpk / kp * std::log1p (std::exp (kp * (1.0 / mu + vgk / std::sqrt (kvb + vpk * vpk))));
        return e1 > 0.0 ? std::pow (e1, ex) / kg1 : 0.0;
    }
    double gridCurrent (double vgk) const noexcept
    {
        const auto x = vgk - gridOnset;
        return x > 0.0 ? gridScale * x * std::sqrt (x) : 0.0;
    }
};

/** Common-cathode triode stage with grid stopper, unbypassed cathode resistor and plate
    resistor, fed through a coupling cap with a grid-leak resistor. The memoryless part
    (grid node -> plate voltage, grid current) is tabulated once; per sample only the
    coupling cap needs solving, so grid-current bias shift ("blocking") is included. */
class TriodeStage
{
public:
    struct Config
    {
        double supply = 280.0, Ra = 100e3, Rk = 1e3, Rstopper = 47e3, Rleak = 220e3, Ccouple = 47e-9;
        double tableMin = -60.0, tableMax = 60.0;
        TriodeModel tube;
    };

    void configure (const Config& newConfig)
    {
        cfg = newConfig;
        buildTable();
    }

    void prepare (double fs) noexcept { Gc = 2.0 * cfg.Ccouple * fs; reset(); }
    void reset() noexcept { J = 0; lastV = 0; }

    /** Quiescent plate voltage (no signal). */
    double quiescentPlate() const noexcept { return lookup (0.0).plate; }

    /** Input: source voltage before the coupling cap (AC, no DC). Returns plate voltage minus quiescent. */
    double process (double vin) noexcept
    {
        // KCL at the coupling node g: Gc (vin - g) - J = g / Rleak + Ig(g)
        const auto gl = 1.0 / cfg.Rleak;
        auto g = (Gc * vin - J) / (Gc + gl); // no grid current
        auto e = lookup (g);
        if (e.grid > 0.0)
        {
            for (int it = 0; it < 6; ++it)
            {
                const auto r = Gc * (vin - g) - J - g * gl - e.grid;
                const auto d = -Gc - gl - e.gridSlope;
                const auto dg = r / d;
                g -= dg;
                e = lookup (g);
                if (std::abs (dg) < 1e-9) break;
            }
        }
        const auto ic = Gc * (vin - g) - J;
        J = Gc * (vin - g) + ic; // trapezoidal history
        lastV = g;
        return e.plate - q;
    }

private:
    struct Entry { double plate, grid, gridSlope; };

    Entry lookup (double g) const noexcept
    {
        const auto pos = std::clamp ((g - cfg.tableMin) / step, 0.0, (double) (table.size() - 2) - 1e-9);
        const auto i = (size_t) pos;
        const auto f = pos - (double) i;
        const auto& a = table[i];
        const auto& b = table[i + 1];
        return { a.plate + f * (b.plate - a.plate), a.grid + f * (b.grid - a.grid), (b.grid - a.grid) / step };
    }

    void buildTable()
    {
        constexpr int n = 4097;
        table.resize (n);
        step = (cfg.tableMax - cfg.tableMin) / (n - 1);
        const auto& t = cfg.tube;
        double vkGuess = 1.0;
        for (int i = 0; i < n; ++i)
        {
            const auto g = cfg.tableMin + step * i;
            double ip = 0, ig = 0, vg = g;
            auto residual = [&] (double vk)
            {
                // grid node: vg = g - Rstopper * Ig(vg - vk)
                vg = g;
                if (g > vk + t.gridOnset)
                    vg = solveIncreasing ([&] (double x) { return x - g + cfg.Rstopper * t.gridCurrent (x - vk); }, vk + t.gridOnset, g, g);
                ig = t.gridCurrent (vg - vk);
                const auto ipMax = (cfg.supply - vk) / cfg.Ra;
                ip = ipMax <= 0 ? 0.0
                                : solveIncreasing ([&] (double x) { return x - t.plateCurrent (vg - vk, cfg.supply - cfg.Ra * x - vk); }, 0.0, ipMax, 0.5 * ipMax);
                return vk - (ip + ig) * cfg.Rk;
            };
            const auto vk = solveIncreasing (residual, 0.0, cfg.supply, vkGuess);
            residual (vk);
            vkGuess = vk;
            table[(size_t) i] = { cfg.supply - cfg.Ra * ip, ig, 0.0 };
        }
        q = lookup (0.0).plate;
    }

    Config cfg;
    std::vector<Entry> table;
    double step = 1.0, Gc = 0, J = 0, lastV = 0, q = 0;
};
} // namespace pe::ck
