// Sonic Generations 2D (DS) - Acto 2 (Green Hill, Sonic Moderno), nivel completo por tramos
// SELECT cambia el zoom: 100% -> 75% -> 50%
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fat.h>
#include <filesystem.h>
#include "segment.h"
#include "physics.h"
#include "entities.h"
#include "level_config.h"

extern void audio_init(void);
extern void music_start(void);

static u16 *mapPtr[3];
static int bgId[3];
static u16 *gfxSonic, *gfxRing[8], *gfxMoto[6], *gfxSpring[2], *gfxAura[4], *gfxChopper[2], *gfxBuzzer[2], *gfxSpinner[4];
static int scaleIdx = 0;
static int curFrame = -1;
static int prevTx = -9999, prevTy = -9999;
static int oamN;
static int camLook = 0;

// ---- vigilante: si el juego se cuelga, escribe en pantalla en que paso estaba ----
static volatile int hbCount = 0, hbSeen = 0, hbStall = 0;
static const char *volatile dbgStage = "inicio";
static void vblankWatch(void) {
    if (hbCount == hbSeen) {
        if (++hbStall == 150) iprintf("\x1b[18;0HCOLGADO en: %s      ", dbgStage);
    } else { hbSeen = hbCount; hbStall = 0; }
}
#define STAGE(s) (dbgStage = (s))
static int stepRow = 14;

// ---- tramos del nivel (se leen de la ROM mientras se juega) ----
#define PRELOAD 900                    // empezar a cargar el tramo vecino a esta distancia del cambio
static Seg segCur, segNext;
static SegLoader loader;
static int curSeg = 0, nextSeg = -1, nextReady = 0, pendingSwap = -1;
static int segTx0 = 0;                 // inicio del tramo actual, en tiles de la escala
static int lastCamX = 0, lastCamY = 0;

#ifdef DEBUG_STEPS
#define STEP(msg) do { iprintf("\x1b[%d;0H[ok] %s", stepRow++, msg); } while (0)
#else
#define STEP(msg) do { (void)stepRow; } while (0)
#endif

// cada celda del mapa va en una sola de las 3 capas; en las otras queda el tile transparente 0
static inline void writeCell(int tx, int ty, u16 e) {
    int rx = tx & 63, ry = ty & 63;
    int sb = ((ry >> 5) << 1) | (rx >> 5);
    int off = sb * 1024 + (ry & 31) * 32 + (rx & 31);
    int id = e & 0x0FFF;
    int L = id / 1023;
    u16 hw = (u16)((id - L * 1023 + 1) | (((e >> 12) & 1) << 10) | (((e >> 13) & 1) << 11));
    mapPtr[0][off] = (L == 0) ? hw : 0;
    mapPtr[1][off] = (L == 1) ? hw : 0;
    mapPtr[2][off] = (L == 2) ? hw : 0;
}

static void redrawMap(int camx, int camy);

// sube los tiles del tramo a la memoria de video (3 capas de hasta 1023 tiles; el tile 0 de cada capa queda vacio)
static void uploadTiles(const Seg *s) {
    int n = s->ntiles;
    for (int L = 0; L < 3; L++) {
        int first = L * 1023, cnt;
        if (first >= n) break;
        cnt = n - first; if (cnt > 1023) cnt = 1023;
        dmaCopy(s->tiles + first * 64, (u8 *)bgGetGfxPtr(bgId[L]) + 64, cnt * 64);
    }
}

static void fatalMsg(const char *msg) {
    iprintf("\x1b[16;0H%s\n", msg);
    while (1) swiWaitForVBlank();
}

// deja listo el tramo `next` como tramo actual (tiles a video, colision a la fisica)
static void makeCurrent(int idx) {
    uploadTiles(&segNext);
    seg_free_tiles(&segNext);
    seg_free(&segCur);
    segCur = segNext;
    seg_init(&segNext);
    nextSeg = -1; nextReady = 0; pendingSwap = -1;
    curSeg = idx;
    segTx0 = segCur.sx0 >> 3;
    lvl_use_collision(segCur.cstart, segCur.cruns, segCur.pstart, segCur.py, segCur.rstart, segCur.rruns, segCur.cx0, segCur.cnx);
    prevTx = prevTy = -9999;
}

// carga completa y bloqueante de un tramo (inicio, cambio de zoom, reaparicion)
static void activateSegment(int idx) {
    segload_abort(&loader);
    seg_free(&segNext);
    nextSeg = -1; nextReady = 0;
    if (!seg_load_all(&segNext, scaleIdx, idx)) fatalMsg("Error al leer el nivel (NitroFS)");
    makeCurrent(idx);
}

static SpriteSize szEnum(int w, int h) {
    if (w == 8)  return h == 8 ? SpriteSize_8x8 : (h == 16 ? SpriteSize_8x16 : SpriteSize_8x32);
    if (w == 16) return h == 8 ? SpriteSize_16x8 : (h == 16 ? SpriteSize_16x16 : SpriteSize_16x32);
    if (w == 32) return h == 8 ? SpriteSize_32x8 : (h == 16 ? SpriteSize_32x16 : (h == 32 ? SpriteSize_32x32 : SpriteSize_32x64));
    return h == 32 ? SpriteSize_64x32 : SpriteSize_64x64;
}

// copia un cuadro guardado (solo sus tiles utiles) a la memoria de sprites de la DS
static void loadFrame(u16 *gfx, const SprGroup *g, int f) {
    int tw = g->tw, th = g->th, tb = g->dw >> 3;
    const u8 *src = g->frames + f * tw * th * 64;
    for (int ty = 0; ty < th; ty++)
        dmaCopy(src + ty * tw * 64, (u8 *)gfx + ty * tb * 64, tw * 64);
}

static void loadGroup(u16 **gfxs, int n, const SprGroup *g) {
    for (int i = 0; i < n; i++) {
        dmaFillWords(0, gfxs[i], g->dw * g->dh);
        loadFrame(gfxs[i], g, i);
    }
}

static void applyScale(int k) {
    const ScaleInfo *s = &scales[k];
    dmaCopy(s->pal, BG_PALETTE, 512);
    dmaCopy(s->sprPal, SPRITE_PALETTE, 512);
    loadGroup(gfxRing, 8, &s->g[G_RING]);
    loadGroup(gfxMoto, 6, &s->g[G_MOTO]);
    loadGroup(gfxSpring, 2, &s->g[G_SPRING]);
    loadGroup(gfxAura, 4, &s->g[G_AURA]);
    loadGroup(gfxChopper, 2, &s->g[G_CHOPPER]);
    loadGroup(gfxBuzzer, 2, &s->g[G_BUZZER]);
    loadGroup(gfxSpinner, 4, &s->g[G_SPINNER]);
    dmaFillWords(0, gfxSonic, s->g[G_SONIC].dw * s->g[G_SONIC].dh);
    curFrame = -1;
    prevTx = prevTy = -9999;
    static const char *names[3] = { "100% (tamano real)", "75% (intermedio)  ", "50% (mitad)       " };
    iprintf("\x1b[11;0HZoom: %s", names[k]);
}

static void redrawMap(int camx, int camy) {
    const ScaleInfo *s = &scales[scaleIdx];
    int tx0 = camx >> 3, ty0 = camy >> 3;
    for (int ty = ty0; ty <= ty0 + 24; ty++) {
        for (int tx = tx0; tx <= tx0 + 32; tx++) {
            u16 t = (u16)segCur.sky;
            int lx = tx - segTx0;
            int ly = ty - segCur.ty0;
            if (lx >= 0 && lx < segCur.tw && ly >= 0 && ly < segCur.th)
                t = segCur.map[ly * segCur.tw + lx];
            writeCell(tx, ty, t);
        }
    }
    (void)s;
}

// dibuja un sprite con su origen en la posicion (wx,wy) en pixeles originales
static void drawSprite(const SprGroup *g, u16 *gfx, int wx, int wy, int q, int camx, int camy, int flip) {
    int sx = ((wx * q) >> 2) - camx, sy = ((wy * q) >> 2) - camy;
    int ox = flip ? (sx - g->bx0 - g->dw + 1) : (sx + g->bx0);
    int oy = sy + g->by0;
    if (ox <= -g->dw || ox >= 256 || oy <= -g->dh || oy >= 192 || oamN >= 127) return;
    oamSet(&oamMain, oamN++, ox, oy, 0, 0, szEnum(g->dw, g->dh), SpriteColorFormat_256Color, gfx,
           -1, false, false, flip ? true : false, false, false);
}

// tramo que le toca a una posicion (con los cambios en la mitad de las zonas compartidas)
static int segFor(int nx) {
    for (int i = 0; i < NUM_SEGS - 1; i++) if (nx < seg_swap[i]) return i;
    return NUM_SEGS - 1;
}

// prueba: salta hacia delante hasta el primer anillo que quede mas alla de 1800 px;
// si ya no hay anillos, al siguiente punto de control y por ultimo a la meta
static void warpAhead(Player *pl) {
    int px = pl->x >> 8, tx = -1, ty = 0;
    for (int i = 0; i < NUM_RINGS && tx < 0; i++)
        if (g_rings[i].x > px + 1800) { tx = g_rings[i].x; ty = g_rings[i].y; }
    if (tx < 0) {
        for (int i = 0; i < NUM_WAYPOINTS && tx < 0; i++)
            if (ent_checks[i][0] > px + 300) { tx = ent_checks[i][0]; ty = ent_checks[i][1] - 40; }
    }
    if (tx < 0) return;
    pl->x = tx << 8; pl->y = ty << 8;
    pl->xs = pl->ys = 0; pl->ground = 0; pl->loop = pl->light = pl->boost = pl->grind = 0; pl->airAct = 0; pl->stomp = 0;
    pl->invinc = 60;
    pl->safeX[0] = pl->safeX[1] = tx; pl->safeY[0] = pl->safeY[1] = ty;
    activateSegment(segFor(tx));
}

int main(int argc, char **argv) {
    consoleDemoInit();   // pantalla de abajo: texto
    iprintf("Sonic Generations 2D (DS)\nActo 2 - Green Hill (Modern)\n\n");
    iprintf("Cruz: mover  A: saltar\nB (mantener): boost\nA en el aire: homing/impulso\nAbajo en el aire: stomp\nAbajo corriendo: deslizar\nArriba/Abajo quieto: mirar\nR: light speed dash\nSELECT: zoom  START: saltar\n");

    STEP("1 consola");
    videoSetMode(MODE_0_2D | DISPLAY_BG0_ACTIVE | DISPLAY_BG1_ACTIVE | DISPLAY_BG2_ACTIVE |
                 DISPLAY_SPR_ACTIVE | DISPLAY_SPR_1D_LAYOUT);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);   // fondos: bancos A y B (256 KB)
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);
    vramSetBankE(VRAM_E_MAIN_SPRITE);          // sprites: banco E (64 KB)

    STEP("2 video");
    for (int L = 0; L < 3; L++) {
        bgId[L] = bgInit(L, BgType_Text8bpp, BgSize_T_512x512, L * 4, 2 + L * 4);
        mapPtr[L] = (u16 *)bgGetMapPtr(bgId[L]);
    }

    STEP("3 fondos");
    oamInit(&oamMain, SpriteMapping_1D_64, false);   /* 64 bytes: direccion hasta 64 KB (banco E) */
#define ALLOC(gi) oamAllocateGfx(&oamMain, szEnum(scales[0].g[gi].dw, scales[0].g[gi].dh), SpriteColorFormat_256Color)
    gfxSonic = ALLOC(G_SONIC);
    for (int i = 0; i < 8; i++) gfxRing[i] = ALLOC(G_RING);
    for (int i = 0; i < 6; i++) gfxMoto[i] = ALLOC(G_MOTO);
    for (int i = 0; i < 2; i++) gfxSpring[i] = ALLOC(G_SPRING);
    for (int i = 0; i < 4; i++) gfxAura[i] = ALLOC(G_AURA);
    for (int i = 0; i < 2; i++) gfxChopper[i] = ALLOC(G_CHOPPER);
    for (int i = 0; i < 2; i++) gfxBuzzer[i] = ALLOC(G_BUZZER);
    for (int i = 0; i < 4; i++) gfxSpinner[i] = ALLOC(G_SPINNER);

    STEP("4 sprites");
    audio_init();
    STEP("5 audio");

    {   // los tramos del nivel viven dentro de la ROM
        bool nfs = false;
        fatInitDefault();
        if (argc > 0 && argv && argv[0]) nfs = nitroFSInit(argv);
        if (!nfs) nfs = nitroFSInit(NULL);
        if (!nfs) fatalMsg("No se pudo abrir NitroFS");
        for (int L = 0; L < 3; L++) dmaFillWords(0, bgGetGfxPtr(bgId[L]), 64);   // tile 0 vacio
    }
    applyScale(scaleIdx);
    activateSegment(segFor(NAT_START_X));
    STEP("6 zoom");
    music_start();
    STEP("7 musica");

    Player pl;
    player_init(&pl);
    entities_init();
    irqSet(IRQ_VBLANK, vblankWatch);
    irqEnable(IRQ_VBLANK);

    while (1) {
        hbCount++; STAGE("teclas");
        scanKeys();
        u32 h = keysHeld(), d = keysDown();
        unsigned in = 0, pr = 0;
        if (h & KEY_LEFT)  in |= IN_LEFT;
        if (h & KEY_RIGHT) in |= IN_RIGHT;
        if (h & KEY_DOWN)  in |= IN_DOWN;
        if (h & KEY_UP)    in |= IN_UP;
        if (h & (KEY_A | KEY_X)) in |= IN_JUMP;
        if (h & (KEY_B | KEY_Y)) in |= IN_BOOST;
        if (d & (KEY_A | KEY_X)) pr |= IN_JUMP;
        if (d & (KEY_B | KEY_Y)) pr |= IN_BOOST;
        if (d & KEY_DOWN) pr |= IN_DOWN;
        if (d & (KEY_R | KEY_L)) pr |= IN_LIGHT;
        if (d & KEY_SELECT) { scaleIdx = (scaleIdx + 1) % NUM_SCALES; applyScale(scaleIdx); activateSegment(curSeg); }
        if (d & KEY_START) warpAhead(&pl);

        STAGE("fisica");
        player_update(&pl, in, pr);
        STAGE("entidades");
        entities_update(&pl);
        if (pl.dead) {                                   // reaparece en una posicion segura reciente
            player_respawn(&pl); camLook = 0;
            activateSegment(segFor(pl.x >> 8));
        }

        STAGE("tramos");
        // ---- cambio / precarga de tramos ----
        {
            int nx = pl.x >> 8, cur = segFor(nx), target = -1;
            if (cur != curSeg) {
                if (nextSeg != cur) activateSegment(cur);                              // no estaba en camino: carga de emergencia
                else {
                    if (!nextReady) {                                                  // aun cargando: se termina de golpe
                        while (!segload_step(&loader, 1 << 20)) {}
                        if (loader.error) fatalMsg("Error al leer el nivel (NitroFS)");
                        nextReady = 1;
                    }
                    pendingSwap = cur;                                                 // se cambia en el siguiente VBlank
                }
            }
            if (curSeg < NUM_SEGS - 1 && nx > seg_swap[curSeg] - PRELOAD) target = curSeg + 1;
            else if (curSeg > 0 && nx < seg_swap[curSeg - 1] + PRELOAD) target = curSeg - 1;
            if (target >= 0 && target != nextSeg) {
                segload_abort(&loader);
                seg_free(&segNext);
                nextSeg = target; nextReady = 0;
                segload_start(&loader, &segNext, scaleIdx, target);
            }
            if (nextSeg >= 0 && !nextReady && segload_step(&loader, 24576)) {
                if (loader.error) { seg_free(&segNext); nextSeg = -1; }
                else nextReady = 1;
            }
        }

        const ScaleInfo *s = &scales[scaleIdx];
        int q = s->q;
        // posicion del jugador en pixeles de esta escala
        int sx = ((pl.x >> 8) * q) >> 2;
        int sy = ((pl.y >> 8) * q) >> 2;

        camLook += ((pl.look * 56 * q / 4) - camLook) >> 3;   // mirar arriba/abajo con suavidad
        int camx = sx - 128, camy = sy - 96 + camLook;
        if (camx > s->w - 256) camx = s->w - 256;
        if (camx < 0) camx = 0;
        if (camy > s->h - 192) camy = s->h - 192;
        if (camy < 0) camy = 0;

        int tx0 = camx >> 3, ty0 = camy >> 3;
        if (tx0 != prevTx || ty0 != prevTy) {
            redrawMap(camx, camy);
            prevTx = tx0; prevTy = ty0;
        }
        lastCamX = camx; lastCamY = camy;
        for (int L = 0; L < 3; L++) bgSetScroll(bgId[L], camx, camy);

        STAGE("dibujo");
        // ---- Sonic (sprite 0) ----
        {
            const SprGroup *g = &s->g[G_SONIC];
            int f = player_frame(&pl);
            int dw = g->dw, dh = g->dh;
            if (f != curFrame) {
                loadFrame(gfxSonic, g, f);
                curFrame = f;
            }
            int scx = sx - camx, scy = sy - camy;
            int ox = pl.faceLeft ? (scx - g->bx0 - dw + 1) : (scx + g->bx0);
            int oy = scy + g->by0;
            bool hide = (ox <= -dw || ox >= 256 || oy <= -dh || oy >= 192) ||
                        (pl.invinc > 0 && (g_tick & 2));
            oamSet(&oamMain, 0, ox, oy, 0, 0, szEnum(dw, dh), SpriteColorFormat_256Color, gfxSonic,
                   -1, false, hide, pl.faceLeft ? true : false, false, false);
        }

        // ---- entidades ----
        oamN = 1;
        if (pl.boost)   // aura del boost, detras de Sonic
            drawSprite(&s->g[G_AURA], gfxAura[(g_tick >> 1) & 3], pl.x >> 8, pl.y >> 8, q, camx, camy, pl.faceLeft);
        for (int i = 0; i < NUM_RINGS; i++)
            if (!g_rings[i].taken)
                drawSprite(&s->g[G_RING], gfxRing[(g_tick >> 2) & 7], g_rings[i].x, g_rings[i].y, q, camx, camy, 0);
        for (int i = 0; i < NUM_SPRINGS; i++)
            drawSprite(&s->g[G_SPRING], gfxSpring[g_springs[i].timer > 0 ? 1 : 0], g_springs[i].x, g_springs[i].y, q, camx, camy, 0);
        for (int i = 0; i < NUM_MOTOS; i++)
            if (g_motos[i].alive)
                drawSprite(&s->g[G_MOTO], gfxMoto[(g_tick / 3) % 6], g_motos[i].x8 >> 8, g_motos[i].y8 >> 8, q, camx, camy, g_motos[i].xs < 0);
        for (int i = 0; i < NUM_BADS; i++) {
            const BadE *b = &g_bads[i];
            if (!b->alive) continue;
            if (b->type == 0) drawSprite(&s->g[G_CHOPPER], gfxChopper[(b->ys != 0) ? 1 : 0], b->x8 >> 8, b->y8 >> 8, q, camx, camy, 0);
            else if (b->type == 1) drawSprite(&s->g[G_BUZZER], gfxBuzzer[(g_tick >> 2) & 1], b->x8 >> 8, b->y8 >> 8, q, camx, camy, b->dir < 0);
            else drawSprite(&s->g[G_SPINNER], gfxSpinner[(g_tick >> 3) & 3], b->x8 >> 8, b->y8 >> 8, q, camx, camy, 0);
        }
        oamClear(&oamMain, oamN, 128 - oamN);

        if ((g_tick & 3) == 0) {
            iprintf("\x1b[13;0HAnillos: %2d   Boost: %3d%%  ", pl.rings, pl.gauge >> 8);
            iprintf("\x1b[14;0Hvel: %4d   x: %5d   ", pl.xs >> 4, pl.x >> 8);
            iprintf("\x1b[15;0HTramo: %2d / %2d  ", curSeg + 1, NUM_SEGS);
        }

        STAGE("vblank");
        swiWaitForVBlank();
        bgUpdate();
        oamUpdate(&oamMain);

        if (pendingSwap >= 0 && nextSeg == pendingSwap && nextReady) {   // aun dentro del VBlank: no se nota
            makeCurrent(pendingSwap);
            redrawMap(lastCamX, lastCamY);
            prevTx = lastCamX >> 3; prevTy = lastCamY >> 3;
        }
        pendingSwap = -1;
    }
    return 0;
}
