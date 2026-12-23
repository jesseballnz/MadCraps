// C wrapper for the madcraps_rules C API so the UE module can call it easily.
#include "CoreMinimal.h"
#if MADCRAPS_USE_THIRDPARTY
#include "madcraps.h"
#endif

extern "C" int NativeMadCrapsRoll(uint64_t seed, int* out_a, int* out_b)
{
#if MADCRAPS_USE_THIRDPARTY
    return madcraps_roll(seed, out_a, out_b);
#else
    return -1; // No optional native provider linked in this build.
#endif
}
