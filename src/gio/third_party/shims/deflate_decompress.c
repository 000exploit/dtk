/* Compile libdeflate's decompressor with its upstream warning profile. */
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "../libdeflate/lib/deflate_decompress.c"
