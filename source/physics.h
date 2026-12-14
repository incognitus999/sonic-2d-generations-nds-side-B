#ifndef PHYSICS_H
#define PHYSICS_H

#define IN_LEFT  1
#define IN_RIGHT 2
#define IN_DOWN  4
#define IN_JUMP  8
#define IN_BOOST 16
#define IN_UP    32
#define IN_LIGHT 64

#include "sfx.h"

typedef struct {
    int x, y;          /* posicion en pixeles del juego original, punto fijo 8.8 */
    int xs, ys;        /* velocidad, punto fijo 8.8 */
    int ground, rolling, faceLeft, jumped;
    int anim, animPos; /* animacion actual y posicion (8.8) */
    int boost;         /* 1 = usando boost */
    int gauge;         /* energia de boost, 8.8 (0..100) */
    int airAct;        /* 0 nada, 1 homing attack, 2 impulso aereo */
    int airTimer, airUsed, target;
    int stomp, stompTimer; /* 1 = cayendo en picada, 2 = recuperandose */
    int hurt, invinc;  /* cuadros de retroceso / invencibilidad */
    int rings;
    int dead;
    int loop, loopIdx, loopA8, loopDir; /* recorriendo un loop */
    int crouch, lookup, lookTimer, look; /* agachado / mirando arriba; look: -1 arriba, 1 abajo (camara) */
    int light, lightTimer;               /* light speed dash por anillos */
    int dashT, dvx, dvy;                 /* aro de impulso: cuadros restantes y velocidad */
    int grind, gx, gy, gf, ghand, gv, gacc;   /* modo contorno: 1 = riel, 2 = pared/curva; gx,gy: pixel del borde */
    int gflat, gsince, gtip, gsteps, grindCool, gdx, gdy;
    int safeX[2], safeY[2], safeT;       /* ultimas posiciones seguras (para reaparecer) */
    int boostSnd;      /* estado del sonido de boost */
} Player;

void player_init(Player *p);
void player_respawn(Player *p);          /* tras morir: vuelve a una posicion segura reciente */
void player_update(Player *p, unsigned held, unsigned pressed);
int  player_frame(const Player *p);   /* indice de cuadro de sprite */
int  player_attacking(const Player *p);

void lvl_use_collision(const unsigned short *cs, const unsigned short *cr,
                       const unsigned short *ps, const unsigned short *py,
                       const unsigned short *rs, const unsigned short *rr, int x0, int nx);
int lvl_rail(int nx, int ny);                  /* 1 si hay riel en ese pixel */
int lvl_solid(int nx, int ny);                 /* colision en pixeles originales */
int lvl_floor(int nx, int ny);                 /* terreno o borde superior de plataforma */
int lvl_find_surf(int nx, int y0, int y1);     /* primer pixel solido de y0 a y1, o -1 */

#endif
