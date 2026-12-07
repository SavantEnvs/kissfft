/*
 * fuzz_fftndr: the N-D real transform (kiss_fftndr.h), and through it kiss_fftr, kiss_fftnd
 * and kiss_fft.
 *
 * Input: [u8 hdr][dims...][samples...]
 *   hdr bit0 inverse, bits1-2 ndims (1..4), bit3 caller-supplied mem/lenmem, bit4 wide
 *   (int32) dims. Every config is first sized with kiss_fftndr_alloc(.., NULL, &len), which
 *   allocates nothing, so huge and overflowing dims reach the overflow checks (upstream
 *   aea492e132, 1b08316582); only configs within the resource bounds in fuzz_dims.h are then
 *   allocated and run.
 * Buffers, from kiss_fftndr.h: prod(dims) real scalars, and
 * prod(dims[0..ndims-2]) * (dims[ndims-1]/2+1) complex bins.
 */
#include <stdlib.h>
#include "kiss_fftndr.h"
#include "fuzz_dims.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz_in in = { data, size };
    uint8_t hdr = fz_u8(&in);
    int inverse = hdr & 1;
    int ndims = 1 + ((hdr >> 1) & 3);
    int use_lenmem = (hdr >> 3) & 1;
    int wide = (hdr >> 4) & 1;
    int dims[FZ_MAX_DIMS];
    size_t len = 0, other, nreal, ncpx, last;
    void *mem = NULL;
    kiss_fftndr_cfg cfg;
    kiss_fft_scalar *t;
    kiss_fft_cpx *f;

    fz_dims(&in, dims, ndims, wide);

    (void)kiss_fftndr_alloc(dims, ndims, inverse, NULL, &len);
    if (len == 0 || len > FZ_MAX_LENMEM)
        return 0;
    other = fz_prod(dims, ndims - 1);
    last = dims[ndims - 1] > 0 ? (size_t)dims[ndims - 1] : 0;
    if (other > FZ_MAX_POINTS || last > FZ_MAX_POINTS || other * (last + 2) > FZ_MAX_POINTS
        || other * (last + 2) * fz_maxdim(dims, ndims) > FZ_MAX_WORK)
        return 0;
    nreal = other * last;
    ncpx = other * (last / 2 + 1);

    if (use_lenmem) {
        mem = malloc(len);
        if (!mem)
            return 0;
        cfg = kiss_fftndr_alloc(dims, ndims, inverse, mem, &len);
    } else {
        cfg = kiss_fftndr_alloc(dims, ndims, inverse, NULL, NULL);
    }
    if (cfg == NULL) {
        free(mem);
        return 0;
    }

    t = (kiss_fft_scalar *)malloc(sizeof(kiss_fft_scalar) * (nreal ? nreal : 1));
    f = (kiss_fft_cpx *)malloc(sizeof(kiss_fft_cpx) * (ncpx ? ncpx : 1));
    if (t && f) {
        if (inverse) {
            fz_fill_cpx(&in, f, ncpx);
            kiss_fftndri(cfg, f, t);
        } else {
            fz_fill_scalars(&in, t, nreal);
            kiss_fftndr(cfg, t, f);
        }
    }
    free(t);
    free(f);
    if (use_lenmem)
        free(mem);
    else
        kiss_fft_free(cfg);
    kiss_fft_cleanup();
    return 0;
}
