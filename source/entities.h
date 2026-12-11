#ifndef ENTITIES_H
#define ENTITIES_H
#include "level_config.h"
#include "physics.h"

typedef struct { int x, y, taken; } RingE;
typedef struct { int x8, y8, xs, alive, mode, timer, snapped; } MotoE;
typedef struct { int x, y, timer, strength; } SpringE;
/* enemigos sencillos: 0 = Chopper (salta), 1 = Buzzer (patrulla en el aire), 2 = Spinner (flota) */
typedef struct { int type, x8, y8, ys, alive, timer, x0, y0, dir; } BadE;

extern RingE   g_rings[];
extern MotoE   g_motos[];
extern SpringE g_springs[];
extern BadE    g_bads[];
extern int g_tick;

#define MOTO_FOOT 16

void entities_init(void);
void entities_update(Player *p);

#endif
