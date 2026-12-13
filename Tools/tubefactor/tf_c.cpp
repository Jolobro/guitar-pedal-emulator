// C shim so the fitting scripts run the exact plugin DSP (Source/Pedals/TubeFactorCircuit.h).
#include "Pedals/TubeFactorCircuit.h"
#include <cstring>
using pe::tf::Params;
static const char* kNames = "inputVolts,C2,R2,R4,C6,C8,factorC8Extra,R6,factorR,rail1,knee1,C4,R10,R23,C15,R21,C16,R24,C21,drivePot,driveTaperBase,R25,R27,C10,zenerV,zenerKnee,rail3,supply,gridScale,gridOnset,mu,C14,R19,R20,Ra1,Rk1,C18,plateOut1,plateCapOnFactor,C17,R34,R35,Ra2,Rk2,voiceSourceR,C19,C20,R28,R26,R36,C22,C23,R37,R29,voicePot,R38,C24,outputLoad,voiceFlipA,voiceFlipB,outLowpassHz,outputScale";
static_assert (sizeof (Params) == 62 * sizeof (double), "regenerate tf_c.cpp");
extern "C" {
const char* tf_param_names() { return kNames; }
void tf_defaults (double* out) { Params p; std::memcpy (out, &p, sizeof p); }
void tf_run (const double* params, const double* in, double* out, int n, double fs, double drive, double voicing, int factor)
{
    Params p; std::memcpy (&p, params, sizeof p);
    pe::tf::Circuit c; c.setParams (p); c.setControls (drive, voicing, factor != 0); c.prepare (fs);
    for (int i = 0; i < n; ++i) out[i] = c.process (in[i]);
}
}
