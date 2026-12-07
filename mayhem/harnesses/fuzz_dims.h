/* Dimension decoding shared by fuzz_fftnd and fuzz_fftndr. */
#ifndef KISSFFT_FUZZ_DIMS_H
#define KISSFFT_FUZZ_DIMS_H
#include "fuzz_common.h"

#define FZ_MAX_DIMS 5
/* Resource bounds (not validity checks): the cfg the library asks for and the number of
 * points the harness hands it. Larger configurations are only sized, not run. */
#define FZ_MAX_LENMEM ((size_t)16 << 20)
#define FZ_MAX_POINTS ((size_t)1 << 18)
/* points x largest dim: a prime dim p costs O(p) per point (generic butterfly) */
#define FZ_MAX_WORK ((size_t)1 << 23)

/* wide: full int32 dims (to reach the size-overflow checks); otherwise int8 dims
 * (-128..127: zero, negative, odd and even sizes). */
static inline void fz_dims(fuzz_in *in, int *dims, int ndims, int wide)
{
    int i;
    for (i = 0; i < ndims; ++i)
        dims[i] = wide ? (int)fz_u32(in) : (int)(int8_t)fz_u8(in);
}

/* product of the dims exactly as the library computes it (prod() in kiss_fftndr.c): the
 * signed dims are multiplied as given, wrapping mod 2^N, so an even number of negative dims
 * yields a positive product the library accepts; SIZE_MAX on overflow of a positive dim.
 * Buffers are sized with this so every config the library accepts gets the buffer it reads. */
static inline size_t fz_prod(const int *dims, int ndims)
{
    size_t x = 1;
    int i;
    for (i = 0; i < ndims; ++i) {
        if (dims[i] > 0 && x > (size_t)-1 / (size_t)dims[i])
            return (size_t)-1;
        x *= (size_t)dims[i];
    }
    return x;
}

static inline size_t fz_maxdim(const int *dims, int ndims)
{
    size_t m = 1;
    int i;
    for (i = 0; i < ndims; ++i)
        if (dims[i] > 0 && (size_t)dims[i] > m)
            m = (size_t)dims[i];
    return m;
}
#endif
