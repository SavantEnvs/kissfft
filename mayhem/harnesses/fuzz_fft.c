/*
 * fuzz_fft: the 1-D complex transform (kiss_fft.h) and the cfg cache (kfc.h).
 *
 * Input: [u32 next_fast_size arg][u16 nfft][u8 flags][samples...]
 *   - kiss_fft_next_fast_size(n) for any int (n <= 0 included: upstream 80aec22623).
 *   - kiss_fft_alloc(nfft) for nfft in -2048..2047 (<= 0 and primes included), either
 *     library-allocated or through the caller-supplied mem/lenmem path.
 *   - kiss_fft_stride with stride 1..4, out of place or in place; then kfc_fft/kfc_ifft.
 * The nfft range is a resource bound (prime sizes use the O(n^2) generic butterfly).
 * The kfc cache and kiss_fft's internal state are released at the end of every input, so
 * each input's result depends only on that input.
 */
#include <stdlib.h>
#include "kiss_fft.h"
#include "kfc.h"
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz_in in = { data, size };
    uint32_t nfs_raw = fz_u32(&in);
    int nfft = (int)(int16_t)fz_u16(&in) >> 4;
    uint8_t flags = fz_u8(&in);
    int inverse = flags & 1;
    int inplace = (flags >> 1) & 1;
    int use_lenmem = (flags >> 2) & 1;
    int stride = 1 + ((flags >> 3) & 3);
    int big_nfs = (flags >> 5) & 1;
    void *mem = NULL;
    kiss_fft_cfg cfg;
    kiss_fft_cpx *fin, *fout;

    /* small (int16) arguments most of the time, +-2^23 on request: next_fast_size searches
     * linearly, so the top of the int range costs seconds per call (a resource bound) */
    (void)kiss_fft_next_fast_size(big_nfs ? (int)nfs_raw >> 8 : (int)(int16_t)nfs_raw);

    if (use_lenmem) {
        size_t len = 0;
        (void)kiss_fft_alloc(nfft, inverse, NULL, &len);
        if (len == 0)
            return 0;
        mem = malloc(len);
        if (!mem)
            return 0;
        cfg = kiss_fft_alloc(nfft, inverse, mem, &len);
    } else {
        cfg = kiss_fft_alloc(nfft, inverse, NULL, NULL);
    }
    if (cfg == NULL) {
        free(mem);
        return 0;
    }

    fin = (kiss_fft_cpx *)malloc(sizeof(kiss_fft_cpx) * (size_t)nfft * (size_t)stride);
    fout = (kiss_fft_cpx *)malloc(sizeof(kiss_fft_cpx) * (size_t)nfft);
    if (fin && fout) {
        fz_fill_cpx(&in, fin, (size_t)nfft * (size_t)stride);
        if (inplace && stride == 1)
            kiss_fft(cfg, fin, fin);
        else
            kiss_fft_stride(cfg, fin, fout, stride);
        if (inverse)
            kfc_ifft(nfft, fin, fout);
        else
            kfc_fft(nfft, fin, fout);
    }
    free(fin);
    free(fout);
    if (use_lenmem)
        free(mem);
    else
        kiss_fft_free(cfg);
    kfc_cleanup();
    kiss_fft_cleanup();
    return 0;
}
