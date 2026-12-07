/*
 * fuzz_fftr: the 1-D real transform (kiss_fftr.h).
 *
 * Input: [u16 nfft][u8 flags][samples...]
 *   - kiss_fftr_alloc(nfft) for nfft in -2048..2047 (odd and <= 0 included), library-allocated
 *     or through the caller-supplied mem/lenmem path.
 *   - forward: nfft scalars -> nfft/2+1 bins (kiss_fftr); inverse: the reverse (kiss_fftri);
 *     optionally the other direction too, with a second cfg (a round trip).
 * The nfft range is a resource bound.
 */
#include <stdlib.h>
#include "kiss_fftr.h"
#include "fuzz_common.h"

static kiss_fftr_cfg alloc_r(int nfft, int inverse, int use_lenmem, void **mem)
{
    size_t len = 0;
    *mem = NULL;
    if (!use_lenmem)
        return kiss_fftr_alloc(nfft, inverse, NULL, NULL);
    (void)kiss_fftr_alloc(nfft, inverse, NULL, &len);
    if (len == 0)
        return NULL;
    *mem = malloc(len);
    if (!*mem)
        return NULL;
    return kiss_fftr_alloc(nfft, inverse, *mem, &len);
}

static void free_r(kiss_fftr_cfg cfg, void *mem)
{
    if (mem)
        free(mem);
    else
        kiss_fft_free(cfg);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz_in in = { data, size };
    int nfft = (int)(int16_t)fz_u16(&in) >> 4;
    uint8_t flags = fz_u8(&in);
    int inverse = flags & 1;
    int use_lenmem = (flags >> 1) & 1;
    int roundtrip = (flags >> 2) & 1;
    void *mem = NULL, *mem2 = NULL;
    kiss_fftr_cfg cfg, cfg2 = NULL;
    kiss_fft_scalar *t;
    kiss_fft_cpx *f;
    size_t nbins;

    cfg = alloc_r(nfft, inverse, use_lenmem, &mem);
    if (cfg == NULL) {
        free(mem);
        return 0;
    }
    nbins = (size_t)nfft / 2 + 1;
    t = (kiss_fft_scalar *)malloc(sizeof(kiss_fft_scalar) * (size_t)nfft);
    f = (kiss_fft_cpx *)malloc(sizeof(kiss_fft_cpx) * nbins);
    if (t && f) {
        if (inverse) {
            fz_fill_cpx(&in, f, nbins);
            kiss_fftri(cfg, f, t);
        } else {
            fz_fill_scalars(&in, t, (size_t)nfft);
            kiss_fftr(cfg, t, f);
        }
        if (roundtrip) {
            cfg2 = alloc_r(nfft, !inverse, use_lenmem, &mem2);
            if (cfg2) {
                if (inverse)
                    kiss_fftr(cfg2, t, f);
                else
                    kiss_fftri(cfg2, f, t);
                free_r(cfg2, mem2);
            } else {
                free(mem2);
            }
        }
    }
    free(t);
    free(f);
    free_r(cfg, mem);
    kiss_fft_cleanup();
    return 0;
}
