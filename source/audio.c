// Sonido: efectos y musica en ADPCM (el hardware de la DS lo reproduce directamente)
#include <nds.h>
#include "sfx.h"
#include "level_config.h"

#ifdef LINKTEST
/* Prueba: las funciones de sonido de libnds quedan enlazadas en el programa pero NUNCA se ejecutan */
volatile int g_audio_on = 0;
void audio_init(void) { if (g_audio_on) soundEnable(); }
void sfx_play(int id) {
    if (g_audio_on) soundPlaySample(sfx_table[id].data, SoundFormat_ADPCM, sfx_table[id].size, sfx_table[id].freq, 100, 64, false, 0);
}
void sfx_boost_loop(int on) { if (g_audio_on) soundKill(on); }
void music_start(void) {}
#elif defined(NO_SOUND)
void audio_init(void) {}
void sfx_play(int id) { (void)id; }
void sfx_boost_loop(int on) { (void)on; }
void music_start(void) {}
#else

static int boostChan = -1;
/* volumen de cada efecto (0-127), en el orden de sfx.h: salto, anillo, resorte, homing, stomp, aterrizaje, boost, boost(bucle), enemigo, dano */
static const unsigned char sfxVolume[NUM_SFX] = { 100, 62, 100, 100, 100, 100, 100, 100, 100, 100 };

void audio_init(void) {
    soundEnable();
}

void sfx_play(int id) {
    const SfxInfo *s;
    if (id < 0 || id >= NUM_SFX) return;
    s = &sfx_table[id];
    soundPlaySample(s->data, SoundFormat_ADPCM, s->size, s->freq, sfxVolume[id], 64, false, 0);
}

void sfx_boost_loop(int on) {
    if (on) {
        if (boostChan < 0) {
            const SfxInfo *s = &sfx_table[SFX_BOOSTLOOP];
            boostChan = soundPlaySample(s->data, SoundFormat_ADPCM, s->size, s->freq, 70, 64, true, 1);
        }
    } else if (boostChan >= 0) {
        soundKill(boostChan);
        boostChan = -1;
    }
}

// En ADPCM la primera palabra es la cabecera; el bucle vuelve a la palabra 1 (justo despues de ella)
// para que el decodificador recupere su estado inicial y no se oiga ningun clic.
void music_start(void) {
#ifdef NO_MUSIC
    return;
#else
    if (music_size > 0)
        soundPlaySample(music_data, SoundFormat_ADPCM, music_size, music_freq, 75, 64, true, 1);
#endif
}

#endif /* NO_SOUND */
