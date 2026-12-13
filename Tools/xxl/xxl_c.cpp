// C shim so the fitting scripts run the exact plugin DSP (Source/Pedals/XXLCircuit.h).
#include "Pedals/XXLCircuit.h"
#include <cstring>
using pe::xxl::Params;
static const char* kNames =
    "inputVolts,hi1,lo1,knee1,hi2,lo2,knee2,warpLow,warpHigh,warpTaper,driveTaper,driveMin,stage2InputGain,"
    "R9,C7,R8,C10,R6,C5,R5,C9,C6,R7R16,R1,C3,R2,C4,Rtone,Rlevel,toneTaper,toneEnd,Cin,Rin,outHighpassHz,outputScale";
static_assert (sizeof (Params) == 35 * sizeof (double), "update kNames");
extern "C" {
const char* xxl_param_names() { return kNames; }
void xxl_defaults (double* out) { Params p; std::memcpy (out, &p, sizeof p); }
/** in/out at rate fs (already oversampled). settle = samples of silence-free warm-up skipped by caller. */
void xxl_run (const double* params, const double* in, double* out, int n, double fs,
              double tone, double warp, double drive)
{
    Params p; std::memcpy (&p, params, sizeof p);
    pe::xxl::Circuit c; c.setParams (p); c.setKnobs (tone, warp, drive); c.prepare (fs);
    c.settle();
    const double bias = c.warpBias();
    for (int i = 0; i < n; ++i) out[i] = c.process (in[i], bias);
}
}
