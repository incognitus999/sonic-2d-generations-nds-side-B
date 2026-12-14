#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "segment.h"

#ifdef HOST_TEST
#define NITRO_PREFIX "nitrofiles/"
#else
#define NITRO_PREFIX "nitro:/"
#endif

void seg_init(Seg *s) { memset(s, 0, sizeof(*s)); }

void seg_free_tiles(Seg *s) { free(s->tiles); s->tiles = NULL; }

void seg_free(Seg *s) {
    free(s->tiles); free(s->map); free(s->colbuf);
    seg_init(s);
}

static unsigned short rd16(const unsigned char *p) { return (unsigned short)(p[0] | (p[1] << 8)); }
static unsigned long  rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24); }

void segload_start(SegLoader *l, Seg *s, int scale, int idx) {
    memset(l, 0, sizeof(*l));
    seg_init(s);
    l->s = s; l->scale = scale; l->idx = idx;
    s->idx = idx; s->scale = scale;
}

/* lee `bytes` bytes mas del archivo hacia dst+pos; devuelve 1 si ya termino ese bloque */
static int readPart(SegLoader *l, unsigned char *dst, unsigned long total, int bytes) {
    unsigned long left = total - l->pos;
    size_t n = left < (unsigned long)bytes ? left : (size_t)bytes;
    if (n > 0) {
        size_t got = fread(dst + l->pos, 1, n, (FILE *)l->f);
        if (got != n) { l->error = 1; return 1; }
        l->pos += n;
    }
    return l->pos >= total;
}

int segload_step(SegLoader *l, int bytes) {
    Seg *s = l->s;
    char path[64];
    unsigned char hdr[24];
    if (l->error) return 1;
    switch (l->phase) {
    case 0: {                                           /* cabecera del archivo visual */
        sprintf(path, NITRO_PREFIX "s%d_%d.bin", l->scale, l->idx);
        l->f = fopen(path, "rb");
        if (!l->f || fread(hdr, 1, 20, (FILE *)l->f) != 20 || memcmp(hdr, "SEG1", 4) != 0) { l->error = 1; return 1; }
        s->tw = rd16(hdr + 4); s->th = rd16(hdr + 6); s->ntiles = rd16(hdr + 8); s->sky = rd16(hdr + 10);
        s->sx0 = (int)rd32(hdr + 12); s->ty0 = (int)rd32(hdr + 16);
        s->tiles = (unsigned char *)malloc((size_t)s->ntiles * 64);
        s->map = (unsigned short *)malloc((size_t)s->tw * s->th * 2);
        if (!s->tiles || !s->map) { l->error = 1; return 1; }
        l->phase = 1; l->pos = 0; l->total = (unsigned long)s->ntiles * 64;
        return 0;
    }
    case 1:
        if (readPart(l, s->tiles, l->total, bytes)) {
            if (l->error) return 1;
            l->phase = 2; l->pos = 0; l->total = (unsigned long)s->tw * s->th * 2;
        }
        return 0;
    case 2:
        if (readPart(l, (unsigned char *)s->map, l->total, bytes)) {
            if (l->error) return 1;
            fclose((FILE *)l->f); l->f = NULL;
#ifdef HOST_TEST
            /* en el PC el mapa se lee tal cual (little endian) */
#endif
            l->phase = 3;
        }
        return 0;
    case 3: {                                           /* colision: archivo pequeno, se lee de una vez */
        unsigned long nx, ncr, npy, nrr, bytesTotal;
        unsigned char *b;
        sprintf(path, NITRO_PREFIX "c%d.bin", l->idx);
        l->f = fopen(path, "rb");
        if (!l->f || fread(hdr, 1, 14, (FILE *)l->f) != 14 || memcmp(hdr, "COL2", 4) != 0) { l->error = 1; return 1; }
        s->cx0 = rd16(hdr + 4); nx = rd16(hdr + 6); ncr = rd16(hdr + 8); npy = rd16(hdr + 10); nrr = rd16(hdr + 12);
        s->cnx = (int)nx;
        bytesTotal = 2 * ((nx + 1) + ncr + (nx + 1) + npy + (nx + 1) + nrr);
        s->colbuf = (unsigned char *)malloc(bytesTotal + 8);
        if (!s->colbuf || fread(s->colbuf, 1, bytesTotal, (FILE *)l->f) != bytesTotal) { l->error = 1; return 1; }
        fclose((FILE *)l->f); l->f = NULL;
        b = s->colbuf;
        s->cstart = (unsigned short *)b;            b += 2 * (nx + 1);
        s->cruns  = (unsigned short *)b;            b += 2 * ncr;
        s->pstart = (unsigned short *)b;            b += 2 * (nx + 1);
        s->py     = (unsigned short *)b;            b += 2 * npy;
        s->rstart = (unsigned short *)b;            b += 2 * (nx + 1);
        s->rruns  = (unsigned short *)b;
        s->valid = 1; l->phase = 4;
        return 1;
    }
    default:
        return 1;
    }
}

void segload_abort(SegLoader *l) {
    if (l->f) { fclose((FILE *)l->f); l->f = NULL; }
}

int seg_load_all(Seg *s, int scale, int idx) {
    SegLoader l;
    segload_start(&l, s, scale, idx);
    while (!segload_step(&l, 1 << 20)) {}
    if (l.error || !s->valid) { if (l.f) fclose((FILE *)l.f); seg_free(s); return 0; }
    return 1;
}
