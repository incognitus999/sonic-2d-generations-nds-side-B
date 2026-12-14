#ifndef SEGMENT_H
#define SEGMENT_H
/* Tramos del nivel guardados como archivos dentro de la ROM (NitroFS).
   Cada tramo tiene sus tiles, su mapa y su colision; se cargan por pedazos mientras se juega. */

typedef struct {
    int valid, idx, scale;
    int sx0, tw, th, ntiles, sky;           /* sx0: inicio del tramo en pixeles de la escala */
    int ty0;                                 /* primera fila guardada (las demas son cielo) */
    unsigned char *tiles;                    /* ntiles*64; se libera tras subirlo a VRAM */
    unsigned short *map;                     /* tw*th: id | giroH<<12 | giroV<<13 */
    int cx0, cnx;                            /* columnas de colision (pixeles originales) */
    unsigned short *cstart, *cruns, *pstart, *py, *rstart, *rruns;
    unsigned char *colbuf;
} Seg;

typedef struct {
    Seg *s;
    void *f;                                 /* FILE* */
    int phase, scale, idx, error;
    unsigned long pos, total;
} SegLoader;

void seg_init(Seg *s);
void seg_free(Seg *s);
void seg_free_tiles(Seg *s);
int  seg_load_all(Seg *s, int scale, int idx);                 /* bloqueante; 1 = bien */
void segload_start(SegLoader *l, Seg *s, int scale, int idx);
void segload_abort(SegLoader *l);                              /* cierra el archivo si se cancela */
int  segload_step(SegLoader *l, int bytes);                    /* 1 = terminado (o error) */

#endif
