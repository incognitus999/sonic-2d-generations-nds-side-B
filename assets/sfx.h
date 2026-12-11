#ifndef SFX_H
#define SFX_H
typedef struct { const unsigned char *data; int size, freq, loop; } SfxInfo;
#define SFX_JUMP 0
#define SFX_RING 1
#define SFX_SPRING 2
#define SFX_HOMING 3
#define SFX_STOMP 4
#define SFX_STOMPLAND 5
#define SFX_BOOST 6
#define SFX_BOOSTLOOP 7
#define SFX_KILL 8
#define SFX_HURT 9
#define NUM_SFX 10
extern const SfxInfo sfx_table[NUM_SFX];
void sfx_play(int id);          /* implementado en audio.c (DS) o en el simulador */
void sfx_boost_loop(int on);
#endif
