/* Compile libdeflate's ARM CPU feature probe without DTK's extra warnings. */
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "../libdeflate/lib/arm/cpu_features.c"
