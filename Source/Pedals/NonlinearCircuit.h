#pragma once

// A small transistor-level circuit solver: modified nodal analysis with Newton-Raphson,
// trapezoidal capacitors, diodes and NPN transistors (Ebers-Moll). Plain C++ with no
// JUCE, like CircuitKit.h. Meant for compact subcircuits of up to ~12 nodes, solved
// every (oversampled) sample.
//
// Speed: nodes that no diode or transistor touches are "linear". Their part of the
// system is condensed once (whenever a pot changes), so each Newton iteration only
// solves for the handful of nodes the semiconductors connect to.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace pe::ck
{
template <int MaxNodes>
class NonlinearCircuit
{
public:
    static constexpr double thermalVoltage = 0.025852;

    /** Ground is node 0. */
    static constexpr int ground = 0;

    int addNode() { return ++numNodes; }

    /** A node held at a fixed voltage (a supply rail). */
    int addRail (double volts)
    {
        rails.push_back (volts);
        return railBase + (int) rails.size() - 1;
    }

    int addResistor (int a, int b, double ohms) { return addLinear (a, b, ohms, false); }
    int addCapacitor (int a, int b, double farads) { return addLinear (a, b, farads, true); }
    /** Change a resistor's (or capacitor's) value, e.g. a pot. Capacitor state is kept. */
    void setValue (int element, double value) noexcept
    {
        if (std::abs (linear[(size_t) element].value - value) > 0.0)
        {
            linear[(size_t) element].value = value;
            linearDirty = true;
        }
    }

    /** The audio input: a voltage source with a series resistance into a node. */
    void setInput (int node, double seriesOhms) { inNode = node; inR = seriesOhms; linearDirty = true; }

    void addDiode (int anode, int cathode, double is, double n)
    {
        diodes.push_back ({ anode, cathode, is, n * thermalVoltage });
        partitionDirty = true;
    }

    void addNpn (int base, int collector, int emitter, double is, double betaF, double betaR)
    {
        npns.push_back ({ base, collector, emitter, is, betaF, betaR });
        partitionDirty = true;
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        linearDirty = true;
    }

    /** Finds the DC operating point (capacitors open) by ramping the supply rails up,
        then loads the capacitors with it so processing starts settled. */
    void solveDcOperatingPoint (double inputVolts = 0.0)
    {
        const auto fullRails = rails;
        v.fill (0.0);
        dcMode = true;
        constexpr int steps = 40;
        for (int s = 1; s <= steps; ++s)
        {
            const auto k = (double) s / steps;
            for (size_t i = 0; i < rails.size(); ++i)
                rails[i] = fullRails[i] * k;
            linearDirty = true;
            newton (inputVolts * k, 200, 1e-9);
        }
        rails = fullRails;
        linearDirty = true;
        newton (inputVolts, 400, 1e-10);
        dcMode = false;
        linearDirty = true;

        for (auto& e : linear)
            if (e.isCap)
            {
                const auto vab = voltage (e.a) - voltage (e.b);
                e.J = 2.0 * e.value * fs * vab; // i = G v - J = 0 at rest
            }
        for (int i = 0; i < nN; ++i)
            previous[(size_t) i] = v[(size_t) nlNodes[(size_t) i]];
    }

    /** Advance one sample with the input source at vin. Read node voltages with voltage(). */
    void process (double vin) noexcept
    {
        // predict this sample's semiconductor node voltages from the last two (fewer Newton steps)
        for (int i = 0; i < nN; ++i)
        {
            auto& vi = v[(size_t) nlNodes[(size_t) i]];
            auto& pi = previous[(size_t) i];
            const auto now = vi;
            vi += std::clamp (vi - pi, -0.05, 0.05);
            pi = now;
        }
        newton (vin, 16, 2e-6);
        for (auto& e : linear)
            if (e.isCap)
            {
                const auto G = 2.0 * e.value * fs;
                const auto vab = voltage (e.a) - voltage (e.b);
                const auto current = G * vab - e.J;
                e.J = G * vab + current;
            }
    }

    double voltage (int node) const noexcept
    {
        if (node == ground) return 0.0;
        if (node >= railBase) return rails[(size_t) (node - railBase)];
        return v[(size_t) node - 1];
    }

    int getNumNodes() const noexcept { return numNodes; }
    int lastIterations() const noexcept { return iterations; }

private:
    static constexpr int railBase = 1000;

    struct Linear { int a, b; double value; bool isCap; double J = 0.0; };
    struct Diode { int a, k; double is, nvt; };
    struct Npn { int b, c, e; double is, bf, br; };

    template <int R, int C> using Mat = std::array<std::array<double, C>, R>;

    int addLinear (int a, int b, double value, bool isCap)
    {
        linear.push_back ({ a, b, value, isCap });
        linearDirty = true;
        return (int) linear.size() - 1;
    }

    bool isUnknown (int node) const noexcept { return node > 0 && node < railBase; }

    /** Exponential, continued linearly above a limit so Newton cannot overflow. */
    static double limitedExp (double x, double& derivative) noexcept
    {
        constexpr double xMax = 40.0;
        if (x > xMax)
        {
            const auto e = std::exp (xMax);
            derivative = e;
            return e * (1.0 + x - xMax);
        }
        const auto e = std::exp (x);
        derivative = e;
        return e;
    }

    void partition()
    {
        partitionDirty = false;
        std::array<bool, MaxNodes> isNl {};
        auto mark = [&] (int node) { if (isUnknown (node)) isNl[(size_t) node - 1] = true; };
        for (auto& d : diodes) { mark (d.a); mark (d.k); }
        for (auto& q : npns) { mark (q.b); mark (q.c); mark (q.e); }
        nN = nL = 0;
        for (int i = 0; i < numNodes; ++i)
        {
            if (isNl[(size_t) i]) { reducedIndex[(size_t) i] = nN; nlNodes[(size_t) nN++] = i; }
            else { reducedIndex[(size_t) i] = -1; linNodes[(size_t) nL++] = i; }
        }
    }

    /** Stamps the linear elements, then condenses the linear-only nodes out of the system. */
    void buildLinear()
    {
        if (partitionDirty)
            partition();
        linearDirty = false;

        Mat<MaxNodes, MaxNodes> g {};
        railRhs.fill (0.0);
        auto stamp = [&] (int a, int b, double c)
        {
            const bool ua = isUnknown (a), ub = isUnknown (b);
            if (ua) g[(size_t) a - 1][(size_t) a - 1] += c;
            if (ub) g[(size_t) b - 1][(size_t) b - 1] += c;
            if (ua && ub)
            {
                g[(size_t) a - 1][(size_t) b - 1] -= c;
                g[(size_t) b - 1][(size_t) a - 1] -= c;
            }
            // a fixed-voltage end feeds a constant current into the other node
            if (ua && ! ub) railRhs[(size_t) a - 1] += c * voltage (b);
            if (ub && ! ua) railRhs[(size_t) b - 1] += c * voltage (a);
        };
        for (auto& e : linear)
        {
            if (e.isCap)
            {
                if (! dcMode)
                    stamp (e.a, e.b, 2.0 * e.value * fs);
            }
            else
            {
                stamp (e.a, e.b, 1.0 / e.value);
            }
        }
        if (inNode > 0)
            stamp (inNode, ground, 1.0 / inR);
        for (int i = 0; i < numNodes; ++i)
            g[(size_t) i][(size_t) i] += 1e-12; // gmin keeps floating nodes solvable

        // Minv = inverse of the linear-linear block (Gauss-Jordan)
        Mat<MaxNodes, 2 * MaxNodes> aug {};
        for (int i = 0; i < nL; ++i)
        {
            for (int j = 0; j < nL; ++j)
                aug[(size_t) i][(size_t) j] = g[(size_t) linNodes[(size_t) i]][(size_t) linNodes[(size_t) j]];
            aug[(size_t) i][(size_t) (nL + i)] = 1.0;
        }
        for (int c = 0; c < nL; ++c)
        {
            int p = c;
            for (int r = c + 1; r < nL; ++r)
                if (std::abs (aug[(size_t) r][(size_t) c]) > std::abs (aug[(size_t) p][(size_t) c])) p = r;
            std::swap (aug[(size_t) p], aug[(size_t) c]);
            const auto d = 1.0 / aug[(size_t) c][(size_t) c];
            for (int k = 0; k < 2 * nL; ++k) aug[(size_t) c][(size_t) k] *= d;
            for (int r = 0; r < nL; ++r)
                if (r != c)
                {
                    const auto f = aug[(size_t) r][(size_t) c];
                    if (f != 0.0)
                        for (int k = 0; k < 2 * nL; ++k) aug[(size_t) r][(size_t) k] -= f * aug[(size_t) c][(size_t) k];
                }
        }
        for (int i = 0; i < nL; ++i)
            for (int j = 0; j < nL; ++j)
                minv[(size_t) i][(size_t) j] = aug[(size_t) i][(size_t) (nL + j)];

        // A_LN (linear rows, nonlinear columns) and P = A_NL * Minv
        for (int i = 0; i < nL; ++i)
            for (int j = 0; j < nN; ++j)
                aLN[(size_t) i][(size_t) j] = g[(size_t) linNodes[(size_t) i]][(size_t) nlNodes[(size_t) j]];
        for (int i = 0; i < nN; ++i)
            for (int j = 0; j < nL; ++j)
            {
                double s = 0.0;
                for (int k = 0; k < nL; ++k)
                    s += g[(size_t) nlNodes[(size_t) i]][(size_t) linNodes[(size_t) k]] * minv[(size_t) k][(size_t) j];
                pNL[(size_t) i][(size_t) j] = s;
            }
        // S = A_NN - P * A_LN
        for (int i = 0; i < nN; ++i)
            for (int j = 0; j < nN; ++j)
            {
                double s = g[(size_t) nlNodes[(size_t) i]][(size_t) nlNodes[(size_t) j]];
                for (int k = 0; k < nL; ++k)
                    s -= pNL[(size_t) i][(size_t) k] * aLN[(size_t) k][(size_t) j];
                schur[(size_t) i][(size_t) j] = s;
            }
    }

    void newton (double vin, int maxIterations, double tolerance) noexcept
    {
        if (linearDirty || partitionDirty)
            buildLinear();

        // full right-hand side, then condensed onto the nonlinear nodes
        std::array<double, MaxNodes> rhs = railRhs;
        if (inNode > 0)
            rhs[(size_t) inNode - 1] += vin / inR;
        if (! dcMode)
            for (auto& e : linear)
                if (e.isCap)
                {
                    if (isUnknown (e.a)) rhs[(size_t) e.a - 1] += e.J;
                    if (isUnknown (e.b)) rhs[(size_t) e.b - 1] -= e.J;
                }
        std::array<double, MaxNodes> rhsN {};
        for (int i = 0; i < nN; ++i)
        {
            double s = rhs[(size_t) nlNodes[(size_t) i]];
            for (int k = 0; k < nL; ++k)
                s -= pNL[(size_t) i][(size_t) k] * rhs[(size_t) linNodes[(size_t) k]];
            rhsN[(size_t) i] = s;
        }

        const auto n = (size_t) nN;
        for (iterations = 1; iterations <= maxIterations; ++iterations)
        {
            Mat<MaxNodes, MaxNodes + 1> m {};
            for (size_t i = 0; i < n; ++i)
            {
                for (size_t j = 0; j < n; ++j)
                    m[i][j] = schur[i][j];
                m[i][n] = rhsN[i];
            }

            // device currents I_k (leaving the node into the device) and their Jacobian
            auto addCurrent = [&] (int node, double current, const int* nodes, const double* d, int count)
            {
                if (! isUnknown (node)) return;
                auto& row = m[(size_t) reducedIndex[(size_t) node - 1]];
                double linearPart = 0.0;
                for (int j = 0; j < count; ++j)
                    if (isUnknown (nodes[j]))
                    {
                        row[(size_t) reducedIndex[(size_t) nodes[j] - 1]] += d[j];
                        linearPart += d[j] * voltage (nodes[j]);
                    }
                row[n] -= current - linearPart;
            };

            for (auto& dd : diodes)
            {
                double de = 0.0;
                const auto vd = voltage (dd.a) - voltage (dd.k);
                const auto ex = limitedExp (vd / dd.nvt, de);
                const auto i = dd.is * (ex - 1.0);
                const auto gd = dd.is * de / dd.nvt + 1e-12;
                const int nodes[2] = { dd.a, dd.k };
                const double dA[2] = { gd, -gd };
                const double dK[2] = { -gd, gd };
                addCurrent (dd.a, i, nodes, dA, 2);
                addCurrent (dd.k, -i, nodes, dK, 2);
            }

            for (auto& q : npns)
            {
                double dfe = 0.0, dre = 0.0;
                const auto vb = voltage (q.b), vc = voltage (q.c), ve = voltage (q.e);
                const auto ef = limitedExp ((vb - ve) / thermalVoltage, dfe);
                const auto er = limitedExp ((vb - vc) / thermalVoltage, dre);
                const auto iF = q.is * (ef - 1.0), iR = q.is * (er - 1.0);
                const auto gF = q.is * dfe / thermalVoltage + 1e-12, gR = q.is * dre / thermalVoltage + 1e-12;

                const auto ic = iF - iR * (1.0 + 1.0 / q.br);
                const auto ib = iF / q.bf + iR / q.br;
                // derivatives with respect to Vbe and Vbc
                const auto dIcBe = gF, dIcBc = -gR * (1.0 + 1.0 / q.br);
                const auto dIbBe = gF / q.bf, dIbBc = gR / q.br;
                const auto dIeBe = -(dIcBe + dIbBe), dIeBc = -(dIcBc + dIbBc);

                const int nodes[3] = { q.b, q.c, q.e };
                // d/dvb = dBe + dBc, d/dvc = -dBc, d/dve = -dBe
                const double dC[3] = { dIcBe + dIcBc, -dIcBc, -dIcBe };
                const double dB[3] = { dIbBe + dIbBc, -dIbBc, -dIbBe };
                const double dE[3] = { dIeBe + dIeBc, -dIeBc, -dIeBe };
                addCurrent (q.c, ic, nodes, dC, 3);
                addCurrent (q.b, ib, nodes, dB, 3);
                addCurrent (q.e, -(ic + ib), nodes, dE, 3);
            }

            // Gaussian elimination with partial pivoting on the condensed system
            for (size_t c = 0; c < n; ++c)
            {
                size_t p = c;
                for (size_t r = c + 1; r < n; ++r)
                    if (std::abs (m[r][c]) > std::abs (m[p][c])) p = r;
                if (p != c) std::swap (m[p], m[c]);
                const auto inv = 1.0 / m[c][c];
                for (size_t r = c + 1; r < n; ++r)
                {
                    const auto f = m[r][c] * inv;
                    if (f != 0.0)
                        for (size_t k = c; k <= n; ++k)
                            m[r][k] -= f * m[c][k];
                }
            }
            std::array<double, MaxNodes> x {};
            for (size_t i = n; i-- > 0;)
            {
                auto s = m[i][n];
                for (size_t k = i + 1; k < n; ++k)
                    s -= m[i][k] * x[k];
                x[i] = s / m[i][i];
            }

            // damped update: junction voltages may not jump more than a little per step
            double maxStep = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                auto& vi = v[(size_t) nlNodes[i]];
                const auto dv = std::clamp (x[i] - vi, -0.6, 0.6);
                vi += dv;
                maxStep = std::max (maxStep, std::abs (dv));
            }
            if (maxStep < tolerance)
                break;
        }

        // recover the linear nodes: x_L = Minv (rhs_L - A_LN x_N)
        std::array<double, MaxNodes> rL {};
        for (int k = 0; k < nL; ++k)
        {
            double r = rhs[(size_t) linNodes[(size_t) k]];
            for (int j = 0; j < nN; ++j)
                r -= aLN[(size_t) k][(size_t) j] * v[(size_t) nlNodes[(size_t) j]];
            rL[(size_t) k] = r;
        }
        for (int i = 0; i < nL; ++i)
        {
            double s = 0.0;
            for (int k = 0; k < nL; ++k)
                s += minv[(size_t) i][(size_t) k] * rL[(size_t) k];
            v[(size_t) linNodes[(size_t) i]] = s;
        }
    }

    int numNodes = 0, inNode = 0, iterations = 0;
    double inR = 1.0, fs = 48000.0;
    bool linearDirty = true, partitionDirty = true, dcMode = false;
    std::vector<double> rails;
    std::vector<Linear> linear;
    std::vector<Diode> diodes;
    std::vector<Npn> npns;

    int nN = 0, nL = 0;
    std::array<int, MaxNodes> nlNodes {}, linNodes {}, reducedIndex {};
    Mat<MaxNodes, MaxNodes> minv {}, aLN {}, pNL {}, schur {};
    std::array<double, MaxNodes> railRhs {};
    std::array<double, MaxNodes> v {};
    std::array<double, MaxNodes> previous {};
};
} // namespace pe::ck
