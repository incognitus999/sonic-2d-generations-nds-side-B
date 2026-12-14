/* Anillos, resortes, puas, aceleradores y enemigos. Todo en pixeles originales. */
#include "entities.h"

RingE   g_rings[NUM_RINGS + 1];
MotoE   g_motos[NUM_MOTOS + 1];
SpringE g_springs[NUM_SPRINGS + 1];
BadE    g_bads[NUM_BADS + 1];
int g_tick = 0;
static int boostCool = 0;
static int checkHit[NUM_WAYPOINTS + 1];

static int absi(int v) { return v < 0 ? -v : v; }

void entities_init(void) {
    for (int i = 0; i < NUM_RINGS; i++) {
        g_rings[i].x = ent_rings[i][0]; g_rings[i].y = ent_rings[i][1]; g_rings[i].taken = 0;
    }
    for (int i = 0; i < NUM_MOTOS; i++) {
        MotoE *m = &g_motos[i];
        m->x8 = ent_motos[i][0] << 8; m->y8 = ent_motos[i][1] << 8;
        m->xs = 141; m->alive = 1; m->mode = 0; m->timer = 0; m->snapped = 0;
    }
    for (int i = 0; i < NUM_WAYPOINTS; i++) checkHit[i] = 0;
    for (int i = 0; i < NUM_SPRINGS; i++) {
        g_springs[i].x = ent_springs[i][0]; g_springs[i].y = ent_springs[i][1]; g_springs[i].timer = 0; g_springs[i].strength = ent_springs[i][2];
    }
    for (int i = 0; i < NUM_BADS; i++) {
        BadE *b = &g_bads[i];
        b->type = ent_bads[i][0]; b->x0 = ent_bads[i][1]; b->y0 = ent_bads[i][2];
        b->x8 = b->x0 << 8; b->y8 = b->y0 << 8; b->ys = 0; b->alive = 1; b->timer = (i * 37) % 120; b->dir = 1;
    }
}

static void gaugeUp(Player *p, int v) {
    p->gauge += v;
    if (p->gauge > 100 * 256) p->gauge = 100 * 256;
}

/* Sonic recibe dano: pierde los anillos, o muere si no tenia */
static void hurtPlayer(Player *p, int fromX) {
    int px = p->x >> 8;
    if (p->invinc != 0 || p->hurt != 0) return;
    if (p->rings > 0) {
        p->rings = 0; p->hurt = 40; p->invinc = 120; sfx_play(SFX_HURT);
        p->ys = -4 * 256; p->xs = (px < fromX ? -2 : 2) * 256; p->ground = 0;
        p->airAct = 0; p->boost = 0; p->stomp = 0; p->light = 0; p->grind = 0;
    } else p->dead = 1;
}

/* Sonic ataca a un enemigo: lo destruye y rebota */
static void killEnemy(Player *p) {
    gaugeUp(p, 10 * 256); sfx_play(SFX_KILL);
    if (!p->ground) {
        if (p->airAct == 1) { p->ys = -5 * 256; p->airAct = 0; p->airUsed = 0; p->jumped = 1; }
        else if (p->stomp != 1) p->ys = -4 * 256;
    }
}

void entities_update(Player *p) {
    int px = p->x >> 8, py = p->y >> 8;
    g_tick++;
    if (boostCool > 0) boostCool--;

    /* puntos de control: al pasar, se reaparece aqui */
    for (int i = 0; i < NUM_CHECKS; i++) {
        if (!checkHit[i] && absi(px - ent_checks[i][0]) < 40 && absi(py - ent_checks[i][1]) < 90) {
            checkHit[i] = 1;
            p->safeX[0] = p->safeX[1] = ent_checks[i][0]; p->safeY[0] = p->safeY[1] = ent_checks[i][1];
        }
    }

    /* anillos */
    for (int i = 0; i < NUM_RINGS; i++) {
        RingE *r = &g_rings[i];
        if (r->taken) continue;
        if (absi(px - r->x) < 20 && absi(py - r->y) < 28) {
            r->taken = 1; p->rings++; gaugeUp(p, 2 * 256); sfx_play(SFX_RING);
        }
    }

    /* resortes */
    for (int i = 0; i < NUM_SPRINGS; i++) {
        SpringE *s = &g_springs[i];
        if (s->timer > 0) s->timer--;
        if (absi(px - s->x) < 20 && p->ys >= 0 &&
            py + NAT_FOOT >= s->y - 16 && py + NAT_FOOT <= s->y + 12) {
            p->ys = -s->strength * 256; p->ground = 0; sfx_play(SFX_SPRING); p->jumped = 0; p->airAct = 0; p->airUsed = 0;
            p->stomp = 0; s->timer = 20;
        }
    }

    /* resortes laterales y hacia abajo */
    for (int i = 0; i < NUM_DSPRINGS; i++) {
        int x0 = ent_dsprings[i][0], y0 = ent_dsprings[i][1], w = ent_dsprings[i][2], h = ent_dsprings[i][3];
        int dir = ent_dsprings[i][4], st = ent_dsprings[i][5];
        if (px + 8 > x0 && px - 8 < x0 + w && py + NAT_FOOT > y0 && py - NAT_HEAD < y0 + h && boostCool == 0) {
            if (dir == 0) { p->xs = st * 256; p->faceLeft = 0; }
            else if (dir == 1) { p->xs = -st * 256; p->faceLeft = 1; }
            else { p->ys = st * 256; p->ground = 0; }
            p->rolling = 0; p->boost = 0; p->airAct = 0; p->stomp = 0; p->airUsed = 0;
            sfx_play(SFX_SPRING); boostCool = 20;
        }
    }

    /* aros de impulso: lanzan a Sonic en la direccion del aro */
    for (int i = 0; i < NUM_DASHERS; i++) {
        int ax = ent_dashers[i][0], ay = ent_dashers[i][1], ang = ent_dashers[i][2];
        if (absi(px - ax) < 26 && absi(py - ay) < 28 && p->dashT <= 0 && !p->hurt) {
            int a = ((ang % 360) + 360) % 360, idx = (a * 256 / 360) & 255;
            int c = sin_tab[(idx + 64) & 255], s = sin_tab[idx];      /* cos y sin con 256 = 1.0 */
            p->dvx = (c * 10 * 256) >> 8; p->dvy = -((s * 10 * 256) >> 8);   /* velocidad 10, como en el juego */
            p->dashT = 24; p->airAct = 3; p->ground = 0; p->boost = 0; p->stomp = 0; p->jumped = 1; p->light = 0;
            p->xs = p->dvx; p->ys = p->dvy;
            sfx_play(SFX_BOOST);
        }
    }
    if (p->dashT > 0 && p->airAct != 3) p->dashT = 0;

    /* puas: danan a Sonic salvo durante el light speed dash */
    if (!p->light) {
        for (int i = 0; i < NUM_SPIKES; i++) {
            int x0 = ent_spikes[i][0], y0 = ent_spikes[i][1], w = ent_spikes[i][2], h = ent_spikes[i][3];
            if (px + 8 > x0 && px - 8 < x0 + w && py + NAT_FOOT > y0 && py - NAT_HEAD < y0 + h) {
                hurtPlayer(p, x0 + w / 2);
                if (p->hurt == 40) p->y -= 2 << 8;
            }
        }
    }

    /* aceleradores: empujan hacia la derecha */
    for (int i = 0; i < NUM_BOOSTS; i++) {
        int x0 = ent_boosts[i][0], y0 = ent_boosts[i][1], w = ent_boosts[i][2], h = ent_boosts[i][3];
        if (p->ground && px > x0 && px < x0 + w && py + NAT_FOOT > y0 - 4 && py + NAT_FOOT < y0 + h + 12) {
            if (p->xs < 14 * 256) p->xs = 14 * 256;
            p->faceLeft = 0; p->rolling = 0;
            if (boostCool == 0) { sfx_play(SFX_BOOST); boostCool = 40; }
        }
    }

    /* motobugs */
    for (int i = 0; i < NUM_MOTOS; i++) {
        MotoE *m = &g_motos[i];
        int dir, ahead, fy, s, mx, my;
        if (!m->alive) continue;
        if (absi(px - (m->x8 >> 8)) > 450) continue;     /* lejos: no se simula (ni hay colision cargada) */
        if (!m->snapped) {                               /* al activarse se pega al suelo */
            int sy = lvl_find_surf(m->x8 >> 8, (m->y8 >> 8) + MOTO_FOOT - 40, (m->y8 >> 8) + MOTO_FOOT + 40);
            if (sy >= 0) m->y8 = (sy - MOTO_FOOT) << 8;
            m->snapped = 1;
        }
        dir = m->xs >= 0 ? 1 : -1;
        mx = m->x8 >> 8; my = m->y8 >> 8;

        if (m->mode == 0) {
            if (absi(px - mx) < 50 && absi(py - my) < 30 && ((dir > 0) == (px >= mx))) {
                m->mode = 1; m->timer = 45; m->xs = dir;   /* se detiene un instante */
            }
        } else if (m->mode == 1) {
            if (--m->timer <= 0) { m->mode = 2; m->xs = dir * 9 * 256; }
        } else {
            m->xs = m->xs * 31 / 32;
            if (absi(m->xs) < 154) { m->mode = 0; m->xs = dir * 141; }
        }

        dir = m->xs >= 0 ? 1 : -1;
        ahead = mx + dir * 14;
        fy = my + MOTO_FOOT;
        if (lvl_solid(ahead, my) || lvl_find_surf(ahead, fy - 10, fy + 8) < 0) {
            m->xs = -m->xs; if (m->mode == 2) { m->mode = 0; m->xs = -dir * 141; }
        } else {
            m->x8 += m->xs;
        }
        mx = m->x8 >> 8; fy = (m->y8 >> 8) + MOTO_FOOT;
        s = lvl_find_surf(mx, fy - 10, fy + 8);
        if (s >= 0) m->y8 = (s - MOTO_FOOT) << 8;
        my = m->y8 >> 8;

        if (absi(px - mx) < 20 && absi(py - my) < 28) {
            if (player_attacking(p)) { m->alive = 0; killEnemy(p); }
            else hurtPlayer(p, mx);
        }
    }

    /* chopper / buzzer / spinner */
    for (int i = 0; i < NUM_BADS; i++) {
        BadE *b = &g_bads[i];
        int bx, by;
        if (!b->alive) continue;
        if (absi(px - b->x0) > 450) continue;
        if (b->type == 0) {                               /* salta cada cierto tiempo */
            if (b->ys == 0 && b->y8 == (b->y0 << 8)) {
                if (++b->timer > 130) { b->ys = -9 * 256; b->timer = 0; }
            } else {
                b->y8 += b->ys; b->ys += 51;
                if (b->y8 >= (b->y0 << 8) && b->ys > 0) { b->y8 = b->y0 << 8; b->ys = 0; }
            }
        } else if (b->type == 1) {                        /* patrulla horizontal */
            b->x8 += b->dir * 307;
            if (absi((b->x8 >> 8) - b->x0) > 150) b->dir = -b->dir;
        } else {                                          /* flota arriba y abajo */
            b->y8 = (b->y0 + ((sin_tab[((g_tick << 1) + i * 23) & 255] * 6) >> 8)) << 8;
        }
        bx = b->x8 >> 8; by = b->y8 >> 8;
        if (absi(px - bx) < 22 && absi(py - by) < 24) {
            if (player_attacking(p)) { b->alive = 0; killEnemy(p); }
            else hurtPlayer(p, bx);
        }
    }
}
