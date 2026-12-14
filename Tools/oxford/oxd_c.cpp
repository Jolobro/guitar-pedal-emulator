// C shim so the fitting scripts run the exact plugin circuit (Source/Pedals/OxfordDriveCircuit.h).
#include "Pedals/OxfordDriveCircuit.h"
#include <cstring>
using pe::oxd::Params;
static const char* kNames = "inputVolts,C1,C2,C3,R3,R4,C4,R5,R6,gainPot,gainTaper,C5v91,C5v01,C5v88,C1v88,R7,siIs,siN,ledIs,ledN,R8,C7,C8,C9,R9,bassPot,treblePot,R10,C10,C11,R11,R13,R14,C12,C13,C14,contourPot,contourTaper,R16,C16v91,C16v01,C16v88,swing,outputScale";
static_assert (sizeof (Params) == 44 * sizeof (double), "update oxd_c.cpp");
extern "C" {
long long oxd_fallbacks = 0;
const char* oxd_param_names() { return kNames; }
void oxd_defaults (double* out) { Params p; std::memcpy (out, &p, sizeof p); }
/** knobs: gain, bass, contour, treble (0..1). Returns the solver's failure count. */
int oxd_run (const double* params, const double* in, double* out, int n, double fs, int clip, int voice,
             double gain, double bass, double contour, double treble)
{
    Params p; std::memcpy (&p, params, sizeof p);
    pe::oxd::Circuit c; c.setParams (p); c.prepare (fs, clip);
    c.setControls (gain, bass, contour, treble, voice); c.reset();
    for (int i = 0; i < n; ++i) out[i] = c.process (in[i]) * p.outputScale;
    oxd_fallbacks = c.fallbacks();
    return (int) c.failures();
}
}
