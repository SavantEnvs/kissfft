/*
 * fuzz_fftnd: the N-D complex transform (kiss_fftnd.h).
 *
 * Input: [u8 hdr][dims...][samples...]
 *   hdr bit0 inverse, bits1-3 ndims (1..5), bit4 in place, bit5 caller-supplied mem/lenmem,
 *   bit6 wide (int32) dims. Every config is first sized with kiss_fftnd_alloc(.., NULL, &len),
 *   which allocates nothing, so huge and overflowing dims reach the size checks; only configs
 *   within the resource bounds in fuzz_dims.h are then allocated and run.
 */
#include <stdlib.h>
#include "kiss_fftnd.h"
#include "fuzz_dims.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz_in in = { data, size };
    uint8_t hdr = fz_u8(&in);
    int inverse = hdr & 1;
    int ndims = 1 + ((hdr >> 1) & 7) % FZ_MAX_DIMS;
    int inplace = (hdr >> 4) & 1;
    int use_lenmem = (hdr >> 5) & 1;
    int wide = (hdr >> 6) & 1;
    int dims[FZ_MAX_DIMS];
    size_t len = 0, npts;
    void *mem = NULL;
    kiss_fftnd_cfg cfg;
    kiss_fft_cpx *fin, *fout;

    fz_dims(&in, dims, ndims, wide);

    (void)kiss_fftnd_alloc(dims, ndims, inverse, NULL, &len);
    if (len == 0 || len > FZ_MAX_LENMEM)
        return 0;
    npts = fz_prod(dims, ndims);
    if (npts > FZ_MAX_POINTS || npts * fz_maxdim(dims, ndims) > FZ_MAX_WORK)
        return 0;

    if (use_lenmem) {
        mem = malloc(len);
        if (!mem)
            return 0;
        cfg = kiss_fftnd_alloc(dims, ndims, inverse, mem, &len);
    } else {
        cfg = kiss_fftnd_alloc(dims, ndims, inverse, NULL, NULL);
    }
    if (cfg == NULL) {
        free(mem);
        return 0;
    }

    fin = (kiss_fft_cpx *)malloc(sizeof(kiss_fft_cpx) * (npts ? npts : 1));
    fout = (kiss_fft_cpx *)malloc(sizeof(kiss_fft_cpx) * (npts ? npts : 1));
    if (fin && fout) {
        fz_fill_cpx(&in, fin, npts);
        kiss_fftnd(cfg, fin, inplace ? fin : fout);
    }
    free(fin);
    free(fout);
    if (use_lenmem)
        free(mem);
    else
        kiss_fft_free(cfg);
    kiss_fft_cleanup();
    return 0;
}
