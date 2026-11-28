/* PC test: gcc -O1 -o hosttest tools/hosttest.c src/spine.c -Isrc -lm ; ./hosttest data/SKEL.SPB 1.5 > quads.txt */
#include "spine.h"
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v) {
    FILE *f = fopen(v[1], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    unsigned char *b = malloc(n); fread(b, 1, n, f); if (sp_load(b, n)) return 1;
    sp_pose(0, atof(v[2])); static SpQuad q[512]; int m = sp_quads(q, 512);
    for (int i = 0; i < m; i++) { for (int k = 0; k < 4; k++) printf("%f %f %f %f ", q[i].x[k], q[i].y[k], q[i].u[k], q[i].v[k]);
        printf("%f %f %f %f\n", q[i].col[0], q[i].col[1], q[i].col[2], q[i].col[3]); }
    return 0;
}
