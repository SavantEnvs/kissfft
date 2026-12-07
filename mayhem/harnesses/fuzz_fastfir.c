/*
 * fuzz_fastfir: the overlap-save FIR filter in tools/kiss_fastfir.c (kiss_fastfir_alloc +
 * kiss_fastfir), driven the way its do_file_filter() drives it. The tool file is compiled in
 * without FAST_FILT_UTIL, so its main() is left out. Built twice: complex samples (default)
 * and real samples (-DREAL_FASTFIR, through kiss_fftr).
 *
 * Input: [u8 n_imp_resp-1][u8 nfft mode][u8 chunk][impulse response + signal samples...]
 *   - n_imp_resp: 1..256 taps.
 *   - nfft: 0 lets kiss_fastfir_alloc choose (as the tool does without -n); otherwise
 *     n_imp_resp + extra. kiss_fastfir needs nfft >= n_imp_resp (it filters
 *     ngood = nfft - n_imp_resp + 1 > 0 samples per block); the real variant needs an even
 *     nfft (kiss_fftr's contract).
 *   - chunk: how many samples each kiss_fastfir call reads, then a flush (n_new == 0).
 */
#include <stdlib.h>
#include <unistd.h>
#include "../../tools/kiss_fastfir.c"
#include "fuzz_common.h"

#define FZ_MAX_SIGNAL 8192

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz_in in = { data, size };
    size_t n_imp_resp = 1 + (size_t)fz_u8(&in);
    uint8_t mode = fz_u8(&in);
    size_t chunk = 1 + (size_t)fz_u8(&in) * 8;
    size_t nfft = mode ? n_imp_resp + (size_t)(mode - 1) * 3 : 0;
    size_t nsig, n_samps_buf, idx = 0, pos = 0;
    kffsamp_t *imp, *sig, *inbuf, *outbuf;
    kiss_fastfir_cfg cfg;

#ifdef REAL_FASTFIR
    nfft = (nfft + 1) & ~(size_t)1;
#endif
    imp = (kffsamp_t *)malloc(sizeof(kffsamp_t) * n_imp_resp);
    if (!imp)
        return 0;
    fz_fill_scalars(&in, (kiss_fft_scalar *)imp, n_imp_resp * sizeof(kffsamp_t) / sizeof(kiss_fft_scalar));
    /* The signal is at least the filter's warm-up (n_imp_resp - 1 samples) plus up to two
     * samples per remaining byte. Without the floor every input with fewer samples than taps
     * aborts in kff_flush (negative memcpy length at tools/kiss_fastfir.c:228, the same thing
     * fastconv does on a short input file) before libFuzzer can start; the same defect is still
     * reached when a later flush leaves fewer than n_imp_resp - 1 samples. */
    nsig = n_imp_resp - 1 + (in.n * 2 > FZ_MAX_SIGNAL ? FZ_MAX_SIGNAL : in.n * 2);
    sig = (kffsamp_t *)malloc(sizeof(kffsamp_t) * (nsig ? nsig : 1));
    if (!sig) {
        free(imp);
        return 0;
    }
    if (in.n > n_imp_resp) { in.p += n_imp_resp; in.n -= n_imp_resp; }
    fz_fill_scalars(&in, (kiss_fft_scalar *)sig, nsig * sizeof(kffsamp_t) / sizeof(kiss_fft_scalar));

    cfg = kiss_fastfir_alloc(imp, n_imp_resp, &nfft, 0, 0);
    if (cfg) {
        n_samps_buf = nfft + 4 * (nfft - n_imp_resp + 1);
        inbuf = (kffsamp_t *)malloc(sizeof(kffsamp_t) * n_samps_buf);
        outbuf = (kffsamp_t *)malloc(sizeof(kffsamp_t) * n_samps_buf);
        if (inbuf && outbuf) {
            size_t nread;
            do {
                /* do_file_filter: read up to the free space, then filter (nread == 0 flushes) */
                nread = n_samps_buf - idx;
                if (nread > chunk)
                    nread = chunk;
                if (nread > nsig - pos)
                    nread = nsig - pos;
                memcpy(inbuf + idx, sig + pos, sizeof(kffsamp_t) * nread);
                pos += nread;
                (void)kiss_fastfir(cfg, inbuf, outbuf, nread, &idx);
            } while (nread);
        }
        free(inbuf);
        free(outbuf);
        free(cfg);
    }
    free(imp);
    free(sig);
    kiss_fft_cleanup();
    return 0;
}
