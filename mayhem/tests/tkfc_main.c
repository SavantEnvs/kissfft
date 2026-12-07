/* mayhem/tests/tkfc_main.c — runs upstream's kfc cache self-test (kfc.c built with -DKFC_TEST,
 * as test/Makefile builds tkfc) and adds a success marker plus a known-answer check through the
 * same kfc_fft/kfc_ifft entry points, so mayhem/test.sh can tell a real pass from a no-op.
 * Upstream's main() is renamed to kfc_upstream_main by build.sh (-Dmain=kfc_upstream_main);
 * it exit(1)s on a wrong cache count. */
#include <math.h>
#include <stdio.h>
#include "kfc.h"

int kfc_upstream_main(void);

int main(void)
{
    enum { N = 64 };
    kiss_fft_cpx in[N], out[N], back[N];
    int i, rc = kfc_upstream_main();
    if (rc != 0) { printf("tkfc: upstream self-test returned %d\n", rc); return 1; }

    /* impulse at 0 -> flat spectrum of ones; inverse of that -> N at index 0, 0 elsewhere */
    for (i = 0; i < N; ++i) { in[i].r = (i == 0); in[i].i = 0; }
    kfc_fft(N, in, out);
    for (i = 0; i < N; ++i)
        if (fabs(out[i].r - 1.0) > 1e-5 || fabs(out[i].i) > 1e-5) {
            printf("tkfc: fft bin %d = (%g,%g), want (1,0)\n", i, out[i].r, out[i].i); return 1;
        }
    kfc_ifft(N, out, back);
    for (i = 0; i < N; ++i)
        if (fabs(back[i].r - (i == 0 ? N : 0)) > 1e-4 || fabs(back[i].i) > 1e-4) {
            printf("tkfc: ifft[%d] = (%g,%g)\n", i, back[i].r, back[i].i); return 1;
        }
    kfc_cleanup();
    printf("tkfc: cache counts and impulse known-answer passed\n");
    return 0;
}
