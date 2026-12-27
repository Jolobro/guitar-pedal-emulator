#pragma once

// A small SPICE-like solver for whole pedal circuits: resistors, capacitors, voltage
// sources, inductors, op-amps, diodes, LEDs, bipolar transistors and JFETs, simulated sample by sample.
//
// Method: modified nodal analysis with trapezoidal capacitors. The linear part is
// inverted once (again whenever a pot moves), so each sample only solves the small
// nonlinear system of the semiconductor junctions with Newton's method (the "DK" /
// nodal K-method). Plain C++ with no JUCE.
//
// Speed: the matrices used every sample are stored by columns, so their inner loops run over
// independent elements and the compiler can do several at once. Each sample starts from where the last
// three point, solves only for the parts that are conducting (a cut-off junction or an op-amp clear of its
// rails has no slope), and stops as soon as a step is too small to bend any device's curve.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace pe::cs
{
constexpr double thermalVoltage = 0.025852;

/** Ebers-Moll parameters for one transistor. */
struct BjtModel
{
    double is = 1e-14; // saturation current (A)
    double bf = 200.0; // forward current gain
    double br = 2.0;   // reverse current gain
    double n = 1.0;    // emission coefficient (2 approximates a Darlington)
};

namespace models
{
inline BjtModel n2n3904() { return { 6.7e-15, 290.0, 0.74, 1.0 }; }
inline BjtModel p2n3906() { return { 1.4e-15, 175.0, 4.98, 1.0 }; }
inline BjtModel mpsa13() { return { 2.0e-14, 8000.0, 2.0, 2.0 }; }   // NPN Darlington
inline BjtModel bc557() { return { 2.0e-14, 150.0, 3.0, 1.0 }; }    // small-signal silicon PNP
inline BjtModel oc75() { return { 2.5e-7, 90.0, 2.0, 1.15 }; }      // germanium PNP
inline BjtModel mpsa18() { return { 3.4e-14, 1000.0, 4.0, 1.0 }; }   // high-gain, low-noise NPN
inline BjtModel n2n2222a() { return { 1.43e-14, 256.0, 6.1, 1.0 }; }
inline BjtModel p2n2907a() { return { 6.5e-16, 232.0, 3.56, 1.0 }; }
inline BjtModel n2sc2240gr() { return { 1.0e-14, 300.0, 4.0, 1.0 }; } // low-noise NPN, hFE grade GR (200-400)
inline BjtModel p2sa970gr() { return { 1.0e-14, 300.0, 4.0, 1.0 }; }  // its PNP complement
inline BjtModel n2n5089() { return { 5.9e-15, 1000.0, 2.0, 1.0 }; }    // high-gain NPN (hFE 400-1200)
} // namespace models

/** Square-law (Shichman-Hodges) parameters for one JFET. */
struct JfetModel
{
    double beta = 1e-3; // A/V^2: Idss = beta * vto^2
    double vto = -1.0;  // pinch-off voltage (negative for N-channel)
};

/** Koren triode parameters; the defaults are a 12AX7 / ECC83. Grid current = grid * v^1.5 for v above zero. */
struct TriodeParams
{
    double mu = 100.0, ex = 1.4, kg1 = 1060.0, kp = 600.0, kvb = 300.0, grid = 4e-4;
};

namespace models
{
inline JfetModel k2sk209gr() { return { 4.0e-3 / (0.6 * 0.6), -0.6 }; } // 2SK209-GR / 2SK184-GR: Idss ~4 mA
inline JfetModel n2n5457() { return { 1.125e-3, -1.372 }; } // 2N5457, the common SPICE model: Idss ~2.1 mA
} // namespace models

class Circuit
{
public:
    static constexpr int gnd = 0;

    //==========================================================================
    // Building (not real-time safe)

    int node() { return ++numNodes; }

    int resistor (int a, int b, double ohms)
    {
        linears.push_back ({ Linear::resistor, a, b, 0, 0, std::max (1e-6, ohms), 0.0 });
        dirty = true;
        return (int) linears.size() - 1;
    }

    int capacitor (int a, int b, double farads)
    {
        linears.push_back ({ Linear::capacitor, a, b, 0, 0, farads, 0.0 });
        dirty = true;
        return (int) linears.size() - 1;
    }

    /** Ideal inductor (trapezoidal, like the capacitors). Put its winding resistance in series yourself. */
    int inductor (int a, int b, double henries)
    {
        linears.push_back ({ Linear::inductor, a, b, 0, 0, henries, 0.0 });
        dirty = true;
        return (int) linears.size() - 1;
    }

    /** Ideal voltage source from neg to pos. Returns an id for setSource(). */
    int voltageSource (int pos, int neg = gnd, double volts = 0.0)
    {
        sources.push_back ({ pos, neg, volts, numSourceVars++ });
        dirty = true;
        return (int) sources.size() - 1;
    }

    /** Linear voltage-controlled voltage source: v(out) - v(outNeg) = gain * (v(inP) - v(inN)). */
    void vcvs (int out, int outNeg, int inP, int inN, double gain)
    {
        controlled.push_back ({ out, outNeg, inP, inN, gain, numSourceVars++ });
        dirty = true;
    }

    /** Diode from anode a to cathode k (Shockley). */
    void diode (int a, int k, double is, double n)
    {
        Device d { Device::diode };
        d.is = is; d.n = n;
        d.ctrl = addPort (ctrlPorts, a, k);
        d.out = addPort (outPorts, a, k);
        devices.push_back (d);
    }

    /** Two identical diodes back to back between a and b (a symmetric clipper). */
    void diodePair (int a, int b, double is, double n)
    {
        Device d { Device::diodePair };
        d.is = is; d.n = n;
        d.ctrl = addPort (ctrlPorts, a, b);
        d.out = addPort (outPorts, a, b);
        devices.push_back (d);
    }

    /** Bipolar transistor. Collector, base, emitter. */
    void bjt (int c, int b, int e, bool pnp, const BjtModel& model)
    {
        Device d { Device::bjt };
        d.is = model.is; d.bf = model.bf; d.br = model.br; d.n = model.n;
        // NPN ports: (b,e) and (b,c). PNP: (e,b) and (c,b), same equations mirrored.
        d.ctrl = pnp ? addPort (ctrlPorts, e, b) : addPort (ctrlPorts, b, e);
        pnp ? addPort (ctrlPorts, c, b) : addPort (ctrlPorts, b, c);
        d.out = pnp ? addPort (outPorts, e, b) : addPort (outPorts, b, e);
        pnp ? addPort (outPorts, c, b) : addPort (outPorts, b, c);
        devices.push_back (d);
    }

    /** N- or P-channel JFET. Drain, gate, source. Square law, symmetric in drain and source
        (so it works in the triode region and reversed); the gate junction is not modelled,
        add diodes where a gate can be forward biased. */
    void jfet (int dr, int g, int s, bool pChannel, const JfetModel& model)
    {
        Device d { Device::jfet };
        d.bf = model.beta; d.lo = model.vto; d.knee = 0.02;
        // N ports: (g,s), (g,d); channel current from d to s. P: everything mirrored.
        d.ctrl = pChannel ? addPort (ctrlPorts, s, g) : addPort (ctrlPorts, g, s);
        pChannel ? addPort (ctrlPorts, dr, g) : addPort (ctrlPorts, g, dr);
        d.out = pChannel ? addPort (outPorts, s, dr) : addPort (outPorts, dr, s);
        devices.push_back (d);
    }

    /** A JFET that always stays in saturation (followers, differential pairs, gain stages with a
        large drain voltage): only its gate-source voltage is solved, which is cheaper. */
    void jfetActive (int dr, int g, int s, bool pChannel, const JfetModel& model)
    {
        Device d { Device::jfetActive };
        d.bf = model.beta; d.lo = model.vto; d.knee = 0.02;
        d.ctrl = pChannel ? addPort (ctrlPorts, s, g) : addPort (ctrlPorts, g, s);
        d.out = pChannel ? addPort (outPorts, s, dr) : addPort (outPorts, dr, s);
        devices.push_back (d);
    }

    /** An enhancement MOSFET with its gate tied to its drain, used as a clipping diode. From a (drain and
        gate) to k (source and body) the channel opens above vth, rounding into a square law: a far wider
        knee than a junction's. From k to a its body diode conducts. Two in series, back to back (sources
        joined), make a symmetric clipper that goes through one channel and one body diode either way. */
    void mosDiode (int a, int k, double vth, double beta, double bodyIs = 1e-13, double bodyN = 1.03)
    {
        Device d { Device::mosDiode };
        d.lo = vth; d.bf = beta; d.knee = 0.08; d.is = bodyIs; d.n = bodyN;
        d.ctrl = addPort (ctrlPorts, a, k);
        d.out = addPort (outPorts, a, k);
        devices.push_back (d);
    }

    /** Vacuum triode (Koren's model, with grid current). Plate, grid, cathode. */
    void triode (int plate, int grid, int cathode, const TriodeParams& model)
    {
        Device d { Device::triode };
        d.tube = model;
        d.ctrl = addPort (ctrlPorts, grid, cathode);
        addPort (ctrlPorts, plate, cathode);
        d.out = addPort (outPorts, grid, cathode);
        addPort (outPorts, plate, cathode);
        devices.push_back (d);
    }

    /** A transistor that never saturates (followers, buffers): only its base-emitter junction
        is solved, which is cheaper. Collector current = bf * base current. */
    void bjtActive (int c, int b, int e, bool pnp, const BjtModel& model)
    {
        Device d { Device::bjtActive };
        d.is = model.is; d.bf = model.bf; d.br = model.br; d.n = model.n;
        d.ctrl = pnp ? addPort (ctrlPorts, e, b) : addPort (ctrlPorts, b, e);
        d.out = pnp ? addPort (outPorts, e, b) : addPort (outPorts, b, e);
        pnp ? addPort (outPorts, e, c) : addPort (outPorts, c, e);
        devices.push_back (d);
    }

    /** Soft limit: node a is held between lo and hi (an op-amp's output swing). */
    void clamp (int a, double lo, double hi, double ohms = 1.0, double knee = 0.08)
    {
        Device d { Device::clamp };
        d.lo = lo; d.hi = hi; d.r = ohms; d.knee = knee;
        d.ctrl = addPort (ctrlPorts, a, gnd);
        d.out = addPort (outPorts, a, gnd);
        devices.push_back (d);
    }

    /** Op-amp with enough bandwidth to treat as ideal, whose output swings between lo and hi.
        The 2e5 gain stage drives an internal node through 1 Mohm, and that node is held to lo..hi
        by a very stiff clamp (0.01 ohm), then buffered out through 50 ohm. (A clamp on the output
        of the bare VCVS doesn't hold under negative feedback: the loop just drives harder.) Past the
        rail it gives way by only gain * rClamp / rDrive = 2 mV per volt across the inputs; one
        nonlinear port, as cheap as before. */
    void opAmp (int plus, int minus, int out, double lo, double hi)
    {
        const auto drive = node(), inner = node(), buffered = node();
        vcvs (drive, gnd, plus, minus, 2.0e5);
        resistor (drive, inner, 1.0e6);
        clamp (inner, lo, hi, 0.01, 0.02);
        vcvs (buffered, gnd, inner, gnd, 1.0);
        resistor (buffered, out, 50.0);
    }

    /** Op-amp with a dominant pole (gain-bandwidth product in Hz) and a slew-rate limit (V/s),
        for slow parts like the LM308 where the band-limiting is part of the sound.
        Returns the integrating node (same voltage as out), for circuits that reach inside the chip. */
    int slowOpAmp (int plus, int minus, int out, double lo, double hi, double gbwHz, double slewVPerSec)
    {
        constexpr double cc = 30e-12, openLoop = 2.0e5;
        const auto gm = 2.0 * 3.14159265358979 * gbwHz * cc;
        const auto inner = node();
        Device d { Device::transconductor };
        d.gm = gm; d.iMax = slewVPerSec * cc;
        d.ctrl = addPort (ctrlPorts, plus, minus);
        d.out = addPort (outPorts, gnd, inner); // current flows from ground into the integrating node
        devices.push_back (d);
        capacitor (inner, gnd, cc);
        resistor (inner, gnd, openLoop / gm);
        clamp (inner, lo, hi, 1.0e3, 0.05);
        vcvs (out, gnd, inner, gnd, 1.0);
        return inner;
    }

    /** Changing one resistor (a pot, a photocell) is applied as a rank-one update of the
        inverted network, far cheaper than inverting it again. */
    void setResistance (int id, double ohms) noexcept
    {
        auto& e = linears[(size_t) id];
        ohms = std::max (1e-6, ohms);
        if (std::abs (e.value - ohms) <= 1e-9 * ohms)
            return;
        const auto dg = 1.0 / ohms - 1.0 / e.value;
        e.value = ohms;
        if (! dirty && numPending < (int) pending.size())
            pending[(size_t) numPending++] = { e.a, e.b, dg };
        else
            dirty = true;
    }

    void setCapacitance (int id, double farads) noexcept
    {
        auto& e = linears[(size_t) id];
        if (std::abs (e.value - farads) > 1e-6 * farads) { e.value = farads; dirty = true; }
    }

    void setSource (int id, double volts) noexcept { sources[(size_t) id].value = volts; }

    /** Allocates, inverts the network and finds the DC operating point. */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dim = numNodes + numSourceVars;
        q = (int) ctrlPorts.size();
        p = (int) outPorts.size();
        S.assign ((size_t) (dim * dim), 0.0);
        SN.assign ((size_t) (dim * p), 0.0);
        K.assign ((size_t) (q * p), 0.0);
        x.assign ((size_t) dim, 0.0);
        x0.assign ((size_t) dim, 0.0);
        rhs.assign ((size_t) dim, 0.0);
        vCtrl.assign ((size_t) q, 0.0);
        vPrevious.assign ((size_t) q, 0.0);
        vBefore.assign ((size_t) q, 0.0);
        moveBefore.assign ((size_t) q, 0.0);
        vGuess.assign ((size_t) q, 0.0);
        vBest.assign ((size_t) q, 0.0);
        iOut.assign ((size_t) p, 0.0);
        jac.assign ((size_t) (2 * q), 0.0);
        work.assign ((size_t) (dim * 2 * dim), 0.0);
        rhs.assign ((size_t) dim, 0.0);
        su.assign ((size_t) dim, 0.0);
        us.assign ((size_t) dim, 0.0);
        newton.assign ((size_t) (q * (q + 1)), 0.0);
        slopes.assign ((size_t) (q * q), 0.0);
        moved.assign ((size_t) q, 0.0);
        active.assign ((size_t) q, 0);
        indexPorts();
        capIndex.clear();
        for (size_t i = 0; i < linears.size(); ++i)
            if (linears[i].kind != Linear::resistor) // capacitors and inductors: the parts with a history
                capIndex.push_back ((int) i);
        const auto nc = (int) capIndex.size(), pp = std::max (1, p);
        m = nc + (int) sources.size();
        inputs.assign ((size_t) m, 0.0);
        capG.assign ((size_t) nc, 0.0);
        const auto reads = nc + (int) probeNodes.size();
        fromInputs.assign ((size_t) ((q + reads) * m), 0.0);
        fromDevices.assign ((size_t) (reads * pp), 0.0);
        results.assign ((size_t) (q + reads), 0.0);
        probeValues.assign (probeNodes.size(), 0.0);
        reset();
    }

    /** The leak to ground on every node while solving the DC operating point (default 1e-9 S,
        which helps the Newton solve start). Audio runs with 1e-12 S, so a node biased through a
        large resistor (1M) settles a few mV away from its DC solution after reset: a thump when
        the gain after it is high. Such a circuit can set this to 1e-12 S. Call before prepare(). */
    void setDcLeak (double siemens) noexcept { dcGmin = siemens; }

    /** Back to the DC operating point with the input at 0 V. */
    void reset()
    {
        solveDc();
    }

    /** Registers a node whose voltage is read every sample with probe(). Call before prepare(). */
    int addProbe (int n)
    {
        probeNodes.push_back (n);
        return (int) probeNodes.size() - 1;
    }

    /** One sample: set the sources first, then read voltages with probe(). */
    void process() noexcept
    {
        if (dirty)
            rebuild (false);
        else if (numPending > 0)
            applyPending();

        // inputs of the reduced model: capacitor history currents (kept there between samples), then
        // the source values
        const auto nc = (int) capIndex.size(), numProbes = (int) probeNodes.size();
        for (size_t k = 0; k < sources.size(); ++k)
            inputs[(size_t) nc + k] = sources[k].value;

        // everything linear in them at once: the control ports' open-circuit voltages, then the
        // capacitor and probe voltages before the devices' currents are added
        std::fill (results.begin(), results.end(), 0.0);
        addProduct (results.data(), fromInputs.data(), inputs.data(), q + nc + numProbes, m);

        if (q > 0)
        {
            // Start from where the last three samples point: oversampled, the junction voltages move smoothly.
            // Where that guess was worse than none last time (a transistor snapping over), stay put instead.
            bool settled = false;
            if (fs >= guessingRate)
            {
                for (size_t r = 0; r < (size_t) q; ++r)
                {
                    const auto now = vPrevious[r], move = now - vBefore[r];
                    const bool smooth = std::abs (now - vGuess[r]) <= std::abs (move);
                    const auto ahead = std::clamp (2.0 * move - moveBefore[r], -predictLimit, predictLimit);
                    vGuess[r] = now + ahead;
                    vCtrl[r] = smooth ? vGuess[r] : now;
                    vBefore[r] = now;
                    moveBefore[r] = move;
                }
                settled = newtonSolve (results.data(), 5);
            }
            // A circuit that can rest in two states must stay with the one it was in: unless the guess was
            // plainly right, search from last sample's answer.
            if (! settled)
            {
                std::copy (vPrevious.begin(), vPrevious.end(), vCtrl.begin());
                settled = newtonSolve (results.data(), 25);
            }
            if (! settled)
            {
                // a hard step (a transistor snapping on or off): start again from last sample's answer, damped
                ++statFallbacks;
                std::copy (vPrevious.begin(), vPrevious.end(), vCtrl.begin());
                if (! newtonSolve (results.data(), 60, true))
                {
                    // no exact answer: use the closest point the search found (where it happened to
                    // stop can be wildly off, and comes out as a spike)
                    ++statFailures;
                    std::copy (vBest.begin(), vBest.end(), vCtrl.begin());
                    evaluateDevices();
                }
            }
            std::copy (vCtrl.begin(), vCtrl.end(), vPrevious.begin());
            addProduct (results.data() + q, fromDevices.data(), iOut.data(), nc + numProbes, p);
        }

        const auto* across = results.data() + q; // the capacitors' voltages, then the probes
        for (size_t c = 0; c < (size_t) nc; ++c)
        {
            const auto next = 2.0 * capG[c] * across[c] - inputs[c];
            inputs[c] = linears[(size_t) capIndex[c]].kind == Linear::inductor ? -next : next;
        }
        for (size_t pr = 0; pr < (size_t) numProbes; ++pr)
            probeValues[pr] = across[(size_t) nc + pr];
    }

    double probe (int index) const noexcept { return probeValues[(size_t) index]; }

    /** Any node's voltage at the DC operating point (valid after prepare/reset, not per sample). */
    double v (int n) const noexcept { return n == gnd ? 0.0 : x[(size_t) n - 1]; }

    /** Diagnostics: Newton iterations and solves so far. */
    long long statIterations = 0, statSolves = 0, statFallbacks = 0, statFailures = 0;

private:
    struct Linear
    {
        enum Kind { resistor, capacitor, inductor } kind;
        int a, b, unused1, unused2;
        double value, hist;
    };
    static constexpr double inductorDcSiemens = 1e3; // a short circuit at DC
    /** The conductance that stands for a capacitor or an inductor within one sample. */
    double companion (const Linear& e) const noexcept
    {
        return e.kind == Linear::inductor ? 1.0 / (2.0 * e.value * fs) : 2.0 * e.value * fs;
    }
    struct Source { int pos, neg; double value; int var; };
    struct Controlled { int out, outNeg, inP, inN; double gain; int var; };
    struct Port { int a, b; };
    struct Device
    {
        enum Kind { diode, diodePair, bjt, bjtActive, clamp, transconductor, jfet, jfetActive, triode, mosDiode } kind;
        int ctrl = 0, out = 0;
        double is = 0, n = 1, bf = 100, br = 1, lo = 0, hi = 0, r = 1, knee = 0.05, gm = 0, iMax = 0;
        TriodeParams tube {};
    };

    static int addPort (std::vector<Port>& ports, int a, int b)
    {
        ports.push_back ({ a, b });
        return (int) ports.size() - 1;
    }

    /** e^u with a linear continuation above e^60 (keeps Newton finite on wild first guesses), and
        exactly nothing below e^-40, where a junction is cut off; also returns the slope. */
    static double expLimited (double u, double& slope) noexcept
    {
        if (u < -40.0)
        {
            slope = 0.0;
            return 0.0;
        }
        if (u < 60.0)
        {
            const auto e = std::exp (u);
            slope = e;
            return e;
        }
        static const double e60 = std::exp (60.0);
        slope = e60;
        return e60 * (1.0 + u - 60.0);
    }

    /** ln (1 + e^u) and its slope e^u / (1 + e^u) from one exponential. Far below zero both are nothing
        (an op-amp nowhere near its rail) and far above it's a straight line, so those cost nothing. */
    static void softplus (double u, double& value, double& slope) noexcept
    {
        if (u < -40.0)
        {
            value = slope = 0.0;
            return;
        }
        if (u > 40.0)
        {
            value = u;
            slope = 1.0;
            return;
        }
        const auto e = std::exp (u);
        value = std::log1p (e);
        slope = e / (1.0 + e);
    }

    /** y += M x, with M stored by columns (height apart). Rows go in blocks whose sums stay in registers. */
    template <int Rows>
    static void addRows (double* __restrict y, const double* __restrict M, const double* __restrict xs, int height, int cols) noexcept
    {
        double sum[Rows];
        for (int r = 0; r < Rows; ++r) sum[r] = y[r];
        for (int c = 0; c < cols; ++c)
        {
            const auto xc = xs[c];
            const auto* __restrict column = M + c * height;
            for (int r = 0; r < Rows; ++r) sum[r] += column[r] * xc;
        }
        for (int r = 0; r < Rows; ++r) y[r] = sum[r];
    }

    static void addProduct (double* y, const double* M, const double* xs, int rows, int cols) noexcept
    {
        int r = 0;
        for (; rows - r >= 12; r += 12) addRows<12> (y + r, M + r, xs, rows, cols);
        if (rows - r >= 8) { addRows<8> (y + r, M + r, xs, rows, cols); r += 8; }
        if (rows - r >= 4) { addRows<4> (y + r, M + r, xs, rows, cols); r += 4; }
        switch (rows - r)
        {
            case 3: addRows<3> (y + r, M + r, xs, rows, cols); break;
            case 2: addRows<2> (y + r, M + r, xs, rows, cols); break;
            case 1: addRows<1> (y + r, M + r, xs, rows, cols); break;
            default: break;
        }
    }

    /** The slope of a junction with its tiny leak, or exactly nothing when it's cut off (which takes
        its control port out of the system Newton has to solve). */
    static double conducting (double slope) noexcept { return slope > 0.0 ? slope + 1e-12 : 0.0; }

    /** Device currents for the present control voltages, and their slopes: each control port drives
        its device's first output current and, on two-output devices, the second (jac[2c], jac[2c + 1]). */
    void evaluateDevices() noexcept
    {
        for (auto& d : devices)
        {
            const auto c = (size_t) d.ctrl, o = (size_t) d.out;
            auto J = [&] (size_t row, size_t col) -> double& { return jac[2 * col + (row - o)]; };
            switch (d.kind)
            {
                case Device::diode:
                {
                    const auto nvt = d.n * thermalVoltage;
                    const auto u = vCtrl[c] / nvt;
                    double sl = 0.0;
                    iOut[o] = d.is * (expLimited (u, sl) - 1.0) + 1e-12 * vCtrl[c];
                    J (o, c) = conducting (d.is * sl / nvt);
                    break;
                }
                case Device::diodePair:
                {
                    const auto nvt = d.n * thermalVoltage;
                    const auto u = vCtrl[c] / nvt;
                    double s1 = 0.0, s2 = 0.0;
                    iOut[o] = d.is * (expLimited (u, s1) - expLimited (-u, s2)) + 1e-12 * vCtrl[c];
                    J (o, c) = d.is * (s1 + s2) / nvt + 1e-12;
                    break;
                }
                case Device::bjt:
                {
                    const auto nvt = d.n * thermalVoltage;
                    const auto uf = vCtrl[c] / nvt, ur = vCtrl[c + 1] / nvt;
                    double sf = 0.0, sr = 0.0;
                    const auto ef = expLimited (uf, sf) - 1.0, er = expLimited (ur, sr) - 1.0;
                    const auto gf = sf / nvt, gr = sr / nvt;
                    const auto af = 1.0 + 1.0 / d.bf, ar = 1.0 + 1.0 / d.br;
                    iOut[o] = d.is * (af * ef - er) + 1e-12 * vCtrl[c];         // emitter current
                    iOut[o + 1] = d.is * (ar * er - ef) + 1e-12 * vCtrl[c + 1]; // minus collector current
                    J (o, c) = conducting (d.is * af * gf);
                    J (o, c + 1) = -d.is * gr;
                    J (o + 1, c) = -d.is * gf;
                    J (o + 1, c + 1) = conducting (d.is * ar * gr);
                    break;
                }
                case Device::bjtActive:
                {
                    const auto nvt = d.n * thermalVoltage;
                    double sl = 0.0;
                    const auto ef = expLimited (vCtrl[c] / nvt, sl) - 1.0;
                    iOut[o] = d.is / d.bf * ef + 1e-12 * vCtrl[c]; // base current
                    iOut[o + 1] = d.is * ef;                        // collector current
                    J (o, c) = conducting (d.is / d.bf * sl / nvt);
                    J (o + 1, c) = d.is * sl / nvt;
                    break;
                }
                case Device::clamp:
                {
                    const auto vv = vCtrl[c];
                    double up = 0.0, dn = 0.0, upSlope = 0.0, dnSlope = 0.0;
                    softplus ((vv - d.hi) / d.knee, up, upSlope);
                    softplus ((d.lo - vv) / d.knee, dn, dnSlope);
                    iOut[o] = d.knee * (up - dn) / d.r;
                    J (o, c) = (upSlope + dnSlope) / d.r;
                    break;
                }
                case Device::jfet:
                {
                    // I = beta (h(vgs - vto)^2 - h(vgd - vto)^2), h = smoothed max(0, .)
                    const auto k = d.knee, vto = std::abs (d.lo);
                    double ha = 0.0, hb = 0.0, aSlope = 0.0, bSlope = 0.0;
                    softplus ((vCtrl[c] + vto) / k, ha, aSlope);
                    softplus ((vCtrl[c + 1] + vto) / k, hb, bSlope);
                    ha *= k;
                    hb *= k;
                    constexpr double gds = 1e-9;
                    iOut[o] = d.bf * (ha * ha - hb * hb) + gds * (vCtrl[c] - vCtrl[c + 1]);
                    J (o, c) = 2.0 * d.bf * ha * aSlope + gds;
                    J (o, c + 1) = -2.0 * d.bf * hb * bSlope - gds;
                    break;
                }
                case Device::jfetActive:
                {
                    double ha = 0.0, slope = 0.0;
                    softplus ((vCtrl[c] + std::abs (d.lo)) / d.knee, ha, slope);
                    ha *= d.knee;
                    iOut[o] = d.bf * ha * ha + 1e-12 * vCtrl[c];
                    J (o, c) = conducting (2.0 * d.bf * ha * slope);
                    break;
                }
                case Device::mosDiode:
                {
                    double h = 0.0, slope = 0.0, body = 0.0;
                    softplus ((vCtrl[c] - d.lo) / d.knee, h, slope);
                    h *= d.knee;
                    const auto nvt = d.n * thermalVoltage;
                    const auto e = expLimited (-vCtrl[c] / nvt, body);
                    iOut[o] = d.bf * h * h - d.is * (e - 1.0) + 1e-12 * vCtrl[c];
                    J (o, c) = 2.0 * d.bf * h * slope + d.is * body / nvt + 1e-12;
                    break;
                }
                case Device::triode:
                {
                    const auto& t = d.tube;
                    const auto vg = vCtrl[c], vp = vCtrl[c + 1];
                    constexpr double knee = 0.1, leak = 1e-10;
                    double gv = 0.0, gSlope = 0.0;
                    softplus (vg / knee, gv, gSlope);
                    gv *= knee;
                    const auto root = std::sqrt (gv);
                    iOut[o] = t.grid * gv * root + leak * vg;
                    J (o, c) = 1.5 * t.grid * root * gSlope + leak;
                    J (o, c + 1) = 0.0;
                    iOut[o + 1] = leak * vp;
                    J (o + 1, c) = 0.0;
                    J (o + 1, c + 1) = leak;
                    if (vp > 0.0)
                    {
                        const auto s = std::sqrt (t.kvb + vp * vp), u = t.kp * (1.0 / t.mu + vg / s);
                        double sp = 0.0, sg = 0.0;
                        softplus (u, sp, sg);
                        const auto e = vp / t.kp * sp;
                        if (e > 1e-12)
                        {
                            const auto i = 2.0 / t.kg1 * std::pow (e, t.ex), slope = t.ex * i / e;
                            iOut[o + 1] += i;
                            J (o + 1, c) = slope * vp * sg / s;
                            J (o + 1, c + 1) += slope * (sp / t.kp - vp * vp * sg * vg / (s * s * s));
                        }
                    }
                    break;
                }
                case Device::transconductor:
                {
                    const auto u = d.gm * vCtrl[c] / d.iMax;
                    const auto t = std::tanh (u);
                    iOut[o] = d.iMax * t;
                    J (o, c) = d.gm * (1.0 - t * t);
                    break;
                }
            }
        }
    }

    /** Per control port: its Newton step limit and which output ports depend on it. */
    void indexPorts()
    {
        stepLimit.assign ((size_t) q, 2.0);
        stepKind.assign ((size_t) q, 0);
        portOuts.assign ((size_t) q, { 0, 0 });
        portOutCount.assign ((size_t) q, 0);
        for (auto& d : devices)
        {
            const int span = (d.kind == Device::bjt || d.kind == Device::jfet || d.kind == Device::triode) ? 2 : 1;
            const int outs = (d.kind == Device::bjt || d.kind == Device::bjtActive || d.kind == Device::triode) ? 2 : 1;
            const bool junction = d.kind != Device::clamp && d.kind != Device::transconductor && d.kind != Device::jfet
                                  && d.kind != Device::jfetActive && d.kind != Device::triode && d.kind != Device::mosDiode;
            for (int j = 0; j < span; ++j)
            {
                const auto c = (size_t) (d.ctrl + j);
                stepLimit[c] = junction ? 0.1 : ((d.kind == Device::jfet || d.kind == Device::jfetActive) ? 0.5 : 2.0);
                if (d.kind == Device::triode)
                    stepLimit[c] = j == 0 ? 5.0 : 150.0; // grid, plate
                stepKind[c] = ! junction ? 0 : (d.kind == Device::diodePair ? 2 : 1);
                if (d.kind == Device::mosDiode)
                {
                    stepKind[c] = 3;
                    stepLimit[c] = 0.5;
                }
                portOutCount[c] = outs;
                portOuts[c] = { d.out, d.out + outs - 1 };
            }
        }
    }

    /** Full solution (used for the DC operating point): x = x0 + SN i, after Newton. */
    void solveNonlinear (int maxIter) noexcept
    {
        std::array<double, 32> p0 {};
        for (int r = 0; r < q; ++r)
        {
            const auto& port = ctrlPorts[(size_t) r];
            p0[(size_t) r] = (port.a > 0 ? x0[(size_t) port.a - 1] : 0.0) - (port.b > 0 ? x0[(size_t) port.b - 1] : 0.0);
        }
        newtonSolve (p0.data(), maxIter);
        for (int r = 0; r < dim; ++r)
        {
            double s = x0[(size_t) r];
            const auto* sr = &SN[(size_t) (r * p)];
            for (int c = 0; c < p; ++c)
                s += sr[c] * iOut[(size_t) c];
            x[(size_t) r] = s;
        }
    }

    /** Newton on the control voltages: v = p0 + K i(v). Leaves the device currents in iOut.
        With `damped`, each step is scaled down whenever the previous one didn't reduce the
        residual (and back up when it does): this breaks the cycles plain Newton can fall into
        when a transistor flips between on and off. */
    bool newtonSolve (const double* p0, int maxIter, bool damped = false) noexcept
    {
        ++statSolves;
        if (q == 0)
            return true;
        auto* const matrix = newton.data(); // by columns, for the conducting ports only
        auto* const step = matrix + q * q;  // the residual, then the step it calls for
        double alpha = 1.0, previousFmax = 1e300, bestFmax = 1e300, bestResidual = 1e300;
        int stalled = 0;
        for (int it = 0; it < maxIter; ++it)
        {
            evaluateDevices();
            ++statIterations;
            // residual F = p0 + K i - v
            for (int r = 0; r < q; ++r)
                step[r] = p0[r] - vCtrl[(size_t) r];
            addProduct (step, K.data(), iOut.data(), q, p);
            double fmax = 0.0;
            for (int r = 0; r < q; ++r)
                fmax = std::max (fmax, std::abs (step[r]));
            if (fmax < 1e-7)
                return true;

            // Solve (K J - I) dv = -F. A port whose device is cut off has no slope: its column is only
            // the -1 on the diagonal, so solve for the conducting ports and let the rest follow from them.
            int n = 0;
            for (int c = 0; c < q; ++c)
            {
                const auto j0 = jac[(size_t) (2 * c)], j1 = jac[(size_t) (2 * c + 1)];
                if (j0 == 0.0 && j1 == 0.0)
                    continue;
                const auto& outs = portOuts[(size_t) c];
                auto* __restrict column = slopes.data() + n * q;
                const auto* __restrict k0 = K.data() + outs[0] * q;
                if (portOutCount[(size_t) c] > 1)
                {
                    const auto* __restrict k1 = K.data() + outs[1] * q;
                    for (int r = 0; r < q; ++r)
                        column[r] = k0[r] * j0 + k1[r] * j1;
                }
                else
                    for (int r = 0; r < q; ++r)
                        column[r] = k0[r] * j0;
                active[(size_t) n++] = c;
            }
            for (int k = 0; k < n; ++k)
            {
                const auto* column = slopes.data() + k * q;
                auto* target = matrix + k * n;
                for (int r = 0; r < n; ++r)
                    target[r] = column[active[(size_t) r]];
                target[k] -= 1.0;
                moved[(size_t) k] = -step[active[(size_t) k]];
            }
            if (! solve (matrix, moved.data(), n))
                return false;
            addProduct (step, slopes.data(), moved.data(), q, n);
            for (int k = 0; k < n; ++k)
                step[active[(size_t) k]] = moved[(size_t) k];
            if (damped)
            {
                if (fmax < bestResidual)
                {
                    bestResidual = fmax;
                    std::copy (vCtrl.begin(), vCtrl.end(), vBest.begin());
                }
                if (fmax < bestFmax * 0.9)
                {
                    bestFmax = fmax;
                    stalled = 0;
                }
                else if (++stalled >= 6)
                    return false; // no progress: there's no answer near here (the circuit jumps between states inside one sample)
                alpha = fmax < previousFmax * 0.9 ? std::min (1.0, alpha * 1.5) : std::max (1.0 / 64.0, alpha * 0.5);
                previousFmax = fmax;
            }
            double biggest = 0.0;
            for (int r = 0; r < q; ++r)
            {
                step[r] = limitStep (r, alpha * step[r]);
                vCtrl[(size_t) r] += step[r];
                biggest = std::max (biggest, std::abs (step[r]));
            }
            if (biggest < settledStep && alpha >= 1.0)
            {
                // Settled. No device bends measurably over a step this small (the sharpest has a 20 mV knee),
                // so its currents follow the slopes just used: no need to evaluate them all again to see that.
                for (int c = 0; c < q; ++c)
                {
                    const auto& outs = portOuts[(size_t) c];
                    iOut[(size_t) outs[0]] += jac[(size_t) (2 * c)] * step[c];
                    if (portOutCount[(size_t) c] > 1)
                        iOut[(size_t) outs[1]] += jac[(size_t) (2 * c + 1)] * step[c];
                }
                return true;
            }
            if (biggest < 1e-8) // a damped search that has nowhere left to go
            {
                evaluateDevices();
                return true;
            }
            if (it == maxIter - 1)
                evaluateDevices();
        }
        return false;
    }

    /** Newton step limiting. A junction moves freely while it's off or turning off, but only
        in small steps once it's conducting (where the current grows exponentially), like
        SPICE's pnjlim. Other ports take bounded steps. */
    double limitStep (int r, double dv) const noexcept
    {
        const auto kind = stepKind[(size_t) r];
        if (kind == 0)
            return std::clamp (dv, -stepLimit[(size_t) r], stepLimit[(size_t) r]);
        if (kind == 3 && vCtrl[(size_t) r] + dv >= 0.0) // a MOSFET's channel; below zero, its body diode
            return std::min (dv, std::max (stepLimit[(size_t) r], -vCtrl[(size_t) r]));
        constexpr double knee = 0.4, small = 0.1, large = 3.0;
        const auto v = vCtrl[(size_t) r];
        // for a back-to-back pair, "forward" means away from zero in either direction
        const auto sign = (kind == 2 && v + dv < 0.0) || kind == 3 ? -1.0 : 1.0;
        const auto a = sign * v, da = sign * dv;
        double step = da;
        if (da > 0.0)
        {
            const auto free = std::max (0.0, knee - a);
            step = std::min (da, std::max (small, free));
        }
        else
            step = std::max (da, -large);
        return sign * step;
    }

    /** Gaussian elimination with partial pivoting: solves a x = b, with a stored by columns. The answer
        replaces b. N is the size when it's known in advance, which lets the compiler unroll the loops. */
    template <int N>
    static bool eliminate (double* __restrict a, double* __restrict b, int size) noexcept
    {
        const int n = N > 0 ? N : size;
        for (int c = 0; c < n; ++c)
        {
            auto* const pc = a + c * n;
            int piv = c;
            auto largest = std::abs (pc[c]);
            for (int r = c + 1; r < n; ++r)
                if (const auto here = std::abs (pc[r]); here > largest) { largest = here; piv = r; }
            if (largest < 1e-300)
                return false;
            if (piv != c)
            {
                for (int k = c; k < n; ++k) std::swap (a[k * n + c], a[k * n + piv]);
                std::swap (b[c], b[piv]);
            }
            const auto inverse = 1.0 / pc[c];
            for (int r = c + 1; r < n; ++r)
                pc[r] *= inverse;
            for (int k = c + 1; k < n; ++k)
            {
                auto* const column = a + k * n;
                const auto f = column[c];
                for (int r = c + 1; r < n; ++r) column[r] -= pc[r] * f;
            }
            const auto f = b[c];
            for (int r = c + 1; r < n; ++r) b[r] -= pc[r] * f;
            pc[c] = inverse;
        }
        for (int c = n - 1; c >= 0; --c)
        {
            const auto* const column = a + c * n;
            const auto f = b[c] *= column[c];
            for (int r = 0; r < c; ++r) b[r] -= column[r] * f;
        }
        return true;
    }

    static bool solve (double* a, double* b, int n) noexcept
    {
        switch (n)
        {
            case 0: return true;
            case 1: return eliminate<1> (a, b, n);
            case 2: return eliminate<2> (a, b, n);
            case 3: return eliminate<3> (a, b, n);
            case 4: return eliminate<4> (a, b, n);
            case 5: return eliminate<5> (a, b, n);
            case 6: return eliminate<6> (a, b, n);
            case 7: return eliminate<7> (a, b, n);
            case 8: return eliminate<8> (a, b, n);
            default: return eliminate<0> (a, b, n);
        }
    }

    void multiply (const std::vector<double>& mat, const std::vector<double>& in, std::vector<double>& out) const noexcept
    {
        for (int r = 0; r < dim; ++r)
        {
            double s = 0.0;
            const auto* row = &mat[(size_t) (r * dim)];
            for (int c = 0; c < dim; ++c)
                if (in[(size_t) c] != 0.0)
                    s += row[c] * in[(size_t) c];
            out[(size_t) r] = s;
        }
    }

    /** Builds and inverts the MNA matrix. dc: capacitors open. */
    void rebuild (bool dc) noexcept
    {
        dirty = false;
        const int n2 = 2 * dim;
        std::fill (work.begin(), work.end(), 0.0);
        auto M = [&] (int r, int c) -> double& { return work[(size_t) (r * n2 + c)]; };
        auto stamp = [&] (int a, int b, double g)
        {
            if (a > 0) M (a - 1, a - 1) += g;
            if (b > 0) M (b - 1, b - 1) += g;
            if (a > 0 && b > 0) { M (a - 1, b - 1) -= g; M (b - 1, a - 1) -= g; }
        };
        const auto gmin = dc ? dcGmin : 1e-12;
        for (int i = 0; i < numNodes; ++i)
            M (i, i) += gmin;
        for (auto& e : linears)
        {
            if (e.kind == Linear::resistor)
                stamp (e.a, e.b, 1.0 / e.value);
            else if (! dc)
                stamp (e.a, e.b, companion (e));
            else if (e.kind == Linear::inductor)
                stamp (e.a, e.b, inductorDcSiemens);
        }
        auto stampSource = [&] (int pos, int neg, int var)
        {
            const int k = numNodes + var;
            if (pos > 0) { M (pos - 1, k) += 1.0; M (k, pos - 1) += 1.0; }
            if (neg > 0) { M (neg - 1, k) -= 1.0; M (k, neg - 1) -= 1.0; }
        };
        for (auto& s : sources)
            stampSource (s.pos, s.neg, s.var);
        for (auto& c : controlled)
        {
            stampSource (c.out, c.outNeg, c.var);
            const int k = numNodes + c.var;
            if (c.inP > 0) M (k, c.inP - 1) -= c.gain;
            if (c.inN > 0) M (k, c.inN - 1) += c.gain;
        }
        for (int i = 0; i < dim; ++i)
            M (i, dim + i) = 1.0;

        for (int c = 0; c < dim; ++c) // Gauss-Jordan with partial pivoting
        {
            int piv = c;
            for (int r = c + 1; r < dim; ++r)
                if (std::abs (M (r, c)) > std::abs (M (piv, c))) piv = r;
            if (piv != c)
                for (int k = 0; k < n2; ++k) std::swap (M (c, k), M (piv, k));
            const auto d = M (c, c);
            if (std::abs (d) < 1e-300)
                continue;
            for (int k = 0; k < n2; ++k) M (c, k) /= d;
            for (int r = 0; r < dim; ++r)
                if (r != c)
                {
                    const auto f = M (r, c);
                    if (f != 0.0)
                        for (int k = c; k < n2; ++k) M (r, k) -= f * M (c, k);
                }
        }
        for (int r = 0; r < dim; ++r)
            for (int c = 0; c < dim; ++c)
                S[(size_t) (r * dim + c)] = M (r, dim + c);
        numPending = 0;
        updatesSinceRebuild = 0;
        derive (dc);
    }

    /** Sherman-Morrison: S' = S - (S u)(u' S) dg / (1 + dg u' S u), u = e_a - e_b. */
    void applyPending() noexcept
    {
        if (++updatesSinceRebuild > 4000) // refresh now and then so rounding can't build up
        {
            rebuild (false);
            return;
        }
        for (int k = 0; k < numPending; ++k)
        {
            const auto& pu = pending[(size_t) k];
            auto at = [&] (int r, int nodeIndex) { return nodeIndex > 0 ? S[(size_t) (r * dim + nodeIndex - 1)] : 0.0; };
            for (int r = 0; r < dim; ++r)
                su[(size_t) r] = at (r, pu.a) - at (r, pu.b);
            for (int c = 0; c < dim; ++c)
                us[(size_t) c] = (pu.a > 0 ? S[(size_t) ((pu.a - 1) * dim + c)] : 0.0) - (pu.b > 0 ? S[(size_t) ((pu.b - 1) * dim + c)] : 0.0);
            const auto uSu = (pu.a > 0 ? su[(size_t) pu.a - 1] : 0.0) - (pu.b > 0 ? su[(size_t) pu.b - 1] : 0.0);
            const auto denom = 1.0 + pu.dg * uSu;
            if (std::abs (denom) < 1e-12)
            {
                rebuild (false);
                return;
            }
            const auto f = pu.dg / denom;
            for (int r = 0; r < dim; ++r)
            {
                const auto a = su[(size_t) r] * f;
                if (std::abs (a) > 0.0)
                {
                    auto* row = &S[(size_t) (r * dim)];
                    for (int c = 0; c < dim; ++c)
                        row[c] -= a * us[(size_t) c];
                }
            }
        }
        numPending = 0;
        derive (false);
    }

    /** Everything that follows from S: port matrices and the reduced per-sample model. */
    void derive (bool dc) noexcept
    {
        // SN = S * Ni, where port (a,b) current leaves a and enters b
        auto col = [&] (int r, int nodeIndex) { return nodeIndex > 0 ? S[(size_t) (r * dim + nodeIndex - 1)] : 0.0; };
        for (int r = 0; r < dim; ++r)
            for (int k = 0; k < p; ++k)
                SN[(size_t) (r * p + k)] = col (r, outPorts[(size_t) k].b) - col (r, outPorts[(size_t) k].a);
        // K = Nv * SN
        for (int r = 0; r < q; ++r)
            for (int k = 0; k < p; ++k)
            {
                const auto& port = ctrlPorts[(size_t) r];
                const auto va = port.a > 0 ? SN[(size_t) ((port.a - 1) * p + k)] : 0.0;
                const auto vb = port.b > 0 ? SN[(size_t) ((port.b - 1) * p + k)] : 0.0;
                K[(size_t) (k * q + r)] = va - vb; // by columns
            }
        if (dc)
            return;

        // reduced model: everything per sample is a function of (capacitor histories, sources)
        auto sAt = [&] (int nodeIndex, int column) { return nodeIndex > 0 ? S[(size_t) ((nodeIndex - 1) * dim + column)] : 0.0; };
        auto colValue = [&] (int nodeIndex, int j) // node voltage per unit of input j
        {
            const auto nc = (int) capIndex.size();
            if (j < nc)
            {
                const auto& e = linears[(size_t) capIndex[(size_t) j]];
                return (e.a > 0 ? sAt (nodeIndex, e.a - 1) : 0.0) - (e.b > 0 ? sAt (nodeIndex, e.b - 1) : 0.0);
            }
            return sAt (nodeIndex, numNodes + sources[(size_t) (j - nc)].var);
        };
        auto snAt = [&] (int nodeIndex, int k) { return nodeIndex > 0 ? SN[(size_t) ((nodeIndex - 1) * p + k)] : 0.0; };
        const auto nc = (int) capIndex.size(), numProbes = (int) probeNodes.size(), rows = q + nc + numProbes, reads = nc + numProbes;
        for (int j = 0; j < m; ++j)
        {
            auto* column = &fromInputs[(size_t) (j * rows)];
            for (int r = 0; r < q; ++r)
                column[r] = colValue (ctrlPorts[(size_t) r].a, j) - colValue (ctrlPorts[(size_t) r].b, j);
            for (int c = 0; c < nc; ++c)
            {
                const auto& e = linears[(size_t) capIndex[(size_t) c]];
                column[q + c] = colValue (e.a, j) - colValue (e.b, j);
            }
            for (int pr = 0; pr < numProbes; ++pr)
                column[q + nc + pr] = colValue (probeNodes[(size_t) pr], j);
        }
        for (int c = 0; c < nc; ++c)
            capG[(size_t) c] = companion (linears[(size_t) capIndex[(size_t) c]]);
        for (int k = 0; k < p; ++k)
        {
            auto* column = &fromDevices[(size_t) (k * reads)];
            for (int c = 0; c < nc; ++c)
            {
                const auto& e = linears[(size_t) capIndex[(size_t) c]];
                column[c] = snAt (e.a, k) - snAt (e.b, k);
            }
            for (int pr = 0; pr < numProbes; ++pr)
                column[nc + pr] = snAt (probeNodes[(size_t) pr], k);
        }
    }

    /** DC operating point (capacitors open), ramping the sources up for robust convergence. */
    void solveDc() noexcept
    {
        for (auto& e : linears) e.hist = 0.0;
        std::fill (vCtrl.begin(), vCtrl.end(), 0.0);
        std::fill (vPrevious.begin(), vPrevious.end(), 0.0);
        rebuild (true);
        std::vector<double> full (sources.size());
        for (size_t i = 0; i < sources.size(); ++i)
            full[i] = sources[i].value;
        for (int step = 1; step <= 20; ++step)
        {
            const auto lambda = step / 20.0;
            std::fill (rhs.begin(), rhs.end(), 0.0);
            for (size_t i = 0; i < sources.size(); ++i)
                rhs[(size_t) (numNodes + sources[i].var)] = lambda * full[i];
            multiply (S, rhs, x0);
            solveNonlinear (step == 20 ? 400 : 100);
        }
        // capacitors start charged to their DC voltage, carrying no current
        for (auto& e : linears)
            if (e.kind == Linear::capacitor)
                e.hist = 2.0 * e.value * fs * (v (e.a) - v (e.b));
            else if (e.kind == Linear::inductor) // and inductors carrying their DC current
                e.hist = -inductorDcSiemens * (v (e.a) - v (e.b));
        for (size_t c = 0; c < capIndex.size(); ++c)
            inputs[c] = linears[(size_t) capIndex[c]].hist;
        std::copy (vCtrl.begin(), vCtrl.end(), vPrevious.begin());
        std::copy (vCtrl.begin(), vCtrl.end(), vBefore.begin());
        std::copy (vCtrl.begin(), vCtrl.end(), vGuess.begin());
        std::fill (moveBefore.begin(), moveBefore.end(), 0.0);
        for (size_t pr = 0; pr < probeNodes.size(); ++pr)
            probeValues[pr] = v (probeNodes[pr]);
        rebuild (false);
    }

    /** A step below settledStep (V) ends the search: over that distance a device's current differs from its
        tangent by about one part in a million. predictLimit: how far (V) a sample's first guess may run ahead;
        below guessingRate (Hz) samples are too far apart to guess at all. */
    static constexpr double settledStep = 3e-5, predictLimit = 0.05, guessingRate = 80000.0;

    int numNodes = 0, numSourceVars = 0, dim = 0, q = 0, p = 0;
    double fs = 48000.0, dcGmin = 1e-9;
    bool dirty = true;
    std::vector<Linear> linears;
    std::vector<Source> sources;
    std::vector<Controlled> controlled;
    std::vector<Port> ctrlPorts, outPorts;
    std::vector<Device> devices;
    std::vector<double> S, SN, K, x, x0, rhs, vCtrl, vPrevious, vBefore, moveBefore, vGuess, vBest, iOut, jac, work, newton, slopes, moved, stepLimit;
    std::vector<int> stepKind; // per control port: 0 linear, 1 junction, 2 back-to-back junctions
    std::vector<std::array<int, 2>> portOuts;
    std::vector<int> portOutCount, capIndex, probeNodes, active;
    std::vector<double> inputs, capG, fromInputs, fromDevices, results, probeValues, su, us;
    int m = 0, numPending = 0, updatesSinceRebuild = 0;
    struct PendingUpdate { int a, b; double dg; };
    std::array<PendingUpdate, 6> pending {};
};

//==============================================================================
/** Pot helpers: rotation 0..1 to the resistance of each half. */
inline double linearTaper (double v) noexcept { return std::clamp (v, 0.0, 1.0); }
inline double audioTaper (double v) noexcept
{
    v = std::clamp (v, 0.0, 1.0);
    return (std::pow (10.0, 2.0 * v) - 1.0) / 99.0;
}
} // namespace pe::cs
