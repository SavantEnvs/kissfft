/* Shared input helpers for the kissfft fuzz harnesses (mayhem/ layer). */
#ifndef KISSFFT_FUZZ_COMMON_H
#define KISSFFT_FUZZ_COMMON_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "kiss_fft.h"

typedef struct {
    const uint8_t *p;
    size_t n;
} fuzz_in;

static inline uint8_t fz_u8(fuzz_in *in)
{
    uint8_t v = 0;
    if (in->n) { v = *in->p++; in->n--; }
    return v;
}

static inline uint16_t fz_u16(fuzz_in *in)
{
    uint16_t v = fz_u8(in);
    return (uint16_t)(v | ((uint16_t)fz_u8(in) << 8));
}

static inline uint32_t fz_u32(fuzz_in *in)
{
    uint32_t v = fz_u16(in);
    return v | ((uint32_t)fz_u16(in) << 16);
}

/* Fill n scalars from the remaining bytes (cycled; zeros if none). Each byte becomes a
 * small signed sample, so the transform sees finite data in every scalar type. */
static inline void fz_fill_scalars(fuzz_in *in, kiss_fft_scalar *dst, size_t n)
{
    size_t i;
    for (i = 0; i < n; ++i) {
        int8_t b = in->n ? (int8_t)in->p[i % in->n] : 0;
#ifdef FIXED_POINT
        dst[i] = (kiss_fft_scalar)(b * 64);
#else
        dst[i] = (kiss_fft_scalar)b / 16;
#endif
    }
}

static inline void fz_fill_cpx(fuzz_in *in, kiss_fft_cpx *dst, size_t n)
{
    fz_fill_scalars(in, (kiss_fft_scalar *)dst, 2 * n);
}
#endif
