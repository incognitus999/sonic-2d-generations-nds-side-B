/* Fisica de Sonic Moderno (valores del fangame original, punto fijo 8.8).
   Todo se calcula en pixeles originales, sin importar el zoom con el que se dibuje. */
#include "physics.h"
#include "entities.h"
#include "level_config.h"

#define ACC       17     /* 0.066875 */
#define AIRACC    34
#define FRICTION  12     /* 0.046675 */
#define SKIDDEC   97     /* 0.38 */
#define ROLLFRIC  12     /* deslizamiento: 0.046875 */
#define LIGHTSPD  4096   /* 16 px/cuadro */
#define LIGHTRANGE 100
#define LIGHTCHAIN 90
#define LIGHTEND  3072   /* 12 */
#define TOPSPD    2816   /* 11.0 */
#define GRAV      59     /* 0.23 */
#define JUMPSPD   1728   /* 6.75 */
#define JUMPCUT   1024   /* 4.0 */
#define SLOPE     36     /* 0.14 */
#define MAXSPD    3584   /* 14.0 */
#define MAXFALL   4096

#define BOOSTSPD  3328   /* 13.0 */
#define BOOSTSTART 2816  /* 11.0 */
#define BOOSTDRAIN 48    /* 0.1875 por cuadro */
#define HOMINGSPD 3328   /* 13.0 */
#define HOMINGRANGE 220
#define AIRDASHSPD 2304  /* 9.0 */
#define STOMPSPD  2560   /* 10.0 */

#define LOOPMIN   1280   /* 5.0: velocidad minima para entrar a un loop */

#define WR        9      /* medio ancho */
#define SENS      5      /* sensores de pies a +-5 */
#define UPLIM     10
#define DOWNLIM   6

static int absi(int v) { return v < 0 ? -v : v; }

/* colision del tramo actual (se cambia al pasar de un tramo al siguiente) */
static const unsigned short *cs_start, *cs_runs, *ps_start, *ps_y, *rs_start, *rs_runs;
static int cs_x0 = 0, cs_nx = 0;

void lvl_use_collision(const unsigned short *cs, const unsigned short *cr,
                       const unsigned short *ps, const unsigned short *py,
                       const unsigned short *rs, const unsigned short *rr, int x0, int nx) {
    cs_start = cs; cs_runs = cr; ps_start = ps; ps_y = py; rs_start = rs; rs_runs = rr; cs_x0 = x0; cs_nx = nx;
}

int lvl_rail(int nx, int ny) {
    int c = nx - cs_x0;
    if (nx < 0 || nx >= NAT_W || c < 0 || c >= cs_nx || ny < 0 || ny >= NAT_H) return 0;
    for (int i = rs_start[c]; i < rs_start[c + 1]; i += 2) {
        if (ny < rs_runs[i]) return 0;
        if (ny < rs_runs[i + 1]) return 1;
    }
    return 0;
}

int lvl_solid(int nx, int ny) {
    int x = nx, y = ny, c;
    if (x < 0 || x >= NAT_W) return 1;
    if (y < 0 || y >= NAT_H) return 0;
    c = x - cs_x0;
    if (c < 0 || c >= cs_nx) return 1;               /* fuera del tramo cargado: como pared */
    /* la colision se guarda por columnas, como tramos solidos [y0, y1) */
    for (int i = cs_start[c]; i < cs_start[c + 1]; i += 2) {
        if (y < cs_runs[i]) return 0;
        if (y < cs_runs[i + 1]) return 1;
    }
    return 0;
}

/* plataformas: solo su borde superior es solido (se atraviesan desde abajo y por los lados) */
static int plat_solid(int x, int y) {
    int c = x - cs_x0;
    if (x < 0 || x >= NAT_W || c < 0 || c >= cs_nx) return 0;
    for (int i = ps_start[c]; i < ps_start[c + 1]; i++) {
        if (ps_y[i] == y) return 1;
        if (ps_y[i] > y) break;
    }
    return 0;
}

int lvl_floor(int nx, int ny) { return lvl_solid(nx, ny) || plat_solid(nx, ny); }

int lvl_find_surf(int nx, int y0, int y1) {
    for (int y = y0; y <= y1; y++) if (lvl_floor(nx, y)) return y;
    return -1;
}

static int isqrt(int v) {
    int r = 0, b = 1 << 28;
    if (v <= 0) return 0;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

void player_init(Player *p) {
    p->x = NAT_START_X << 8;
    p->y = (NAT_START_Y - 90) << 8;
    p->xs = p->ys = 0;
    p->ground = p->rolling = p->faceLeft = p->jumped = 0;
    p->anim = 0; p->animPos = 0;
    p->boost = 0; p->gauge = 50 * 256;
    p->airAct = p->airTimer = p->airUsed = p->target = 0;
    p->stomp = p->stompTimer = 0;
    p->hurt = p->invinc = 0;
    p->rings = 0; p->dead = 0;
    p->loop = p->loopIdx = p->loopA8 = p->loopDir = 0;
    p->boostSnd = 0;
    p->crouch = p->lookup = p->lookTimer = p->look = 0;
    p->light = p->lightTimer = 0;
    p->grind = p->gx = p->gy = p->gf = p->ghand = p->gv = p->gacc = 0; p->gflat = p->gsince = p->gtip = p->gsteps = p->grindCool = p->gdx = p->gdy = 0;
    p->dashT = p->dvx = p->dvy = 0;
    p->safeX[0] = p->safeX[1] = p->x >> 8; p->safeY[0] = p->safeY[1] = (p->y >> 8) + 40; p->safeT = 0;
}

void player_respawn(Player *p) {
    int sx = p->safeX[0], sy = p->safeY[0], gauge = p->gauge, rings = 0;
    player_init(p);
    p->x = sx << 8; p->y = (sy - 60) << 8;
    p->safeX[0] = p->safeX[1] = sx; p->safeY[0] = p->safeY[1] = sy;
    p->gauge = gauge; p->rings = rings; p->invinc = 120;
}

int player_attacking(const Player *p) {
    return p->loop || p->light || (!p->ground && p->jumped) || p->rolling || p->boost || p->airAct != 0 || p->stomp == 1;
}

/* Ajusta la altura a la superficie bajo los pies. Devuelve 1 si hay suelo. */
static int snapGround(Player *p) {
    int px = p->x >> 8, py = p->y >> 8;
    int foot = py + NAT_FOOT;
    int a = lvl_find_surf(px - SENS, foot - UPLIM, foot + DOWNLIM);
    int b = lvl_find_surf(px + SENS, foot - UPLIM, foot + DOWNLIM);
    int s;
    if (a < 0 && b < 0) return 0;
    if (a < 0) s = b; else if (b < 0) s = a; else s = a < b ? a : b;
    p->y = (s - NAT_FOOT) << 8;
    return 1;
}

static int wallHit(const Player *p, int dir, int air) {
    int px = p->x >> 8, py = p->y >> 8;
    int sx = px + dir * WR, r = 0;
    if (lvl_solid(sx, py - NAT_HEAD / 2) || lvl_solid(sx, py)) r |= 1;
    if (lvl_solid(sx, py + NAT_FOOT - (air ? 4 : 12))) r |= 1;
    if (!air && !r) {
        /* techo bajo: de pie no se pasa; deslizandose (cuerpo mas bajo) si. Si ya se esta dentro, se puede salir. */
        int hy = p->rolling ? py - 6 : py - NAT_HEAD + 3;
        if (!lvl_solid(px, hy) && lvl_solid(sx, hy)) r |= 2;
    }
    return r;
}

/* pendiente aproximada: positiva = baja hacia la derecha (-256..256) */
static int slopeAt(const Player *p) {
    int px = p->x >> 8, foot = (p->y >> 8) + NAT_FOOT;
    int l = lvl_find_surf(px - 8, foot - 16, foot + 16);
    int r = lvl_find_surf(px + 8, foot - 16, foot + 16);
    if (l < 0 || r < 0) return 0;
    int dy = r - l;
    return (dy * 256) / (absi(dy) + 16);
}

typedef struct { short start, len, loop; } AnimDef;
enum { A_IDLE, A_WALK, A_RUN, A_FAST, A_JUMP, A_FALL, A_SKID, A_SLIDE, A_CROUCH, A_LOOKUP, A_HURT, A_STOMPF, A_STOMPEND, A_LIGHT };
static const AnimDef animDefs[14] = {
    { ANIM_IDLE_START, ANIM_IDLE_LEN, 0 },   { ANIM_WALK_START, ANIM_WALK_LEN, 0 },
    { ANIM_RUN_START, ANIM_RUN_LEN, 0 },     { ANIM_FAST_START, ANIM_FAST_LEN, 0 },
    { ANIM_JUMP_START, ANIM_JUMP_LEN, 0 },   { ANIM_FALL_START, ANIM_FALL_LEN, 0 },
    { ANIM_SKID_START, ANIM_SKID_LEN, 0 },   { ANIM_SLIDE_START, ANIM_SLIDE_LEN, 2 },
    { ANIM_CROUCH_START, ANIM_CROUCH_LEN, 3 }, { ANIM_LOOKUP_START, ANIM_LOOKUP_LEN, 2 },
    { ANIM_HURT_START, ANIM_HURT_LEN, 2 },   { ANIM_STOMPF_START, ANIM_STOMPF_LEN, 0 },
    { ANIM_STOMPEND_START, ANIM_STOMPEND_LEN, 2 }, { ANIM_LIGHT_START, ANIM_LIGHT_LEN, 0 }
};

static void animate(Player *p, int dir) {
    int a, sp = absi(p->xs), spd;
    if (p->grind == 1) { spd = 51; a = A_SLIDE; }
    else if (p->grind == 2) { spd = 115; a = A_FAST; }
    else if (p->loop) { spd = 115; a = A_JUMP; }
    else if (p->light) { spd = 51; a = A_LIGHT; }
    else if (p->hurt) { spd = 38; a = A_HURT; }
    else if (p->stomp == 1) { spd = 0; a = A_STOMPF; }
    else if (p->stomp == 2) { spd = 46; a = A_STOMPEND; }
    else if (!p->ground) {
        if (p->jumped || p->airAct) { spd = 90; a = A_JUMP; }
        else { spd = 0; a = A_FALL; }
    } else if (p->rolling) { spd = 51; a = A_SLIDE; }
    else if (p->crouch) { spd = 51; a = A_CROUCH; }
    else if (p->lookup) { spd = 38; a = A_LOOKUP; }
    else if (p->boost) { spd = 115; a = A_FAST; }
    else if (dir != 0 && ((dir > 0 && p->xs < -1024) || (dir < 0 && p->xs > 1024))) { spd = 0; a = A_SKID; }
    else if (sp < 38) { spd = 0; a = A_IDLE; }
    else if (sp <= 1280) { spd = 44; a = A_WALK; }
    else if (sp <= 2000) { spd = 44; a = A_RUN; }
    else if (sp <= 2560) { spd = 90; a = A_RUN; }
    else { spd = 90; a = A_FAST; }
    if (a != p->anim) { p->anim = a; p->animPos = 0; }
    p->animPos += spd;
    while ((p->animPos >> 8) >= animDefs[a].len) p->animPos -= (animDefs[a].len - animDefs[a].loop) << 8;
}

/* objetivo del homing attack: 0..NUM_MOTOS-1 motobugs, despues los demas enemigos */
static int targetInfo(int t, int *x, int *y) {
    if (t < NUM_MOTOS) {
        if (!g_motos[t].alive) return 0;
        *x = g_motos[t].x8 >> 8; *y = g_motos[t].y8 >> 8; return 1;
    }
    t -= NUM_MOTOS;
    if (t >= NUM_BADS || !g_bads[t].alive) return 0;
    *x = g_bads[t].x8 >> 8; *y = g_bads[t].y8 >> 8; return 1;
}

/* light speed dash: salta de anillo en anillo a gran velocidad */
static void endLight(Player *p) {
    p->light = 0;
    p->xs = (p->faceLeft ? -1 : 1) * LIGHTEND; p->ys = 0;
    p->ground = 0; p->airUsed = 0; p->jumped = 0;
}

static void lightStep(Player *p) {
    RingE *r = &g_rings[p->target];
    int px = p->x >> 8, py = p->y >> 8, dx, dy, d;
    if (++p->lightTimer > 200) { endLight(p); return; }
    if (r->taken || (absi(px - r->x) < 14 && absi(py - r->y) < 14)) {
        int cx = r->x, cy = r->y, best = -1, bd = LIGHTCHAIN * LIGHTCHAIN;
        for (int i = 0; i < NUM_RINGS; i++) {
            int ddx, ddy, d2;
            if (i == p->target || g_rings[i].taken) continue;
            ddx = g_rings[i].x - cx; ddy = g_rings[i].y - cy; d2 = ddx * ddx + ddy * ddy;
            if (d2 < bd) { bd = d2; best = i; }
        }
        if (best < 0) { endLight(p); return; }
        p->target = best; r = &g_rings[best];
    }
    dx = r->x - px; dy = r->y - py;
    d = isqrt(dx * dx + dy * dy); if (d < 1) d = 1;
    if (d <= (LIGHTSPD >> 8)) { p->x = r->x << 8; p->y = r->y << 8; }
    else { p->xs = dx * LIGHTSPD / d; p->ys = dy * LIGHTSPD / d; p->x += p->xs; p->y += p->ys; }
    p->faceLeft = dx < 0;
}

/* recorrido de un loop: sigue una circunferencia a la velocidad actual (sin fallar con el boost) */
static void loopStep(Player *p) {
    const int *L = ent_loops[p->loopIdx];
    int cx = L[0], cy = L[1], R = L[2];
    int dir = p->loopDir;
    int sp = absi(p->xs);
    int C = R * 6283 / 1000;
    int i, fr, j, sn, cs;
    if (p->boost) { sp += (sp < 8 * 256) ? 96 : 18; if (sp > BOOSTSPD) sp = BOOSTSPD; }
    if (sp < 1024) sp = 1024;
    p->xs = dir * sp; p->ys = 0;
    p->loopA8 += dir * (sp * 256 / C);
    if ((dir > 0 && p->loopA8 >= 65536) || (dir < 0 && p->loopA8 <= 0)) {
        p->loop = 0; p->ground = 1; p->jumped = 0;
        p->x = (cx + dir * 6) << 8; p->y = (cy + R) << 8;
        snapGround(p);
        p->faceLeft = dir < 0;
        return;
    }
    i = (p->loopA8 >> 8) & 255; fr = p->loopA8 & 255; j = (i + 64) & 255;
    sn = sin_tab[i] + (((sin_tab[i + 1] - sin_tab[i]) * fr) >> 8);
    cs = sin_tab[j] + (((sin_tab[j + 1] - sin_tab[j]) * fr) >> 8);
    p->x = (cx + ((R * sn) >> 8)) << 8;
    p->y = (cy + ((R * cs) >> 8)) << 8;
}

/* ---- modo contorno: Sonic recorre el borde de una superficie pixel a pixel ----
   Se usa para los rieles (grind) y para correr por paredes, curvas y techos cuando va rapido.
   Regla de la mano: la superficie queda siempre al lado `ghand` (+1 derecha, -1 izquierda). */
static const int FDX[4] = { 1, 0, -1, 0 };      /* 0 derecha, 1 abajo, 2 izquierda, 3 arriba */
static const int FDY[4] = { 0, 1, 0, -1 };
#define WALLSPD   1280    /* 5.0: velocidad minima para subir por una pared */
#define RAILMIN   1280    /* velocidad minima sobre un riel */
#define GRINDMAX  4000

static int gsolid(const Player *p, int x, int y) { return p->grind == 1 ? lvl_rail(x, y) : lvl_solid(x, y); }

static void gSetCenter(Player *p) {
    int n = (p->ghand > 0) ? ((p->gf + 3) & 3) : ((p->gf + 1) & 3);   /* normal: hacia fuera de la superficie */
    p->x = (p->gx + FDX[n] * (NAT_FOOT - 1)) << 8;
    p->y = (p->gy + FDY[n] * (NAT_FOOT - 1)) << 8;
}

static void gRelease(Player *p, int jump) {
    int n = p->gsteps > 0 ? 1 : 1, vx, vy;
    (void)n;
    gSetCenter(p);
    /* velocidad: direccion media del ultimo cuadro por la rapidez */
    {
        int m = absi(p->gdx) + absi(p->gdy);
        if (m < 1) { vx = FDX[p->gf] * p->gv; vy = FDY[p->gf] * p->gv; }
        else { vx = p->gdx * p->gv / m; vy = p->gdy * p->gv / m; }
    }
    p->xs = vx; p->ys = vy;
    if (p->xs) p->faceLeft = p->xs < 0;
    p->grind = 0; p->ground = 0; p->grindCool = 20; p->boost = p->boost;
    if (jump) { p->ys = -JUMPSPD; p->jumped = 1; p->airUsed = 0; sfx_play(SFX_JUMP); }
}

/* avanza un pixel por el contorno; devuelve 0 si hay que soltarse */
static int gAdvance(Player *p) {
    int hand = p->ghand;
    for (int tries = 0; tries < 4; tries++) {
        int ax = p->gx + FDX[p->gf], ay = p->gy + FDY[p->gf];
        if (gsolid(p, ax, ay)) {                              /* pared delante: giro concavo */
            p->gf = (p->gf - hand) & 3; p->gsince++;
            continue;
        }
        p->gx = ax; p->gy = ay; p->gdx += FDX[p->gf]; p->gdy += FDY[p->gf];
        {
            int hd = (p->gf + hand) & 3;
            if (!gsolid(p, p->gx + FDX[hd], p->gy + FDY[hd])) {   /* se perdio el contacto: giro convexo (rodear la esquina) */
                if (p->gsince < 14) p->gtip++; else p->gtip = 1;
                p->gsince = 0;
                if (p->grind == 1 && p->gtip >= 2) return 0;      /* punta del riel */
                p->gf = hd;
                p->gx += FDX[p->gf]; p->gy += FDY[p->gf]; p->gdx += FDX[p->gf]; p->gdy += FDY[p->gf];
                if (gsolid(p, p->gx, p->gy)) return 0;
            }
        }
        p->gsince++;
        return 1;
    }
    return 0;
}

static int gStart(Player *p, int kind, int dir, int fx, int fy) {
    p->grind = kind;
    p->gf = dir > 0 ? 0 : 2; p->ghand = dir > 0 ? 1 : -1;
    p->gacc = 0; p->gflat = 0; p->gsince = 99; p->gtip = 0; p->gsteps = 0; p->gdx = 0; p->gdy = 0;
    /* el borde empieza en la celda libre que toca la superficie: se baja hasta encontrarla */
    for (int k = 0; k < 20 && !gsolid(p, fx, fy + 1); k++) fy++;
    if (gsolid(p, fx, fy) || !gsolid(p, fx, fy + 1)) { p->grind = 0; return 0; }
    p->gx = fx; p->gy = fy;
    p->ground = 0; p->rolling = 0; p->crouch = p->lookup = 0; p->airAct = 0; p->stomp = 0; p->jumped = 0; p->airUsed = 0;
    p->ys = 0;
    return 1;
}

static void grindStep(Player *p, unsigned held, unsigned pressed) {
    int steps, i, ok = 1, dyT = 0, floorOr;
    (void)held;
    if (p->grind == 1) {
        if (p->boost) { p->gv += (p->gv < 8 * 256) ? 96 : 18; if (p->gv > BOOSTSPD) p->gv = BOOSTSPD; }
        if (p->gv < RAILMIN) p->gv = RAILMIN;
        if ((pressed & IN_JUMP)) { gRelease(p, 1); return; }
    }
    if (p->gv > MAXSPD) p->gv = MAXSPD;
    p->gacc += p->gv; steps = p->gacc >> 8; p->gacc &= 255;
    p->gdx = 0; p->gdy = 0;
    for (i = 0; i < steps; i++) {
        int sy = p->gy;
        if (!gAdvance(p)) { ok = 0; break; }
        dyT += p->gy - sy;
        if (++p->gsteps > GRINDMAX) { ok = 0; break; }
    }
    if (!ok) { gRelease(p, 0); return; }
    if (steps > 0) p->gv += (GRAV * dyT) / steps;          /* la gravedad frena al subir y acelera al bajar */
    if (p->gv < 0) p->gv = 0;
    gSetCenter(p);
    p->xs = FDX[p->gf] * p->gv; p->ys = 0;
    if (p->gdx) p->faceLeft = p->gdx < 0;
    if (p->grind == 2) {
        floorOr = (p->ghand > 0 && p->gf == 0) || (p->ghand < 0 && p->gf == 2);
        if (floorOr) {
            if (++p->gflat >= 6) {                            /* otra vez en el suelo: vuelve la fisica normal */
                int sgn = (p->gf == 0) ? 1 : -1;
                p->grind = 0; p->ground = 1; p->xs = sgn * p->gv; p->ys = 0; p->faceLeft = sgn < 0;
                p->grindCool = 10;
                snapGround(p);
            }
        } else {
            p->gflat = 0;
            if (p->gv < 3 * 256) gRelease(p, 0);              /* sin velocidad en pared o techo: se cae */
        }
    }
}

/* un riel cerca de los pies: Sonic se engancha y se desliza por el */
static void tryRail(Player *p, unsigned pressed) {
    int px = p->x >> 8, py = p->y >> 8, fy = py + NAT_FOOT, hit = 0, y;
    (void)pressed;
    if (p->grindCool > 0 || p->hurt || p->loop || p->light || p->stomp) return;
    if (p->ground && absi(p->xs) < 3 * 256) return;
    if (!p->ground && p->ys < 0) return;
    for (int dy = -4; dy <= 3; dy++) if (lvl_rail(px, fy + dy)) { hit = 1; break; }
    if (!hit) return;
    y = fy;
    for (int k = 0; k < 24 && lvl_rail(px, y); k++) y--;       /* primer pixel libre sobre el riel */
    if (lvl_rail(px, y)) return;
    {
        int dir = p->xs > 256 ? 1 : (p->xs < -256 ? -1 : (p->faceLeft ? -1 : 1));
        int v = absi(p->xs); if (v < 6 * 256) v = 6 * 256;
        if (!gStart(p, 1, dir, px, y)) return;
        p->gv = v;
        sfx_play(SFX_HOMING);
    }
}

void player_update(Player *p, unsigned held, unsigned pressed) {
    int dir;
    int sgn;
    int x0;

    if (p->invinc > 0) p->invinc--;
    if (p->grindCool > 0) p->grindCool--;
    if (p->hurt > 0) {
        p->hurt--;
        held &= ~(IN_BOOST | IN_JUMP | IN_DOWN | IN_UP | IN_LIGHT | IN_LEFT | IN_RIGHT);
        pressed = 0;
        p->boost = 0; p->airAct = 0; p->stomp = 0; p->light = 0;
        if (p->grind) { gRelease(p, 0); p->grind = 0; }
    }
    p->look = 0;
    dir = ((held & IN_RIGHT) ? 1 : 0) - ((held & IN_LEFT) ? 1 : 0);
    sgn = p->xs ? (p->xs > 0 ? 1 : -1) : (p->faceLeft ? -1 : 1);

    /* ---- boost ---- */
    if ((pressed & IN_BOOST) && p->gauge > 0 && !p->boost && !p->stomp && !p->hurt) {
        p->boost = 1; sfx_play(SFX_BOOST);
        if (absi(p->xs) < BOOSTSTART) p->xs = sgn * BOOSTSTART;
    }
    if (p->boost) {
        if (!(held & IN_BOOST) || p->gauge <= 0) p->boost = 0;
        else { p->gauge -= BOOSTDRAIN; if (p->gauge < 0) p->gauge = 0; }
    }

    if (p->boost != p->boostSnd) { p->boostSnd = p->boost; sfx_boost_loop(p->boost); }

    if (p->light) { lightStep(p); animate(p, dir); return; }
    if ((pressed & IN_LIGHT) && !p->hurt && !p->loop) {
        int best = -1, bd = LIGHTRANGE * LIGHTRANGE, px = p->x >> 8, py = p->y >> 8;
        for (int i = 0; i < NUM_RINGS; i++) {
            int dx, dy, d2;
            if (g_rings[i].taken) continue;
            dx = g_rings[i].x - px; dy = g_rings[i].y - py; d2 = dx * dx + dy * dy;
            if (d2 < bd) { bd = d2; best = i; }
        }
        if (best >= 0) {
            if (p->grind) p->grind = 0;
            p->light = 1; p->target = best; p->lightTimer = 0;
            p->boost = 0; p->airAct = 0; p->stomp = 0; p->ground = 0; p->jumped = 0; p->rolling = 0;
            p->crouch = p->lookup = 0;
            sfx_play(SFX_HOMING);
            lightStep(p); animate(p, dir); return;
        }
    }

    if (p->grind) { grindStep(p, held, pressed); animate(p, dir); return; }
    if (!p->loop) {
        tryRail(p, pressed);
        if (p->grind) { grindStep(p, held, pressed); animate(p, dir); return; }
    }

    if (p->loop) {
        loopStep(p);
        animate(p, dir);
        return;
    }
    x0 = p->x >> 8;

    if (p->ground) {
        p->jumped = 0; p->airAct = 0; p->airUsed = 0;
        {
            int still = absi(p->xs) < 38;
            if (p->stomp == 0 && !p->boost) {
                if (still && (held & IN_DOWN)) p->crouch = 1;
                else if (!(held & IN_DOWN) || dir != 0) p->crouch = 0;
                if (still && (held & IN_UP) && !(held & IN_DOWN)) p->lookup = 1;
                else if (!(held & IN_UP) || dir != 0) p->lookup = 0;
            } else { p->crouch = p->lookup = 0; }
            if (p->crouch || p->lookup) { p->lookTimer++; dir = 0; pressed &= ~IN_JUMP; }
            else p->lookTimer = 0;
            p->look = (p->lookTimer > 20) ? (p->lookup ? -1 : (p->crouch ? 1 : 0)) : 0;
        }
        if (p->stomp == 1) { p->stomp = 2; p->stompTimer = 18; p->xs = 0; sfx_play(SFX_STOMPLAND); }

        if (p->stomp == 2) {
            p->xs = 0; p->rolling = 0;
            if (--p->stompTimer <= 0) p->stomp = 0;
        } else if (p->boost) {
            int acc = absi(p->xs) < 8 * 256 ? 96 : 18;
            p->rolling = 0;
            p->xs += sgn * acc;
            if (absi(p->xs) > BOOSTSPD) p->xs = sgn * BOOSTSPD;
            p->faceLeft = sgn < 0;
        } else {
            p->rolling = (held & IN_DOWN) && absi(p->xs) >= 256;
            if (p->rolling) {
                if (p->xs > 0) { p->xs -= ROLLFRIC; if (p->xs < 0) p->xs = 0; }
                else if (p->xs < 0) { p->xs += ROLLFRIC; if (p->xs > 0) p->xs = 0; }
            } else if (dir > 0) {
                if (p->xs < 0) p->xs += SKIDDEC;
                else if (p->xs < TOPSPD) { p->xs += ACC; if (p->xs > TOPSPD) p->xs = TOPSPD; }
                else p->xs -= 12;
                if (p->xs >= 0) p->faceLeft = 0;
            } else if (dir < 0) {
                if (p->xs > 0) p->xs -= SKIDDEC;
                else if (p->xs > -TOPSPD) { p->xs -= ACC; if (p->xs < -TOPSPD) p->xs = -TOPSPD; }
                else p->xs += 12;
                if (p->xs <= 0) p->faceLeft = 1;
            } else {
                if (p->xs > 0) { p->xs -= FRICTION; if (p->xs < 0) p->xs = 0; }
                else if (p->xs < 0) { p->xs += FRICTION; if (p->xs > 0) p->xs = 0; }
            }
        }
        if (p->stomp != 2) p->xs += (SLOPE * slopeAt(p)) >> 8;
        if (p->xs > MAXSPD) p->xs = MAXSPD;
        if (p->xs < -MAXSPD) p->xs = -MAXSPD;

        if ((pressed & IN_JUMP) && p->stomp != 2) {
            p->ys = -JUMPSPD; p->ground = 0; p->jumped = 1; p->rolling = 0;
            sfx_play(SFX_JUMP);
        }
    } else {
        p->crouch = p->lookup = p->lookTimer = 0;
        /* acciones aereas */
        if ((pressed & IN_DOWN) && !p->stomp && !p->hurt) {
            p->stomp = 1; p->airAct = 0; p->boost = 0; p->xs = 0; sfx_play(SFX_STOMP);
        }
        if ((pressed & IN_JUMP) && p->airAct == 0 && !p->airUsed && !p->stomp && !p->hurt) {
            int best = -1, bd = HOMINGRANGE * HOMINGRANGE;
            int px = p->x >> 8, py = p->y >> 8;
            for (int i = 0; i < NUM_MOTOS + NUM_BADS; i++) {
                int tx, ty, dx, dy, d2;
                if (!targetInfo(i, &tx, &ty)) continue;
                dx = tx - px; dy = ty - py;
                d2 = dx * dx + dy * dy;
                if (d2 < bd) { bd = d2; best = i; }
            }
            p->airUsed = 1;
            if (best >= 0) { p->airAct = 1; p->target = best; p->airTimer = 0; p->boost = 0; sfx_play(SFX_HOMING); }
            else { p->airAct = 2; p->airTimer = 15; p->xs = (p->faceLeft ? -1 : 1) * AIRDASHSPD; p->ys = 0; sfx_play(SFX_HOMING); }
        }

        if (p->stomp == 1) {
            p->xs = 0; p->ys = STOMPSPD;
        } else if (p->airAct == 1) {
            int tx, ty;
            if (!targetInfo(p->target, &tx, &ty) || ++p->airTimer > 50) { p->airAct = 0; }
            else {
                int dx = tx - (p->x >> 8), dy = ty - (p->y >> 8);
                int d = isqrt(dx * dx + dy * dy); if (d < 1) d = 1;
                p->xs = dx * HOMINGSPD / d; p->ys = dy * HOMINGSPD / d;
                p->faceLeft = dx < 0;
            }
        } else if (p->airAct == 3) {                       /* impulso de un aro: velocidad fija unos cuadros */
            p->xs = p->dvx; p->ys = p->dvy;
            if (p->xs) p->faceLeft = p->xs < 0;
            if (--p->dashT <= 0) { p->airAct = 0; p->airUsed = 0; }
        } else if (p->airAct == 2) {
            p->ys = 0;
            if (--p->airTimer <= 0) p->airAct = 0;
        } else {
            if (p->boost) {
                int acc = absi(p->xs) < 8 * 256 ? 96 : 18;
                p->xs += sgn * acc;
                if (absi(p->xs) > BOOSTSPD) p->xs = sgn * BOOSTSPD;
            } else {
                if (dir > 0 && p->xs < TOPSPD) { p->xs += AIRACC; p->faceLeft = 0; }
                if (dir < 0 && p->xs > -TOPSPD) { p->xs -= AIRACC; p->faceLeft = 1; }
            }
            if (p->jumped && !(held & IN_JUMP) && p->ys < -JUMPCUT) p->ys = -JUMPCUT;
            p->ys += GRAV;
            if (p->ys > MAXFALL) p->ys = MAXFALL;
        }
    }

    /* movimiento horizontal, 1 px por paso */
    {
        int steps = (absi(p->xs) >> 8) + 1;
        int dx = p->xs / steps;
        for (int i = 0; i < steps; i++) {
            int d = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
            if (!d) break;
            p->x += dx;
            {
                int wh = wallHit(p, d, !p->ground);
                if (wh) {
                    p->x -= dx;
                    if ((wh & 1) && p->ground && absi(p->xs) >= WALLSPD && p->grindCool == 0 && !p->rolling) {
                        /* a toda velocidad contra una pared o curva empinada: sube por ella */
                        int v = absi(p->xs);
                        if (gStart(p, 2, d, p->x >> 8, (p->y >> 8) + NAT_FOOT - 1)) { p->gv = v; break; }
                    }
                    p->xs = 0; p->boost = 0;
                    if (p->airAct == 1) p->airAct = 0;
                    break;
                }
            }
            if (p->ground && !snapGround(p)) { p->ground = 0; p->ys = 0; }
        }
    }

    /* entrada a un loop: cruzar su centro, en el suelo y con velocidad suficiente */
    if (p->ground && !p->hurt && absi(p->xs) >= LOOPMIN) {
        int x1 = p->x >> 8, py = p->y >> 8;
        for (int i = 0; i < NUM_LOOPS; i++) {
            int cx = ent_loops[i][0], cy = ent_loops[i][1], R = ent_loops[i][2];
            int cross = (p->xs > 0 && x0 < cx && x1 >= cx) || (p->xs < 0 && x0 > cx && x1 <= cx);
            if (cross && absi(py - (cy + R)) < 24) {
                p->loop = 1; p->loopIdx = i; p->loopDir = p->xs > 0 ? 1 : -1;
                p->loopA8 = p->xs > 0 ? 0 : 65536;
                p->rolling = 0; p->boost = p->boost;
                break;
            }
        }
    }

    /* movimiento vertical en el aire, 1 px por paso */
    if (!p->ground) {
        int steps = (absi(p->ys) >> 8) + 1;
        int dy = p->ys / steps;
        for (int i = 0; i < steps; i++) {
            int px, py;
            p->y += dy;
            px = p->x >> 8; py = p->y >> 8;
            if (dy > 0) {
                if (lvl_floor(px - SENS, py + NAT_FOOT) || lvl_floor(px + SENS, py + NAT_FOOT)) {
                    p->ground = 1; p->ys = 0;
                    snapGround(p);
                    if (p->hurt > 0) p->hurt = 0;
                    break;
                }
            } else if (dy < 0) {
                if (lvl_solid(px - SENS, py - NAT_HEAD) || lvl_solid(px + SENS, py - NAT_HEAD)) {
                    p->y -= dy; p->ys = 0;
                    if (p->airAct == 1) p->airAct = 0;
                    break;
                }
            }
        }
    }

    /* caer al vacio */
    if ((p->y >> 8) > NAT_H + 120) p->dead = 1;

    if (p->ground && !p->loop && !p->light && !p->hurt && p->stomp == 0) {
        if (++p->safeT >= 50) {
            p->safeT = 0;
            p->safeX[0] = p->safeX[1]; p->safeY[0] = p->safeY[1];
            p->safeX[1] = p->x >> 8; p->safeY[1] = p->y >> 8;
        }
    }

    animate(p, dir);
}

int player_frame(const Player *p) {
    return animDefs[p->anim].start + (p->animPos >> 8);
}
